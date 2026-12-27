/*
 * Debounce - button (or sensor) events limited to one per lock time.
 *
 * ChronoDebounce::accept() returns true the first time it is called and then
 * at most once per lock period; the lock restarts itself on every accepted
 * event. No delay(), no blocking.
 */
#include <ChronoTimer.h>

const uint8_t BUTTON_PIN = 2;

ChronoDebounce debounce(50);     // at most 20 events per second

void setup() {
  Serial.begin(115200);
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  Serial.println(F("Press the button (active low)"));
}

void loop() {
  if (digitalRead(BUTTON_PIN) == LOW && debounce.accept()) {
    Serial.print(F("accepted, next one in "));
    Serial.print(debounce.lock());
    Serial.println(F(" ms"));
  }
}
