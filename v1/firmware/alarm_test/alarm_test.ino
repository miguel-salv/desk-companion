#include <Arduino.h>
#include "../main/services/audio_service.h"

static bool s_started = false;
static uint32_t s_cycle_end_ms = 0;

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("[alarm_test] Starting audio-only alarm test");

  audio_service_init();
  audio_start_alarm_song();
  s_started = true;
}

void loop() {
  if (!s_started) return;

  audio_service_update();

  const uint16_t note_count = sizeof(s_alarm_notes_hz) / sizeof(s_alarm_notes_hz[0]);
  uint32_t melody_ms = 0;
  for (uint16_t i = 0; i < note_count; i++) melody_ms += s_alarm_notes_ms[i];

  if (s_cycle_end_ms == 0) s_cycle_end_ms = millis() + melody_ms;

  if (millis() >= s_cycle_end_ms) {
    audio_stop_alarm_song();
    delay(500);
    audio_start_alarm_song();
    s_cycle_end_ms = millis() + melody_ms;
  }
}
