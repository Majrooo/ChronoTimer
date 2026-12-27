/*
 * BlinkWithoutDelay - the classic blink, without delay().
 *
 * A ChronoTimer starts running when it is constructed, so a global instance
 * blinks from boot with a single due() call in loop().
 */
#include <ChronoTimer.h>

// Some boards (e.g. a generic ESP32 dev board) do not define LED_BUILTIN.
#ifndef LED_BUILTIN
#define LED_BUILTIN 2
#endif

ChronoTimer blink(500);   // 500 ms period, running from boot

void setup() {
  pinMode(LED_BUILTIN, OUTPUT);
}

void loop() {
  if (blink.due()) {
    digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN));
  }
  // ... do other work here, nothing blocks
}
