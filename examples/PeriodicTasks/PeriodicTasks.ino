/*
 * PeriodicTasks - several independent tasks with different periods.
 *
 * Every task gets its own ChronoTimer; loop() polls them all and never blocks.
 * This is the pattern that replaces SimpleTimer / Metro style scheduling
 * without callbacks or a scheduler object.
 */
#include <ChronoTimer.h>

// Some boards (e.g. a generic ESP32 dev board) do not define LED_BUILTIN.
#ifndef LED_BUILTIN
#define LED_BUILTIN 2
#endif

ChronoTimer fastTask(250);     // prints a dot 4 times per second
ChronoTimer slowTask(1000);    // prints a status line once per second
ChronoTimer heartbeat(100);    // toggles the on-board LED 5 times per second

void setup() {
  Serial.begin(115200);
  pinMode(LED_BUILTIN, OUTPUT);
}

void loop() {
  if (fastTask.due()) {
    Serial.print('.');
  }

  if (slowTask.due()) {
    Serial.println(F("1 s elapsed"));
  }

  if (heartbeat.due()) {
    digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN));
  }
}
