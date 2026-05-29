#pragma once
#include <Arduino.h>

void motorInit();
void motorSet(int dir, int pwm);
void motorStop();
