/*
 * RateLimit - at most 5 attempts per 30 seconds (sliding window).
 *
 * ChronoRate<N> counts events inside a sliding time window: at most maxCount
 * events per windowMs, kept in a ring of N timestamps (keep N > maxCount).
 * This is the classic "too many requests" / login-attempt pattern.
 *
 * ChronoRate vs ChronoDebounce: ChronoDebounce enforces a *minimum time*
 * between two events (one event, spaced out), ChronoRate caps *how many*
 * events may happen inside a window (a burst up to the limit, then silence).
 *
 * The example uses the check-then-record form (rejecting an attempt does not
 * extend the window). The one-line equivalent is hit(maxCount, windowMs).
 */
#include <ChronoTimer.h>

const uint8_t BUTTON_PIN = 2;
const uint8_t MAX_ATTEMPTS = 5;
const uint32_t WINDOW_MS = 30000UL;

ChronoRate<8> attempts;        // ring of 8 slots: N > MAX_ATTEMPTS

void setup() {
  Serial.begin(115200);
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  Serial.println(F("Press the button: 5 attempts per 30 s window"));
}

void loop() {
  static bool wasDown = false;
  bool down = (digitalRead(BUTTON_PIN) == LOW);

  if (down && !wasDown) {                      // one event per press
    if (attempts.count(WINDOW_MS) >= MAX_ATTEMPTS) {
      Serial.print(F("rate limited: "));
      Serial.print(attempts.count(WINDOW_MS));
      Serial.print(F("/"));
      Serial.print(MAX_ATTEMPTS);
      Serial.println(F(" attempts - wait for the window to slide"));
    } else {
      attempts.note();                         // record the accepted attempt
      Serial.print(F("attempt "));
      Serial.print(attempts.count(WINDOW_MS));
      Serial.print(F("/"));
      Serial.println(MAX_ATTEMPTS);
    }
  }
  wasDown = down;
}
