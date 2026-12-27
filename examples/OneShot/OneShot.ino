/*
 * OneShot - a single 3 second event triggered by a button.
 *
 * A one-shot timer fires once and stops by itself; pressing the button while
 * it runs pauses it, pressing again resumes it with the time it had left.
 */
#include <ChronoTimer.h>

const uint8_t BUTTON_PIN = 2;

ChronoTimer timer;               // stopped until begin() is called

void startOrToggle() {
  if (!timer.isRunning() && !timer.isPaused()) {
    timer.begin(3000, true);     // one-shot: 3 s
    Serial.println(F("Started (3 s one-shot)"));
  } else if (timer.isPaused()) {
    timer.resume();
    Serial.print(F("Resumed, left "));
    Serial.print(timer.remaining());
    Serial.println(F(" ms"));
  } else {
    timer.pause();
    Serial.print(F("Paused at "));
    Serial.print(timer.elapsed());
    Serial.println(F(" ms"));
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(BUTTON_PIN, INPUT_PULLUP);
}

void loop() {
  static bool wasDown = false;
  bool down = (digitalRead(BUTTON_PIN) == LOW);

  if (down && !wasDown) {
    startOrToggle();             // simple edge detection for the demo
  }
  wasDown = down;

  if (timer.due()) {
    Serial.println(F("Time is up!"));
  }
}
