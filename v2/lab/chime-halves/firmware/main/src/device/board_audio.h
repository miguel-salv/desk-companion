// The board's speaker and microphone: an ES8311 chip and an amplifier.
// Compiles, but has not run on a real board yet.
#pragma once

bool board_audio_begin();        // after board_begin(). False: no sound
bool board_microphone(bool on);  // what it hears goes to recorder(). False: no microphone
