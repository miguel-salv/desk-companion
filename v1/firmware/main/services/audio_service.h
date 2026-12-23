#ifndef AUDIO_SERVICE_H
#define AUDIO_SERVICE_H

#include <Arduino.h>
#include <math.h>
#ifdef KIRBY_SIM
#include <SDL.h>
#include <stdio.h>
#else
#include <driver/i2s.h>
#endif

#ifndef KIRBY_SIM
#define AUDIO_I2S_PORT     I2S_NUM_0
#define AUDIO_PIN_BCLK     6
#define AUDIO_PIN_WS       8
#define AUDIO_PIN_DOUT     4
#endif
#define AUDIO_SAMPLE_RATE  22050
#define AUDIO_ATTEN_SHIFT  2
#ifdef KIRBY_SIM
/* Device I2S levels are tiny (the panel amp makes them audible). SDL is digital. */
#define AUDIO_SINE_SCALE   2048.0f
#define AUDIO_OUT_SHIFT    0
#else
#define AUDIO_SINE_SCALE   64.0f
#define AUDIO_OUT_SHIFT    AUDIO_ATTEN_SHIFT
#endif
#define AUDIO_ALARM_VOLUME 4   // lower than UI sounds
#define AUDIO_GAME_VOLUME  3
#define AUDIO_CHUNK_SAMPLES 128
#define AUDIO_UPDATE_CHUNKS 4
#define AUDIO_SFX_MAX      8
#define AUDIO_QUEUE_MAX    (6 * AUDIO_CHUNK_SAMPLES * 2 * sizeof(int16_t))

typedef struct {
    uint16_t hz;
    uint16_t ms;
    uint8_t  volume;
} audio_note_t;

static bool s_audio_ready = false;
static bool s_playback_on = false;
#ifdef KIRBY_SIM
static SDL_AudioDeviceID s_audio_dev = 0;
#endif

static const uint16_t *s_song_hz;
static const uint16_t *s_song_ms;
static uint8_t s_song_count;
static uint8_t s_song_idx;
static uint8_t s_song_vol;
static bool s_song_loop;
static bool s_song_active;
static bool s_song_is_alarm;

static audio_note_t s_sfx[AUDIO_SFX_MAX];
static uint8_t s_sfx_count;
static uint8_t s_sfx_idx;

static uint16_t s_voice_hz;
static uint8_t  s_voice_vol;
static uint32_t s_voice_remain;
static uint32_t s_voice_total;
static float    s_voice_phase;
static bool     s_voice_on;

static const uint16_t s_alarm_notes_hz[] = {1046, 783, 622, 587, 523, 523, 587, 622, 523, 466, 523, 391, 1046, 783, 622, 587, 523, 523, 587, 622, 698, 587, 466, 523, 391, 523};
static const uint16_t s_alarm_notes_ms[] = {500, 500, 250, 250, 500, 250, 250, 250, 250, 250, 250, 500, 500, 500, 250, 250, 250, 125, 125, 250, 250, 250, 250, 250, 250, 500};

static const uint16_t s_game_notes_hz[] = {
    523, 784, 659, 0, 784, 1046, 784, 0, 659, 784, 523, 0
};
static const uint16_t s_game_notes_ms[] = {
    160, 160, 200, 80, 160, 200, 160, 80, 160, 160, 240, 120
};

static void _audio_ensure_started(void) {
    if (!s_audio_ready || s_playback_on) return;
#ifdef KIRBY_SIM
    SDL_ClearQueuedAudio(s_audio_dev);
    SDL_PauseAudioDevice(s_audio_dev, 0);
#else
    i2s_zero_dma_buffer(AUDIO_I2S_PORT);
    i2s_start(AUDIO_I2S_PORT);
#endif
    s_playback_on = true;
}

static void _audio_begin_playback(void) {
    _audio_ensure_started();
}

static void _audio_end_playback(void) {
    if (!s_audio_ready || !s_playback_on) return;
#ifdef KIRBY_SIM
    SDL_ClearQueuedAudio(s_audio_dev);
#else
    i2s_zero_dma_buffer(AUDIO_I2S_PORT);
    i2s_stop(AUDIO_I2S_PORT);
#endif
    s_playback_on = false;
}

static bool _audio_write_chunk(const int16_t *interleaved, uint16_t n) {
#ifdef KIRBY_SIM
    Uint32 bytes = (Uint32)n * 2u * sizeof(int16_t);
    if (SDL_GetQueuedAudioSize(s_audio_dev) >= AUDIO_QUEUE_MAX)
        return false;
    return SDL_QueueAudio(s_audio_dev, interleaved, bytes) == 0;
#else
    size_t written = 0;
    i2s_write(AUDIO_I2S_PORT, interleaved, n * 2 * sizeof(int16_t), &written, 0);
    return written > 0;
#endif
}

static void _audio_voice_load(uint16_t hz, uint16_t ms, uint8_t volume) {
    s_voice_hz = hz;
    s_voice_vol = volume;
    s_voice_total = ((uint32_t)ms * AUDIO_SAMPLE_RATE) / 1000u;
    if (s_voice_total == 0) s_voice_total = 1;
    s_voice_remain = s_voice_total;
    s_voice_phase = 0.0f;
    s_voice_on = true;
}

static bool _audio_sfx_playing(void) {
    return s_sfx_idx < s_sfx_count;
}

static bool _audio_next_note(void) {
    if (_audio_sfx_playing()) {
        audio_note_t n = s_sfx[s_sfx_idx++];
        _audio_voice_load(n.hz, n.ms, n.volume);
        return true;
    }
    s_sfx_count = 0;
    s_sfx_idx = 0;
    if (s_song_active && s_song_count > 0) {
        _audio_voice_load(s_song_hz[s_song_idx], s_song_ms[s_song_idx], s_song_vol);
        s_song_idx++;
        if (s_song_idx >= s_song_count) {
            if (s_song_loop) s_song_idx = 0;
            else s_song_active = false;
        }
        return true;
    }
    s_voice_on = false;
    return false;
}

static void _audio_enqueue_sfx(const audio_note_t *notes, uint8_t n) {
    if (!s_audio_ready || !notes || n == 0) return;
    if (n > AUDIO_SFX_MAX) n = AUDIO_SFX_MAX;
    for (uint8_t i = 0; i < n; i++)
        s_sfx[i] = notes[i];
    s_sfx_count = n;
    s_sfx_idx = 0;
    _audio_next_note();
    _audio_ensure_started();
}

static void _audio_play_tone(uint16_t freq_hz, uint16_t dur_ms, uint8_t volume) {
    audio_note_t n = {freq_hz, dur_ms, volume};
    _audio_enqueue_sfx(&n, 1);
}

static void _audio_start_song(const uint16_t *hz, const uint16_t *ms,
                             uint8_t count, uint8_t vol, bool loop, bool alarm) {
    if (!s_audio_ready || !hz || !ms || count == 0) return;
    s_song_hz = hz;
    s_song_ms = ms;
    s_song_count = count;
    s_song_idx = 0;
    s_song_vol = vol;
    s_song_loop = loop;
    s_song_active = true;
    s_song_is_alarm = alarm;
    if (!_audio_sfx_playing()) {
        s_voice_on = false;
        _audio_next_note();
    }
    _audio_ensure_started();
}

static void _audio_fill_chunk(int16_t *interleaved, uint16_t n) {
    float phase_step = (s_voice_hz == 0)
        ? 0.0f
        : (2.0f * PI * (float)s_voice_hz / (float)AUDIO_SAMPLE_RATE);
    uint32_t attack = AUDIO_SAMPLE_RATE / 250;
    uint32_t release = AUDIO_SAMPLE_RATE / 200;

    for (uint16_t i = 0; i < n; i++) {
        int16_t sample = 0;
        if (s_voice_on && s_voice_hz != 0 && s_voice_vol != 0) {
            uint32_t played = s_voice_total - s_voice_remain;
            uint32_t env = 255;
            if (played < attack) {
                env = (played * 255u) / (attack ? attack : 1u);
            } else if (s_voice_remain < release) {
                env = (s_voice_remain * 255u) / (release ? release : 1u);
            }

            float s = sinf(s_voice_phase);
            int32_t amp = ((int32_t)s_voice_vol * (int32_t)env) / 255;
            sample = (int16_t)(s * (float)amp * AUDIO_SINE_SCALE);
            sample = (int16_t)(sample >> AUDIO_OUT_SHIFT);

            s_voice_phase += phase_step;
            if (s_voice_phase >= 2.0f * PI) s_voice_phase -= 2.0f * PI;
        }
        interleaved[i * 2] = sample;
        interleaved[i * 2 + 1] = sample;
        if (s_voice_remain > 0) s_voice_remain--;
    }
}

static void audio_service_init(void) {
    if (s_audio_ready) return;

#ifdef KIRBY_SIM
    if (!(SDL_WasInit(SDL_INIT_AUDIO) & SDL_INIT_AUDIO)) {
        if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
            fprintf(stderr, "[kirby-sim] audio unavailable: %s\n", SDL_GetError());
            return;
        }
    }
    SDL_AudioSpec want;
    SDL_zero(want);
    want.freq = AUDIO_SAMPLE_RATE;
    want.format = AUDIO_S16SYS;
    want.channels = 2;
    want.samples = AUDIO_CHUNK_SAMPLES;
    want.callback = NULL;
    s_audio_dev = SDL_OpenAudioDevice(NULL, 0, &want, NULL, 0);
    if (!s_audio_dev) {
        fprintf(stderr, "[kirby-sim] audio open failed: %s\n", SDL_GetError());
        return;
    }
    SDL_PauseAudioDevice(s_audio_dev, 0);
#else
    // Uninstall first in case the driver survived a soft CPU reset (RTC_SW_CPU_RST
    // does not reset I2S on ESP32-S3, so DMA may still be running from before crash).
    i2s_driver_uninstall(AUDIO_I2S_PORT);

    i2s_config_t cfg = {};
    cfg.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX);
    cfg.sample_rate = AUDIO_SAMPLE_RATE;
    cfg.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
    cfg.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
    cfg.communication_format = I2S_COMM_FORMAT_STAND_I2S;
    cfg.intr_alloc_flags = 0;
    cfg.dma_buf_count = 6;
    cfg.dma_buf_len = 128;
    cfg.use_apll = false;
    cfg.tx_desc_auto_clear = true;
    cfg.fixed_mclk = 0;

    i2s_pin_config_t pins = {};
    pins.bck_io_num = AUDIO_PIN_BCLK;
    pins.ws_io_num = AUDIO_PIN_WS;
    pins.data_out_num = AUDIO_PIN_DOUT;
    pins.data_in_num = I2S_PIN_NO_CHANGE;

    if (i2s_driver_install(AUDIO_I2S_PORT, &cfg, 0, NULL) != ESP_OK) return;
    if (i2s_set_pin(AUDIO_I2S_PORT, &pins) != ESP_OK) return;
    if (i2s_set_clk(AUDIO_I2S_PORT, AUDIO_SAMPLE_RATE, I2S_BITS_PER_SAMPLE_16BIT, I2S_CHANNEL_STEREO) != ESP_OK) return;

    i2s_zero_dma_buffer(AUDIO_I2S_PORT);
    i2s_stop(AUDIO_I2S_PORT);
#endif
    s_audio_ready = true;
    s_playback_on = false;
}

static void audio_service_shutdown(void) {
#ifdef KIRBY_SIM
    if (s_audio_dev) {
        SDL_ClearQueuedAudio(s_audio_dev);
        SDL_CloseAudioDevice(s_audio_dev);
        s_audio_dev = 0;
    }
    s_audio_ready = false;
    s_playback_on = false;
#endif
}

static void audio_play_ui_tap(void) {
    // Tap sound intentionally disabled.
}

static void audio_play_ui_click(void) {
    static const audio_note_t n[] = {{784, 16, 6}, {988, 20, 5}};
    _audio_enqueue_sfx(n, 2);
}

static void audio_play_ui_change(void) {
    static const audio_note_t n[] = {{659, 14, 5}, {880, 18, 4}};
    _audio_enqueue_sfx(n, 2);
}

static void audio_play_ui_swipe(void) {
    static const audio_note_t n[] = {{1175, 10, 5}, {988, 12, 4}, {784, 16, 3}};
    _audio_enqueue_sfx(n, 3);
}

static void audio_play_kirby_hop(void) {
    static const audio_note_t n[] = {{784, 40, 6}, {1046, 40, 5}, {1318, 50, 5}};
    _audio_enqueue_sfx(n, 3);
}

static void audio_play_game_start(void) {
    static const audio_note_t n[] = {{523, 60, 6}, {659, 60, 6}, {784, 60, 5}, {1046, 90, 5}};
    _audio_enqueue_sfx(n, 4);
}

static void audio_play_game_catch(void) {
    static const audio_note_t n[] = {{988, 40, 6}, {1318, 50, 5}};
    _audio_enqueue_sfx(n, 2);
}

static void audio_play_game_miss(void) {
    static const audio_note_t n[] = {{330, 80, 5}};
    _audio_enqueue_sfx(n, 1);
}

static void audio_play_game_over(void) {
    static const audio_note_t n[] = {{523, 120, 5}, {392, 120, 5}, {330, 200, 5}};
    _audio_enqueue_sfx(n, 3);
}

static void audio_play_game_speedup(void) {
    static const audio_note_t n[] = {{784, 35, 6}, {988, 35, 6}, {1175, 40, 5}, {1568, 55, 5}};
    _audio_enqueue_sfx(n, 4);
}

static void audio_play_game_highscore(void) {
    static const audio_note_t n[] = {{523, 70, 6}, {659, 70, 6}, {784, 70, 5}, {1046, 80, 5}, {1318, 120, 5}};
    _audio_enqueue_sfx(n, 5);
}

static void audio_start_alarm_song(void) {
    if (!s_audio_ready || (s_song_active && s_song_is_alarm)) return;
    _audio_start_song(s_alarm_notes_hz, s_alarm_notes_ms,
                      (uint8_t)(sizeof(s_alarm_notes_hz) / sizeof(s_alarm_notes_hz[0])),
                      AUDIO_ALARM_VOLUME, true, true);
}

static void audio_stop_alarm_song(void) {
    if (!s_song_active || !s_song_is_alarm) return;
    s_song_active = false;
    s_song_is_alarm = false;
    s_sfx_count = 0;
    s_sfx_idx = 0;
    s_voice_on = false;
    _audio_end_playback();
}

static void audio_start_game_song(void) {
    if (!s_audio_ready) return;
    _audio_start_song(s_game_notes_hz, s_game_notes_ms,
                      (uint8_t)(sizeof(s_game_notes_hz) / sizeof(s_game_notes_hz[0])),
                      AUDIO_GAME_VOLUME, true, false);
}

static void audio_stop_game_song(void) {
    if (!s_song_active || s_song_is_alarm) return;
    s_song_active = false;
    s_song_is_alarm = false;
    if (!_audio_sfx_playing()) {
        s_voice_on = false;
        _audio_end_playback();
    }
}

static void audio_service_update(void) {
    if (!s_audio_ready) return;
    if (!s_voice_on && !_audio_next_note()) {
        if (s_playback_on)
            _audio_end_playback();
        return;
    }

    _audio_ensure_started();
    static int16_t interleaved[AUDIO_CHUNK_SAMPLES * 2];

    for (uint8_t c = 0; c < AUDIO_UPDATE_CHUNKS; c++) {
        if (!s_voice_on && !_audio_next_note())
            break;

        uint16_t n = AUDIO_CHUNK_SAMPLES;
        if (s_voice_remain > 0 && s_voice_remain < n)
            n = (uint16_t)s_voice_remain;

        _audio_fill_chunk(interleaved, n);
        if (s_voice_remain == 0)
            s_voice_on = false;

        if (!_audio_write_chunk(interleaved, n))
            break;
    }

    if (!s_voice_on)
        _audio_next_note();
    if (!s_voice_on && s_playback_on)
        _audio_end_playback();
}
#endif
