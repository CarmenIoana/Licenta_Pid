#include "motor.h"
#include "config.h"

void motorInit() {
  pinMode(PIN_ENB, OUTPUT);
  pinMode(PIN_IN3, OUTPUT);
  pinMode(PIN_IN4, OUTPUT);
  motorStop();
}

void motorSet(int dir, int pwmVal) {
  if (pwmVal > 255) pwmVal = 255;
  if (pwmVal < 0)   pwmVal = 0;

  analogWrite(PIN_ENB, pwmVal);

  if (dir == 1) {
    digitalWrite(PIN_IN3, LOW);
    digitalWrite(PIN_IN4, HIGH);
  } else if (dir == -1) {
    digitalWrite(PIN_IN3, HIGH);
    digitalWrite(PIN_IN4, LOW);
  } else {
    digitalWrite(PIN_IN3, LOW);
    digitalWrite(PIN_IN4, LOW);
  }
}

void motorStop() {
  analogWrite(PIN_ENB, 0);
  digitalWrite(PIN_IN3, LOW);
  digitalWrite(PIN_IN4, LOW);
}
