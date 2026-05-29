#include "grafic.h"
#include "config.h"
#include "pid.h"
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <SPI.h>
#include <limits.h>

// ============================================================
//  grafic.cpp - desen incremental pe TFT ILI9341 (320x240)
//
//  IDEEA: NU redesenam tot graficul la fiecare punct nou.
//  In schimb:
//    - stocam istoricul intr-un ring buffer
//    - cand vine un punct nou, stergem doar coloana de la
//      pozitia x curenta si reprezentam doar acel x
//    - linia de setpoint o redesenam tot pe coloana respectiva
//
//  Astfel timpul SPI per esantion scade de la ~30 ms la ~1-2 ms,
//  iar deltaT din loop ramane stabil.
// ============================================================

Adafruit_ILI9341 tft = Adafruit_ILI9341(TFT_CS, TFT_DC, TFT_RST);

// ── Culori ───────────────────────────────────────────────────
#define COL_BG       ILI9341_BLACK
#define COL_AXA      ILI9341_WHITE
#define COL_GRID     0x2104
#define COL_SETPOINT ILI9341_YELLOW
#define COL_POZITIE  ILI9341_GREEN
#define COL_EROARE   ILI9341_RED
#define COL_TEXT     ILI9341_WHITE

// ── Layout 320x240 landscape ─────────────────────────────────
#define SCR_W    320
#define SCR_H    240
#define GX0       40
#define GY0       20
#define GW       250
#define GH       150
#define ORIG_X   GX0
#define ORIG_Y   (GY0 + GH)
#define STATUS_Y (GY0 + GH + 20)

// ── Domenii dinamice ─────────────────────────────────────────
static long _pozMin =    0;
static long _pozMax = 1200;
static long _errMax =  400;

// ── Ring buffer pentru istoric ───────────────────────────────
static int16_t _bufPoz[GW];
static int16_t _bufErr[GW];
static long    _bufSp [GW];
static bool    _bufValid[GW];
static int     _colCurent = 0;   // coloana unde scriem urmatorul sample

// ── Cache status pentru a evita redesen inutil ───────────────
static long _lastPoz = LONG_MIN, _lastSp = LONG_MIN, _lastErr = LONG_MIN;
static int  _lastPwm = -1;

// ────────────────────────────────────────────────────────────
//  Mapari valoare -> y pixel
// ────────────────────────────────────────────────────────────
static int16_t mapaPozY(long val) {
  val = constrain(val, _pozMin, _pozMax);
  return (int16_t)(ORIG_Y - (long)(val - _pozMin) * GH / (_pozMax - _pozMin));
}

static int16_t mapaErrY(long val) {
  val = constrain(val, -_errMax, _errMax);
  int16_t mid = GY0 + GH / 2;
  return (int16_t)(mid - (long)val * (GH / 2) / _errMax);
}

// Returneaza true daca y se afla pe una din liniile gridului
static bool esteLinieGrid(int16_t y) {
  for (int i = 1; i <= 4; i++) {
    if (y == GY0 + (GH * i) / 5) return true;
  }
  return false;
}

// ────────────────────────────────────────────────────────────
//  Desenare statica: axe + grid + legenda (o singura data)
// ────────────────────────────────────────────────────────────
static void deseneazaCadru() {
  // Rame stanga/dreapta/sus/jos
  tft.drawFastVLine(ORIG_X,      GY0, GH, COL_AXA);
  tft.drawFastVLine(ORIG_X + GW, GY0, GH, COL_AXA);
  tft.drawFastHLine(ORIG_X, ORIG_Y, GW + 1, COL_AXA);
  tft.drawFastHLine(ORIG_X, GY0,    GW + 1, COL_AXA);

  // Linii grid orizontale
  for (int i = 1; i <= 4; i++) {
    int16_t y = GY0 + (GH * i) / 5;
    tft.drawFastHLine(ORIG_X + 1, y, GW - 1, COL_GRID);
  }

  // Etichete axe
  tft.setTextSize(1);
  tft.setTextColor(COL_POZITIE, COL_BG);
  tft.setCursor(2, GY0);         tft.print(_pozMax);
  tft.setCursor(2, ORIG_Y - 8);  tft.print(_pozMin);

  tft.setTextColor(COL_EROARE, COL_BG);
  tft.setCursor(ORIG_X + GW + 3, GY0);        tft.print('+'); tft.print(_errMax);
  tft.setCursor(ORIG_X + GW + 3, ORIG_Y - 8); tft.print('-'); tft.print(_errMax);

  // Legenda
  tft.setCursor(GX0 + 5, 5);
  tft.setTextColor(COL_SETPOINT, COL_BG); tft.print(F("SP "));
  tft.setTextColor(COL_POZITIE,  COL_BG); tft.print(F("Poz "));
  tft.setTextColor(COL_EROARE,   COL_BG); tft.print(F("Err"));
}

// ────────────────────────────────────────────────────────────
//  Status text (in-place, fara fillRect global)
// ────────────────────────────────────────────────────────────
static void afiseazaStatus(long poz, long sp, long err, int pwm) {
  tft.setTextSize(1);

  // Rand 1: parametri PID si setpoint (rar se schimba dar
  // ii redesenam doar daca s-a schimbat ceva, ca sa nu clipim)
  static float lastKp = -1, lastKi = -1, lastKd = -1;
  float kp = pidGetKp(), ki = pidGetKi(), kd = pidGetKd();
  if (kp != lastKp || ki != lastKi || kd != lastKd || sp != _lastSp) {
    tft.fillRect(0, STATUS_Y, SCR_W, 12, COL_BG);
    tft.setTextColor(COL_TEXT, COL_BG);
    tft.setCursor(5,   STATUS_Y + 2); tft.print(F("Kp:")); tft.print(kp, 2);
    tft.setCursor(60,  STATUS_Y + 2); tft.print(F("Ki:")); tft.print(ki, 3);
    tft.setCursor(115, STATUS_Y + 2); tft.print(F("Kd:")); tft.print(kd, 2);
    tft.setCursor(170, STATUS_Y + 2); tft.print(F("SP:")); tft.print(sp);
    lastKp = kp; lastKi = ki; lastKd = kd;
  }

  // Rand 2: valori live (poz/err/pwm). Stergem doar dreptunghiul
  // de pe rand si rescriem; e suficient de mic ca sa nu clipeasca.
  if (poz != _lastPoz || err != _lastErr || pwm != _lastPwm) {
    tft.fillRect(0, STATUS_Y + 14, SCR_W, 12, COL_BG);

    tft.setTextColor(COL_POZITIE, COL_BG);
    tft.setCursor(5,   STATUS_Y + 15); tft.print(F("Poz:")); tft.print(poz);

    tft.setTextColor(COL_EROARE, COL_BG);
    tft.setCursor(100, STATUS_Y + 15); tft.print(F("Err:")); tft.print(err);

    tft.setTextColor(COL_TEXT, COL_BG);
    tft.setCursor(195, STATUS_Y + 15); tft.print(F("PWM:")); tft.print(pwm);
  }

  _lastPoz = poz; _lastSp = sp; _lastErr = err; _lastPwm = pwm;
}

// ────────────────────────────────────────────────────────────
//  Init / reset
// ────────────────────────────────────────────────────────────
void graficInit() {
  tft.begin();
  tft.setRotation(1);
  delay(50);

  tft.fillScreen(COL_BG);
  deseneazaCadru();
  graficReset();

  tft.setTextColor(COL_TEXT, COL_BG);
  tft.setTextSize(1);
  tft.setCursor(ORIG_X + GW / 2 - 50, STATUS_Y + 30);
  tft.print(F("Stand Laborator PID"));
}

void graficReset() {
  _colCurent = 0;
  for (int i = 0; i < GW; i++) _bufValid[i] = false;
  memset(_bufPoz, 0, sizeof(_bufPoz));
  memset(_bufErr, 0, sizeof(_bufErr));
  memset(_bufSp,  0, sizeof(_bufSp));
  tft.fillRect(ORIG_X + 1, GY0 + 1, GW - 1, GH - 1, COL_BG);
  // redesenam doar liniile de grid din zona graficului
  for (int i = 1; i <= 4; i++) {
    int16_t y = GY0 + (GH * i) / 5;
    tft.drawFastHLine(ORIG_X + 1, y, GW - 1, COL_GRID);
  }
}

// ────────────────────────────────────────────────────────────
//  Adaugare punct nou (incremental)
// ────────────────────────────────────────────────────────────
void graficAdaugaPunct(long poz, long sp, long err, int pwm) {
  // Daca SP iese din scala curenta, recalibram (rar) -> reset complet
  if (sp > _pozMax)               { _pozMax = sp + 100; graficReset(); }
  if (sp < _pozMin && sp >= 0)    { _pozMin = sp - 100; graficReset(); }

  // Coloana fizica pe ecran unde scriem
  int16_t x = ORIG_X + 1 + _colCurent;

  // 1) Stergem coloana curenta (1px latime) si redesenam pixelii
  //    de grid de pe acea coloana
  tft.drawFastVLine(x, GY0 + 1, GH - 1, COL_BG);
  for (int i = 1; i <= 4; i++) {
    int16_t yg = GY0 + (GH * i) / 5;
    tft.drawPixel(x, yg, COL_GRID);
  }

  // 2) Salvam in buffer
  _bufPoz[_colCurent] = (int16_t)constrain(poz, -32000L, 32000L);
  _bufErr[_colCurent] = (int16_t)constrain(err, -32000L, 32000L);
  _bufSp [_colCurent] = sp;
  _bufValid[_colCurent] = true;

  // 3) Desenam cei trei pixeli pentru sample-ul nou
  tft.drawPixel(x, mapaPozY(poz), COL_POZITIE);
  tft.drawPixel(x, mapaErrY(err), COL_EROARE);
  tft.drawPixel(x, mapaPozY(sp),  COL_SETPOINT);

  // 4) "Cursor" - o mica linie verticala dupa coloana scrisa,
  //    ca sa se vada unde scriem acum (efect de osciloscop)
  int16_t xCursor = ORIG_X + 1 + ((_colCurent + 1) % GW);
  // doar daca nu e marginea
  if (xCursor > ORIG_X && xCursor < ORIG_X + GW) {
    tft.drawFastVLine(xCursor, GY0 + 1, GH - 1, ILI9341_DARKGREY);
  }

  // 5) Avansam coloana (ring)
  _colCurent = (_colCurent + 1) % GW;

  // 6) Status
  afiseazaStatus(poz, sp, err, pwm);
}
