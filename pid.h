#pragma once
#include <Arduino.h>

// ============================================================
//  pid.h - calcul PID pur (nu actioneaza motorul)
// ============================================================

struct PIDResult {
  int  dir;     // -1, 0, +1
  int  pwm;     // 0..255
  long error;   // target - position
};

void pidInit();
void pidReset();   // reseteaza integralul si eprev (la START/STOP)

PIDResult pidCalculeaza(long position, float deltaT, long target);

// Getteri/setteri pentru meniu si display
float pidGetKp();
float pidGetKi();
float pidGetKd();
void  pidSetKp(float v);
void  pidSetKi(float v);
void  pidSetKd(float v);

// Setpoint global (folosit din meniu si din .ino)
long  targetGet();
void  targetSet(long t);

// START/STOP - cand e oprit, .ino-ul nu mai chema motorul
bool  pidIsActive();
void  pidSetActive(bool on);
