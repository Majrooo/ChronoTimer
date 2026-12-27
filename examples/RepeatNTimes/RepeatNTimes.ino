/*
 * RepeatNTimes - blink the LED a fixed number of times after a button press.
 *
 * ChronoTimer::repeat(period, count) fires exactly `count` times and then stops
 * by itself, so there is no counter variable in the sketch. trigger() makes the
 * first firing happen right away - the LED starts blinking the moment the
 * button is pressed instead of one full period later.
 */
#include <ChronoTimer.h>

const uint8_t BUTTON_PIN = 4;

// Some boards (e.g. a generic ESP32 dev board) do not define LED_BUILTIN.
#ifndef LED_BUILTIN
#define LED_BUILTIN 2
#endif

ChronoDebounce debounce(50);   // one accepted press per 50 ms
ChronoTimer blink;             // stopped until the button is pressed

void setup() {
  Serial.begin(115200);
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  pinMode(LED_BUILTIN, OUTPUT);
  Serial.println(F("Press the button: the LED blinks 5 times"));
}

void loop() {
  if (digitalRead(BUTTON_PIN) == LOW && debounce.accept()) {
    blink.begin(200, 5);       // 5 shots, 200 ms apart
    blink.trigger();           // fire the first shot right now
    Serial.print(F("Blinking 5 times, shots left: "));
    Serial.println(blink.repeatsLeft());
  }

  if (blink.due()) {
    digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN));
    if (blink.isStopped()) {   // the last (5th) shot was just fired
      digitalWrite(LED_BUILTIN, LOW);
      Serial.println(F("Done."));
    }
  }
}
