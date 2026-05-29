#pragma once
#include <Arduino.h>

void graficInit();
void graficReset();
void graficAdaugaPunct(long pozitie, long setpoint, long eroare, int pwm);
