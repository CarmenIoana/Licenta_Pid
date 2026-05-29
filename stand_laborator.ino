/*
 * ============================================================
 *  STAND DE LABORATOR PID - Arduino Mega 2560
 *  Motor DC + Encoder + L298N + TFT ILI9341 + LCD 20x4 I2C
 *  + Joystick KY-023
 *
 *  Flux loop:
 *    1. citeste eveniment joystick -> trimite la meniu
 *    2. calcul deltaT
 *    3. citire pozitie encoder
 *    4. daca PID e ACTIV:
 *         - calculeaza PID
 *         - aplica pe motor
 *       altfel:
 *         - motor STOP, pidReset (sa nu se acumuleze integral)
 *    5. update LCD live (poz, err)  [throttled intern la 200 ms]
 *    6. update grafic TFT           [la INTERVAL_GRAFIC ms]
 *    7. telemetrie seriala          [la INTERVAL_SERIAL ms]
 *    8. delay(LOOP_DELAY_MS)
 *
 *  Control utilizator:
 *    - stick STG/DRP : navigare intre Kp/Ki/Kd/SP
 *    - stick SUS/JOS : creste/scade valoarea selectata
 *    - apasare scurta: feedback vizual (clipeste cursor)
 *    - apasare LUNGA (~1s): toggle START/STOP PID
 *    - DUBLU-CLICK (<500ms): Go Home (SP=0, porneste PID) + flash [HOM]
 * ============================================================
 */

#include "config.h"
#include "encoder.h"
#include "motor.h"
#include "pid.h"
#include "grafic.h"
#include "meniu.h"
#include "joystick.h"

// ── Stare globala ────────────────────────────────────────────
static unsigned long prevT   = 0;
static unsigned long tGrafic = 0;
static unsigned long tSerial = 0;

void setup() {
  Serial.begin(9600);

  motorInit();
  encoderInit();
  pidInit();
  joystickInit();
  meniuInit();        // initializeaza LCD-ul I2C (Wire.begin se face intern)
  graficInit();       // initializeaza TFT

  // ── Homing: du motorul la capatul fizic (pozitia 0) ──────────
  Serial.println(F("Homing..."));
  meniuShowHoming();
  {
    long     prevPos  = encoderGetPozitie();
    unsigned long tStuck   = 0;
    unsigned long tTimeout = millis() + HOMING_TIMEOUT_MS;

    motorSet(-1, HOMING_PWM);

    while (millis() < tTimeout) {
      delay(25);
      long pos = encoderGetPozitie();
      if (pos == prevPos) {
        if (!tStuck) tStuck = millis();
        if (millis() - tStuck >= HOMING_STUCK_MS) break;
      } else {
        tStuck  = 0;
        prevPos = pos;
      }
    }

    motorStop();
    delay(200);
    encoderReset();
    targetSet(0);
  }
  Serial.println(F("Homing gata. Pos=0"));
  // ─────────────────────────────────────────────────────────────

  meniuInit();    // redeseneaza LCD-ul normal dupa homing

  prevT = micros();

  Serial.println(F("PID POZITIE - tine apasat joystick 1s ca sa pornesti"));
  Serial.print  (F("Target initial = "));
  Serial.println(targetGet());
}

void loop() {
  // 1. Joystick + meniu
  JoyEvent ev = joystickGetEvent();
  if (ev != JOY_NONE) {
    meniuProceseaza(ev);
  }

  // 2. deltaT
  unsigned long currT  = micros();
  float         deltaT = (currT - prevT) / 1000000.0f;
  prevT = currT;

  // 3. pozitie
  long position = encoderGetPozitie();
  long target   = targetGet();
  long err      = target - position;
  int  pwm      = 0;
  int  dir      = 0;

  // 4. PID doar daca e activ
  if (pidIsActive()) {
    PIDResult r = pidCalculeaza(position, deltaT, target);

    // Limite directionale: blocheaza doar miscarea care adanceste depasirea
    // (PID-ul ramane activ si poate conduce motorul INAPOI spre target)
    if ((position > POS_LIMIT_MAX && r.dir == 1) ||
        (position < POS_LIMIT_MIN && r.dir == -1)) {
      r.pwm = 0;
      r.dir = 0;
    }

    motorSet(r.dir, r.pwm);
    err = r.error;
    pwm = r.pwm;
    dir = r.dir;
  } else {
    motorStop();
    pidReset();   // reseteaza integralul cat suntem in STOP
  }

  // 5. LCD live (throttled intern)
  meniuUpdateLive(position, err);

  // 6. Grafic TFT
  unsigned long acum = millis();
  if (acum - tGrafic >= INTERVAL_GRAFIC) {
    tGrafic = acum;
    graficAdaugaPunct(position, target, err, pwm);
  }

  // 7. Telemetrie seriala
  if (acum - tSerial >= INTERVAL_SERIAL) {
    tSerial = acum;
    Serial.print(F("State: ")); Serial.print(pidIsActive() ? F("RUN") : F("STP"));
    Serial.print(F(" | SP: ")); Serial.print(target);
    Serial.print(F(" | Pos: ")); Serial.print(position);
    Serial.print(F(" | Err: ")); Serial.print(err);
    Serial.print(F(" | PWM: ")); Serial.print(pwm);
    Serial.print(F(" | Dir: ")); Serial.println(dir);
  }

  // 8. Ritm loop
  delay(LOOP_DELAY_MS);
}
