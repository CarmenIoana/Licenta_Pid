#pragma once
#include <Arduino.h>

// ============================================================
//  joystick.h - KY-023 cu detectie eveniment
//
//  Foloseste joystickInit() in setup() si apoi
//  apeleaza joystickGetEvent() la fiecare iteratie din loop().
//  Returneaza JOY_NONE daca nu se intampla nimic.
// ============================================================

enum JoyEvent {
  JOY_NONE = 0,
  JOY_UP,
  JOY_DOWN,
  JOY_LEFT,
  JOY_RIGHT,
  JOY_PRESS_SHORT,   // apasare scurta (< JOY_BTN_LONG_PRESS)
  JOY_PRESS_LONG,    // apasare lunga (>= JOY_BTN_LONG_PRESS)
  JOY_PRESS_DOUBLE   // dublu-click rapid (<500ms intre doua scurte) -> Go Home
};

void     joystickInit();
JoyEvent joystickGetEvent();
