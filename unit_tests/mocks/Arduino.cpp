#include "Arduino.h"

MockSerial Serial;

void pinMode(uint8_t pin, uint8_t mode) {}
void analogWrite(uint8_t pin, int val) {}

long map(long x, long in_min, long in_max, long out_min, long out_max) {
  return (x - in_min) * (out_max - out_min) / (in_max - in_min) + out_min;
}

float constrain(float amt, float low, float high) {
  if (amt < low) return low;
  if (amt > high) return high;
  return amt;
}
