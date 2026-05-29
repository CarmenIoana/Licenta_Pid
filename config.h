#pragma once
#include <Arduino.h>

// ============================================================
//  config.h - pini si constante globale
// ============================================================

// ── Pini Motor L298N (canal B: ENB/IN3/IN4 -> OUT3/OUT4) ─────
#define PIN_ENB   5     // PWM (ENB)
#define PIN_IN3   6
#define PIN_IN4   7

// ── Pini Encoder (Mega: D18=INT3, D19=INT2) ──────────────────
#define PIN_ENCA  18    // intrerupere
#define PIN_ENCB  19

// ── Pini TFT ILI9341 (SPI hardware: SCK=52, MOSI=51) ─────────
#define TFT_CS    49
#define TFT_RST   48
#define TFT_DC    47

// ── LCD 20x4 I2C (Mega: SDA=20, SCL=21) ──────────────────────
// Adresa tipica e 0x27. Daca LCD-ul nu raspunde, incearca 0x3F.
#define LCD_I2C_ADDR  0x27
#define LCD_COLS      20
#define LCD_ROWS      4

// ── Joystick KY-023 ──────────────────────────────────────────
#define PIN_JOY_X    A0       // VRx -> stanga/dreapta
#define PIN_JOY_Y    A1       // VRy -> sus/jos
#define PIN_JOY_SW   22       // buton (digital, NU pin de intrerupere)

// Praguri analogice (0..1023, centru ~512)
#define JOY_LOW_THRESHOLD   300
#define JOY_HIGH_THRESHOLD  700

// Auto-repeat (ms): cat asteptam pana incepe repetarea si cat de des
#define JOY_REPEAT_DELAY    350
#define JOY_REPEAT_RATE     150

// Debounce buton (ms) si durata pentru "apasare lunga"
#define JOY_BTN_DEBOUNCE    30
#define JOY_BTN_LONG_PRESS  1000

// ── Parametri PID impliciti ──────────────────────────────────
#define PID_KP_DEFAULT    0.8f
#define PID_KI_DEFAULT    0.02f
#define PID_KD_DEFAULT    0.1f
#define SETPOINT_DEFAULT  850L
#define PID_DEADBAND      50    // zona moarta marita: motor cu 167RPM are inerție mare
#define PID_PWM_MIN       50    // viteza minima redusa: motor poate decelera inainte de stop
#define PID_PWM_MAX       120   // limita viteza maxima -> reduce overshoot

// ── Limite fizice de pozitie (stop automat la depasire) ──────
#define POS_LIMIT_MAX   1050L
#define POS_LIMIT_MIN  -1050L

// ── Homing la pornire ────────────────────────────────────────
#define HOMING_PWM        90    // PWM lent pentru deplasare spre 0
#define HOMING_STUCK_MS  300    // cat timp fara miscare = capatul atins
#define HOMING_TIMEOUT_MS 600

// ── Limite si pasi pentru meniu ──────────────────────────────
#define PID_KP_MIN   0.00f
#define PID_KP_MAX  10.00f
#define PID_KP_STEP  0.01f

#define PID_KI_MIN   0.00f
#define PID_KI_MAX   1.00f
#define PID_KI_STEP  0.01f

#define PID_KD_MIN   0.00f
#define PID_KD_MAX   5.00f
#define PID_KD_STEP  0.01f

#define SETPOINT_MIN  -2000L
#define SETPOINT_MAX   2000L
#define SETPOINT_STEP  10L

// ── Timere (ms) ──────────────────────────────────────────────
#define INTERVAL_GRAFIC   100   // un punct nou la fiecare 100 ms
#define INTERVAL_SERIAL   250   // print debug la fiecare 250 ms
#define LOOP_DELAY_MS     20    // ca in codul simplu
