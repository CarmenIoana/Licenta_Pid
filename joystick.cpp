#include "joystick.h"
#include "config.h"

// ============================================================
//  joystick.cpp
//
//  STARE INTERNA:
//   - directie curenta a stick-ului (centrat / sus / jos / stg / drp)
//   - cand intra in directie noua -> emit eveniment + porneste timer
//     pentru auto-repeat
//   - cat timp ramane in aceeasi directie -> dupa JOY_REPEAT_DELAY ms
//     emite acelasi eveniment la fiecare JOY_REPEAT_RATE ms
//   - cand revine la centru -> reset
//
//  BUTON:
//   - debounce simplu (cand citirea se schimba, nu confirmam pana
//     trece JOY_BTN_DEBOUNCE ms)
//   - cand butonul devine apasat, salvam timpul (tBtnDown)
//   - cand devine eliberat, calculam durata si emitem PRESS_SHORT
//     sau PRESS_LONG dupa caz
// ============================================================

// Directia stick-ului
enum JoyDir { DIR_NONE = 0, DIR_UP, DIR_DOWN, DIR_LEFT, DIR_RIGHT };

static JoyDir       _lastDir       = DIR_NONE;
static unsigned long _tLastEmit    = 0;
static bool         _repeating     = false;

// Buton
static bool         _btnStableState = HIGH;   // pull-up: HIGH = neapasat
static bool         _btnLastRead    = HIGH;
static unsigned long _tBtnLastChange = 0;
static unsigned long _tBtnDown       = 0;
static bool         _btnIsPressed   = false;
static unsigned long _tLastShort    = 0;      // pentru dublu-click
static bool         _pendingDouble  = false;  // al doilea click a inceput in fereastra
#define DOUBLE_CLICK_MS 500

// ────────────────────────────────────────────────────────────
//  Init
// ────────────────────────────────────────────────────────────
void joystickInit() {
  pinMode(PIN_JOY_SW, INPUT_PULLUP);
  // analogRead nu necesita pinMode
}

// ────────────────────────────────────────────────────────────
//  Citeste pozitia stick-ului si o transforma in directie
// ────────────────────────────────────────────────────────────
static JoyDir citesteDirectia() {
  int x = analogRead(PIN_JOY_X);
  int y = analogRead(PIN_JOY_Y);

  // Daca ambele axe sunt deviate, alegem cea cu deviatie mai mare
  // (ca sa nu emitem ambele evenimente in diagonale).
  int devX = abs(x - 512);
  int devY = abs(y - 512);

  if (devX < 100 && devY < 100) return DIR_NONE;

  if (devY > devX) {
    if (y < JOY_LOW_THRESHOLD)  return DIR_UP;     // pe multe module Y mic = sus
    if (y > JOY_HIGH_THRESHOLD) return DIR_DOWN;
  } else {
    if (x < JOY_LOW_THRESHOLD)  return DIR_LEFT;
    if (x > JOY_HIGH_THRESHOLD) return DIR_RIGHT;
  }
  return DIR_NONE;
}

static JoyEvent dirToEvent(JoyDir d) {
  switch (d) {
    case DIR_UP:    return JOY_UP;
    case DIR_DOWN:  return JOY_DOWN;
    case DIR_LEFT:  return JOY_LEFT;
    case DIR_RIGHT: return JOY_RIGHT;
    default:        return JOY_NONE;
  }
}

// ────────────────────────────────────────────────────────────
//  Procesare buton (cu debounce + detectie short/long)
//  Returneaza un eveniment de tip PRESS_* doar la eliberare,
//  altfel JOY_NONE.
// ────────────────────────────────────────────────────────────
static JoyEvent proceseazaButon() {
  bool citire = (digitalRead(PIN_JOY_SW) == LOW);  // LOW = apasat

  unsigned long acum = millis();

  // Debounce: notam momentul cand citirea se schimba
  if (citire != _btnLastRead) {
    _tBtnLastChange = acum;
    _btnLastRead = citire;
  }

  // Daca s-a stabilizat suficient timp si starea s-a schimbat fata
  // de starea curenta confirmata -> aplicam tranzitia
  if ((acum - _tBtnLastChange) > JOY_BTN_DEBOUNCE) {
    if (citire != _btnIsPressed) {
      _btnIsPressed = citire;

      if (_btnIsPressed) {
        // tranzitie apasat -> notam timpul si verificam daca e al doilea click
        _tBtnDown      = acum;
        _pendingDouble = (_tLastShort && (acum - _tLastShort) < DOUBLE_CLICK_MS);
      } else {
        // tranzitie eliberat -> emitem un eveniment
        unsigned long durata = acum - _tBtnDown;
        // Daca al doilea click a inceput in fereastra, e dublu-click
        // indiferent cat a fost tinut (chiar si >1s)
        if (_pendingDouble) {
          _pendingDouble = false;
          _tLastShort    = 0;
          return JOY_PRESS_DOUBLE;
        }
        if (durata >= JOY_BTN_LONG_PRESS) return JOY_PRESS_LONG;
        _tLastShort = acum;
        return JOY_PRESS_SHORT;
      }
    }
  }

  return JOY_NONE;
}

// ────────────────────────────────────────────────────────────
//  API public: returneaza eveniment (sau JOY_NONE)
//  Daca atat butonul cat si stick-ul au evenimente in acelasi
//  apel, butonul are prioritate (e mai rar si mai intentional).
// ────────────────────────────────────────────────────────────
JoyEvent joystickGetEvent() {
  // 1) Buton
  JoyEvent btn = proceseazaButon();
  if (btn != JOY_NONE) return btn;

  // 2) Stick
  JoyDir dir = citesteDirectia();
  unsigned long acum = millis();

  if (dir == DIR_NONE) {
    // Stick centrat -> reset stare repetare
    _lastDir = DIR_NONE;
    _repeating = false;
    return JOY_NONE;
  }

  if (dir != _lastDir) {
    // Directie noua -> emit imediat
    _lastDir   = dir;
    _tLastEmit = acum;
    _repeating = false;
    return dirToEvent(dir);
  }

  // Aceeasi directie ca data trecuta -> verificam auto-repeat
  unsigned long delta = acum - _tLastEmit;
  if (!_repeating) {
    if (delta >= JOY_REPEAT_DELAY) {
      _repeating = true;
      _tLastEmit = acum;
      return dirToEvent(dir);
    }
  } else {
    if (delta >= JOY_REPEAT_RATE) {
      _tLastEmit = acum;
      return dirToEvent(dir);
    }
  }

  return JOY_NONE;
}
