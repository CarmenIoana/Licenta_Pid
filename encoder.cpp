#include "encoder.h"
#include "config.h"
#include <util/atomic.h>

volatile long _encoderCount = 0;

// ISR identica cu cea din codul simplu: pe front crescator pe A,
// citeste B si incrementeaza/decrementeaza
static void readEncoder() {
  int b = digitalRead(PIN_ENCB);
  if (b > 0) {
    _encoderCount++;
  } else {
    _encoderCount--;
  }
}

void encoderInit() {
  pinMode(PIN_ENCA, INPUT_PULLUP);
  pinMode(PIN_ENCB, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PIN_ENCA), readEncoder, RISING);
}

long encoderGetPozitie() {
  long val;
  ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
    val = _encoderCount;
  }
  return val;
}

void encoderReset() {
  ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
    _encoderCount = 0;
  }
}
