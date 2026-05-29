#include "pid.h"
#include "config.h"

// ============================================================
//  pid.cpp - logica EXACT ca in codul simplu, fara apel motor
// ============================================================

static float _kp = PID_KP_DEFAULT;
static float _ki = PID_KI_DEFAULT;
static float _kd = PID_KD_DEFAULT;

static float _eprev     = 0.0f;
static float _eintegral = 0.0f;
static bool  _firstCycle = true;   // suprima derivata la primul ciclu dupa reset

static long  _target  = SETPOINT_DEFAULT;
static bool  _active  = false;

void pidInit() {
  pidReset();
}

void pidReset() {
  _eprev      = 0.0f;
  _eintegral  = 0.0f;
  _firstCycle = true;
}

PIDResult pidCalculeaza(long position, float deltaT, long target) {
  PIDResult r;

  long error = target - position;

  float dedt = 0.0f;
  if (!_firstCycle && deltaT > 0) {
    dedt = (float)(error - _eprev) / deltaT;
  }
  _firstCycle = false;

  _eintegral += (float)error * deltaT;

  float u = _kp * error + _ki * _eintegral + _kd * dedt;

  int dir = 0;
  if (u > 0) dir =  1;
  if (u < 0) dir = -1;

  int pwm = (int)fabs(u);

  // Deadband: in zona moarta oprim si scapam de integral wind-up
  if (abs(error) <= PID_DEADBAND) {
    pwm = 0;
    dir = 0;
    _eintegral = 0;
  } else {
    if (pwm < PID_PWM_MIN) pwm = PID_PWM_MIN;
    if (pwm > PID_PWM_MAX) pwm = PID_PWM_MAX;
  }

  _eprev = error;

  r.dir   = dir;
  r.pwm   = pwm;
  r.error = error;
  return r;
}

float pidGetKp() { return _kp; }
float pidGetKi() { return _ki; }
float pidGetKd() { return _kd; }
void  pidSetKp(float v) { _kp = v; }
void  pidSetKi(float v) { _ki = v; }
void  pidSetKd(float v) { _kd = v; }

long  targetGet()             { return _target; }
void  targetSet(long t)       { _target = t; }

bool  pidIsActive()           { return _active; }
void  pidSetActive(bool on) {
  if (on) pidReset();  // reset mereu la activare (si reactivare)
  _active = on;
}
