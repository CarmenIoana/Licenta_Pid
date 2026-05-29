#include "meniu.h"
#include "config.h"
#include "pid.h"
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <limits.h>

// ============================================================
//  meniu.cpp - meniu LCD 20x4 I2C
//
//  LAYOUT (20x4):
//     01234567890123456789
//   0 <        Kp       >   (parametru selectat cu sageti)
//   1        0.80           (valoarea parametrului centrata)
//   2 Poz:  1234 Err: -234  (date live)
//   3 Stand PID      [RUN]  (titlu + status)
//
//  STG/DRP : comuta intre Kp -> Ki -> Kd -> SP -> Kp ...
//  SUS/JOS : modifica valoarea selectata
//  PRESS_SHORT : clipeste sagetile (feedback vizual)
//  PRESS_LONG  : toggle START/STOP PID
// ============================================================

LiquidCrystal_I2C lcd(LCD_I2C_ADDR, LCD_COLS, LCD_ROWS);

enum ParamId { P_KP = 0, P_KI, P_KD, P_SP, P_COUNT };
static int _sel = P_KP;

// Cache valori afisate
static float _lastKp  = -1, _lastKi = -1, _lastKd = -1;
static long  _lastSp  = LONG_MAX;
static long  _lastPoz = LONG_MAX, _lastErr = LONG_MAX;
static bool  _lastActive = false;
static int   _lastSel = -1;

// Stare clipire sageti (la PRESS_SHORT)
static unsigned long _tCursorHide     = 0;
static bool         _cursorHidden     = false;
static bool         _lastCursorHidden = false;

// Throttle update live
static unsigned long _tLastLive = 0;
#define LIVE_UPDATE_MS 200

// Flash "HOME" pe randul 3 dupa dublu-click
static unsigned long _tHomeFlash = 0;
#define HOME_FLASH_MS 1200

// ── Helpers ───────────────────────────────────────────────────

static const char* paramName(int sel) {
  switch (sel) {
    case P_KP: return "Kp";
    case P_KI: return "Ki";
    case P_KD: return "Kd";
    case P_SP: return "SP";
    default:   return "??";
  }
}

// Formateaza valoarea parametrului curent in exact 6 caractere
static void getParamValueStr(int sel, char* buf, int bufSize) {
  switch (sel) {
    case P_KP: dtostrf(pidGetKp(), 6, 2, buf); break;
    case P_KI: dtostrf(pidGetKi(), 6, 3, buf); break;
    case P_KD: dtostrf(pidGetKd(), 6, 2, buf); break;
    case P_SP: snprintf(buf, bufSize, "%6ld", targetGet()); break;
    default:   strncpy(buf, "  ????", bufSize); break;
  }
}

// ── Randuri LCD ───────────────────────────────────────────────

// Rand 0: <        Kp       >   (20 chars exacte)
static void deseneazaSelector() {
  lcd.setCursor(0, 0);
  lcd.print(_cursorHidden ? ' ' : '<');
  lcd.print(F("        "));    // 8 spatii  (col 1-8)
  lcd.print(paramName(_sel));  // 2 chars   (col 9-10)
  lcd.print(F("        "));    // 8 spatii  (col 11-18)
  lcd.print(_cursorHidden ? ' ' : '>'); // col 19
}

// Rand 1: valoarea parametrului centrata (7 + 6 + 7 = 20 chars)
static void deseneazaValoare() {
  char buf[12];
  getParamValueStr(_sel, buf, sizeof(buf));
  lcd.setCursor(0, 1);
  lcd.print(F("       "));  // 7 spatii (col 0-6)
  lcd.print(buf);           // 6 chars  (col 7-12)
  lcd.print(F("       "));  // 7 spatii (col 13-19)
}

// Rand 2: Poz + Err live (19 chars + 1 spatiu trailing = 20)
static void deseneazaLive(long poz, long err) {
  char buf[8];
  lcd.setCursor(0, 2);
  lcd.print(F("Poz:"));
  snprintf(buf, sizeof(buf), "%5ld", poz);
  lcd.print(buf);
  lcd.print(' ');
  lcd.print(F("Err:"));
  snprintf(buf, sizeof(buf), "%5ld", err);
  lcd.print(buf);
  lcd.print(' ');
}

// Rand 3: status (se redeseneaza doar cand se schimba)
static void deseneazaStatus() {
  unsigned long acum = millis();

  if (_tHomeFlash) {
    if (acum - _tHomeFlash < HOME_FLASH_MS) {
      lcd.setCursor(14, 3);
      lcd.print(F("[HOM] "));
      return;
    }
    _tHomeFlash = 0;
    _lastActive = !pidIsActive();  // forteaza redesenare dupa flash
  }

  bool activ = pidIsActive();
  if (activ != _lastActive) {
    lcd.setCursor(14, 3);
    lcd.print(activ ? F("[RUN] ") : F("[STOP]"));
    _lastActive = activ;
  }
}

// ── Modificare valoare ────────────────────────────────────────

static void modificaValoare(int semn) {
  switch (_sel) {
    case P_KP: {
      float v = pidGetKp() + semn * PID_KP_STEP;
      if (v < PID_KP_MIN) v = PID_KP_MIN;
      if (v > PID_KP_MAX) v = PID_KP_MAX;
      pidSetKp(v);
    } break;
    case P_KI: {
      float v = pidGetKi() + semn * PID_KI_STEP;
      if (v < PID_KI_MIN) v = PID_KI_MIN;
      if (v > PID_KI_MAX) v = PID_KI_MAX;
      pidSetKi(v);
    } break;
    case P_KD: {
      float v = pidGetKd() + semn * PID_KD_STEP;
      if (v < PID_KD_MIN) v = PID_KD_MIN;
      if (v > PID_KD_MAX) v = PID_KD_MAX;
      pidSetKd(v);
    } break;
    case P_SP: {
      long v = targetGet() + semn * SETPOINT_STEP;
      if (v < SETPOINT_MIN) v = SETPOINT_MIN;
      if (v > SETPOINT_MAX) v = SETPOINT_MAX;
      targetSet(v);
    } break;
  }
}

// ── Mesaj homing ─────────────────────────────────────────────

void meniuShowHoming() {
  lcd.setCursor(0, 0); lcd.print(F("<      Homing       >"));
  lcd.setCursor(0, 1); lcd.print(F("  Motor -> pozitia 0"));
  lcd.setCursor(0, 2); lcd.print(F("                    "));
  lcd.setCursor(0, 3); lcd.print(F("Stand PID   [HOMING]"));
}

// ── Init ──────────────────────────────────────────────────────

void meniuInit() {
  delay(100);
  lcd.init();
  lcd.begin(LCD_COLS, LCD_ROWS);
  delay(50);
  lcd.backlight();
  delay(10);
  lcd.clear();
  lcd.home();
  delay(10);

  // Eticheta statica pe randul 3
  lcd.setCursor(0, 3);
  lcd.print(F("Stand PID"));

  // Fortam redesenarea completa
  _lastSel = -1;
  _lastKp = _lastKi = _lastKd = -1;
  _lastSp  = LONG_MAX;
  _lastPoz = _lastErr = LONG_MAX;
  _lastActive = !pidIsActive();

  deseneazaSelector();
  deseneazaValoare();
  deseneazaLive(0, 0);
  deseneazaStatus();
}

// ── Proceseaza eveniment ──────────────────────────────────────

void meniuProceseaza(JoyEvent ev) {
  switch (ev) {
    case JOY_LEFT:
      _sel = (_sel - 1 + P_COUNT) % P_COUNT;
      break;
    case JOY_RIGHT:
      _sel = (_sel + 1) % P_COUNT;
      break;
    case JOY_UP:
      modificaValoare(+1);
      break;
    case JOY_DOWN:
      modificaValoare(-1);
      break;
    case JOY_PRESS_SHORT:
      _cursorHidden = true;
      _tCursorHide  = millis();
      break;
    case JOY_PRESS_LONG:
      pidSetActive(!pidIsActive());
      break;
    case JOY_PRESS_DOUBLE:
      targetSet(0);
      pidSetActive(true);
      _lastSp      = LONG_MAX;  // forteaza redesenare valoare SP daca e selectat
      _tHomeFlash  = millis();
      deseneazaValoare();
      deseneazaStatus();
      break;
    default:
      break;
  }

  if (_cursorHidden && (millis() - _tCursorHide) > 200) {
    _cursorHidden = false;
  }

  bool selChanged    = (_sel != _lastSel);
  bool cursorChanged = (_cursorHidden != _lastCursorHidden);
  bool valueChanged  = false;

  switch (_sel) {
    case P_KP: valueChanged = (pidGetKp() != _lastKp); break;
    case P_KI: valueChanged = (pidGetKi() != _lastKi); break;
    case P_KD: valueChanged = (pidGetKd() != _lastKd); break;
    case P_SP: valueChanged = (targetGet() != _lastSp); break;
  }

  if (selChanged || cursorChanged) {
    deseneazaSelector();
    deseneazaValoare();
    _lastSel          = _sel;
    _lastCursorHidden = _cursorHidden;
  } else if (valueChanged) {
    deseneazaValoare();
  }

  _lastKp = pidGetKp();
  _lastKi = pidGetKi();
  _lastKd = pidGetKd();
  _lastSp = targetGet();

  deseneazaStatus();
}

// ── Update live ───────────────────────────────────────────────

void meniuUpdateLive(long poz, long err) {
  unsigned long acum = millis();
  if (acum - _tLastLive < LIVE_UPDATE_MS) return;
  _tLastLive = acum;

  if (poz != _lastPoz || err != _lastErr) {
    deseneazaLive(poz, err);
    _lastPoz = poz;
    _lastErr = err;
  }

  if (_cursorHidden && (acum - _tCursorHide) > 200) {
    _cursorHidden = false;
    deseneazaSelector();
    _lastCursorHidden = false;
  }

  deseneazaStatus();
}
