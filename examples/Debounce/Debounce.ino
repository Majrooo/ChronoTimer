/*
 * Debounce - button (or sensor) events limited to one per lock time.
 *
 * ChronoDebounce is a rate limiter, not a signal debouncer: accept() returns
 * true the first time it is called and then at most once per lock period, and
 * the lock restarts itself on every accepted event. A held button keeps
 * generating events every lock period, so the example also detects the falling
 * edge (wasDown) - one event per press.
 *
 * For real button contact bouncing use a dedicated library (e.g. Bounce2) and
 * keep ChronoDebounce for what it is good at: remote controls, sensors and
 * cheap repeat limiting.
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
  static bool wasDown = false;
  bool down = (digitalRead(BUTTON_PIN) == LOW);

  if (down && !wasDown && debounce.accept()) {   // edge + rate limit
    Serial.print(F("accepted, next one in "));
    Serial.print(debounce.lock());
    Serial.println(F(" ms"));
  }
  wasDown = down;
}
