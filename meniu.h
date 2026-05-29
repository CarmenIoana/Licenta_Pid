#pragma once
#include <Arduino.h>
#include "joystick.h"

// ============================================================
//  meniu.h - meniu LCD 20x4, controlat prin evenimente joystick
// ============================================================

void meniuInit();
void meniuShowHoming();   // afiseaza mesaj "Homing..." in timp ce motorul merge la 0

// Primeste un eveniment de la joystick si actualizeaza starea
// + LCD-ul. Daca evenimentul e JOY_NONE, nu face nimic.
void meniuProceseaza(JoyEvent ev);

// Apelata periodic ca sa actualizeze valorile live (poz, err)
// pe LCD, throttled intern.
void meniuUpdateLive(long poz, long err);
