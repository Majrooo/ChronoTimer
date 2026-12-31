/*
 * RateLimit - at most 5 attempts per 30 seconds (sliding window).
 *
 * ChronoRate<N> counts events inside a sliding time window: at most maxCount
 * events per windowMs, kept in a ring of N timestamp slots (rule: N >= maxCount;
 * a larger maxCount is clamped to N).
 *
 * tryAcquire() is the gate: it records the attempt only when it is accepted,
 * so rejected attempts do NOT extend the window - a client that keeps retrying
 * cannot stay locked out forever. hit() is the other direction: it records an
 * event and then reports whether the limit was reached (record-and-report).
 *
 * ChronoRate vs ChronoDebounce: ChronoDebounce enforces a *minimum time*
 * between two events (one event, spaced out), ChronoRate caps *how many*
 * events may happen inside a window (a burst up to the limit, then silence).
 */
#include <ChronoTimer.h>

const uint8_t BUTTON_PIN = 2;
const uint8_t MAX_ATTEMPTS = 5;
const uint32_t WINDOW_MS = 30000UL;

ChronoRate<8> attempts;        // ring of 8 slots: N >= MAX_ATTEMPTS

void setup() {
  Serial.begin(115200);
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  Serial.println(F("Press the button: 5 attempts per 30 s window"));
}

void loop() {
  static bool wasDown = false;
  bool down = (digitalRead(BUTTON_PIN) == LOW);

  if (down && !wasDown) {                      // one event per press
    if (attempts.tryAcquire(MAX_ATTEMPTS, WINDOW_MS)) {
      Serial.print(F("attempt "));
      Serial.print(attempts.count(WINDOW_MS));
      Serial.print(F("/"));
      Serial.println(MAX_ATTEMPTS);
    } else {
      Serial.println(F("rate limited - wait for the window to slide"));
    }
  }
  wasDown = down;
}
