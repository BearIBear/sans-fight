#include "raylib.h"
#include "playback.h"
#include "audio.h"
#include <stdatomic.h>

extern const unsigned char music_data[];
extern const int music_bytes;
static Music music;
static AudioStream hurt_stream;
static Sound effects[S_COUNT];
static bool audio_ready, music_ready, hurt_ready;
static bool muted, suspended;

enum { HELD = 1, START_HURT = 2, RESET_HURT = 4 };

static atomic_uint hurt_flags;

static void stream_hurt(void *buffer, unsigned frames) {
    static HurtPlayer player;
    // Сохраняем HELD между вызовами, остальные флаги нужны только один раз
    unsigned flags = atomic_fetch_and(&hurt_flags, HELD);
    if (flags & RESET_HURT) {
        player = (HurtPlayer){0};
    }
    hurt_render(&player, flags & START_HURT, flags & HELD, buffer, frames);
}

void start_audio(void) {
    InitAudioDevice();
    audio_ready = IsAudioDeviceReady();
    if (!audio_ready) {
        return;
    }
    for (int i = 0; i < S_COUNT; ++i) {
        if (i == S_HURT) {
            continue;
        }
        Wave wave = {clips[i].length, SAMPLE_RATE, 16, 1, (void *)clips[i].samples};
        effects[i] = LoadSoundFromWave(wave);
        if (IsSoundValid(effects[i])) {
            SetSoundVolume(effects[i], clips[i].gain);
        }
    }
    hurt_stream = LoadAudioStream(SAMPLE_RATE, 16, 1);
    hurt_ready = IsAudioStreamValid(hurt_stream);
    if (hurt_ready) {
        SetAudioStreamCallback(hurt_stream, stream_hurt);
        PlayAudioStream(hurt_stream);
    }
    music = LoadMusicStreamFromMemory(".ogg", music_data, music_bytes);
    music_ready = IsMusicValid(music);
    if (music_ready) {
        music.looping = true;
        SetMusicVolume(music, 0.30f);
        PlayMusicStream(music);
    }
}

void play_cues(unsigned cues, bool touching) {
    if (!audio_ready) {
        return;
    }
    // Аудиопоток должен услышать даже касание длиной в один шаг
    if (cues & (1u << S_HURT)) {
        atomic_fetch_or(&hurt_flags, START_HURT | (touching ? HELD : 0));
    }
    if (!touching) {
        atomic_fetch_and(&hurt_flags, ~(unsigned)HELD);
    }
    for (int i = 0; i < S_COUNT; ++i) {
        if (i != S_HURT && (cues & (1u << i)) && IsSoundValid(effects[i])) {
            PlaySound(effects[i]);
        }
    }
}

void restart_audio(void) {
    if (!audio_ready) {
        return;
    }
    for (int i = 0; i < S_COUNT; ++i) {
        if (i == S_HURT || !IsSoundValid(effects[i])) {
            continue;
        }
        if (suspended) {
            ResumeSound(effects[i]);
        }
        StopSound(effects[i]);
    }
    atomic_store(&hurt_flags, RESET_HURT);
    if (music_ready) {
        if (suspended) {
            ResumeMusicStream(music);
        }
        StopMusicStream(music);
        PlayMusicStream(music);
        if (suspended) {
            PauseMusicStream(music);
        }
    }
}

void update_audio(bool pause, bool toggle_music) {
    if (!audio_ready) {
        return;
    }
    if (music_ready && toggle_music) {
        muted = !muted;
        SetMusicVolume(music, muted ? 0.0f : 0.30f);
    }
    if (pause != suspended) {
        suspended = pause;
        for (int i = 0; i < S_COUNT; ++i) {
            if (i == S_HURT || !IsSoundValid(effects[i])) {
                continue;
            }
            if (pause && IsSoundPlaying(effects[i])) {
                PauseSound(effects[i]);
            } else if (!pause) {
                ResumeSound(effects[i]);
            }
        }
        if (pause) {
            if (music_ready) {
                PauseMusicStream(music);
            }
            if (hurt_ready) {
                PauseAudioStream(hurt_stream);
            }
        } else {
            if (music_ready) {
                ResumeMusicStream(music);
            }
            if (hurt_ready) {
                ResumeAudioStream(hurt_stream);
            }
        }
    }
    if (music_ready && !pause) {
        UpdateMusicStream(music);
    }
}

void close_audio(void) {
    if (!audio_ready) {
        return;
    }
    if (music_ready) {
        UnloadMusicStream(music);
    }
    if (hurt_ready) {
        UnloadAudioStream(hurt_stream);
    }
    for (int i = 0; i < S_COUNT; ++i) {
        if (i != S_HURT && IsSoundValid(effects[i])) {
            UnloadSound(effects[i]);
        }
    }
    CloseAudioDevice();
}
