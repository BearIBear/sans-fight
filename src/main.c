#include "raylib.h"
#include "battle.h"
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
    unsigned flags = atomic_fetch_and(&hurt_flags, HELD);
    if (flags & RESET_HURT) {
        player = (HurtPlayer){0};
    }
    hurt_render(&player, flags & START_HURT, flags & HELD, buffer, frames);
}

static void start_audio(void) {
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

static void play(unsigned cues, bool touching) {
    if (!audio_ready) {
        return;
    }
    // Даже если касание заняло один шаг, начало дождётся аудиопотока.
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

static void restart_audio(void) {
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

static void update_audio(bool pause) {
    if (!audio_ready) {
        return;
    }
    if (music_ready && IsKeyPressed(KEY_M)) {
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

static void close_audio(void) {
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

static uint32_t pixels[WIDTH * HEIGHT];

static Input read_input(void) {
    bool right = IsKeyDown(KEY_RIGHT) || IsKeyDown(KEY_D);
    bool left = IsKeyDown(KEY_LEFT) || IsKeyDown(KEY_A);
    bool up = IsKeyDown(KEY_UP) || IsKeyDown(KEY_W);
    bool down = IsKeyDown(KEY_DOWN) || IsKeyDown(KEY_S);
    bool jump = IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W);
    bool next = IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D);
    bool prev = IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A);
    bool down_press = IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S);
    return (Input){.dx = right - left,
                   .dy = down - up,
                   .move = next - prev,
                   .row = down_press - jump,
                   .ok = IsKeyPressed(KEY_Z) || IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE),
                   .back = IsKeyPressed(KEY_X) || IsKeyPressed(KEY_BACKSPACE),
                   .jump = jump,
                   .focus = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT)};
}

int main(void) {
    SetConfigFlags(FLAG_WINDOW_RESIZABLE);
    InitWindow(WIDTH, HEIGHT, "Sans | Bone Battle");
    SetWindowMinSize(WIDTH, HEIGHT);
    int monitor = GetCurrentMonitor();
    if (GetMonitorHeight(monitor) >= 1060 && GetMonitorWidth(monitor) >= 1280) {
        SetWindowSize(2 * WIDTH, 2 * HEIGHT);
        SetWindowPosition((GetMonitorWidth(monitor) - 2 * WIDTH) / 2,
                          (GetMonitorHeight(monitor) - 2 * HEIGHT) / 2);
    }
    Image image = {pixels, WIDTH, HEIGHT, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    Texture2D texture = LoadTextureFromImage(image);
    SetTextureFilter(texture, TEXTURE_FILTER_POINT);
    SetTargetFPS(60);
    start_audio();
    Battle game;
    battle_init(&game);
    double elapsed = 0;
    Input pending = {0};
    bool paused = false;
    while (!WindowShouldClose()) {
        if (IsKeyPressed(KEY_F11)) {
            ToggleBorderlessWindowed();
        }
        if (IsKeyPressed(KEY_R)) {
            restart_audio();
            battle_start(&game, game.rules);
            paused = false;
            elapsed = 0;
            pending = (Input){0};
        }
        if (IsKeyPressed(KEY_P)) {
            paused = !paused;
        }
        bool freeze = paused || !IsWindowFocused();
        update_audio(freeze);
        if (freeze) {
            elapsed = 0;
            pending = (Input){0};
        } else {
            Input now = read_input();
            // При быстром рендере между двумя кадрами может не быть шага физики.
            now.ok |= pending.ok;
            now.jump |= pending.jump;
            now.back |= pending.back;
            if (!now.move && !now.row) {
                now.move = pending.move;
                now.row = pending.row;
            }
            pending = now;
            double dt = GetFrameTime();
            elapsed += dt > 0.1 ? 0.1 : dt;
            while (elapsed >= 1.0 / HZ) {
                battle_step(&game, pending);
                if (!game.clock) {
                    restart_audio();
                }
                play(game.cues, game.touching);
                pending.move = pending.row = 0;
                pending.ok = pending.jump = pending.back = false;
                elapsed -= 1.0 / HZ;
            }
        }
        render(&game, pixels);
        UpdateTexture(texture, pixels);
        int w = GetScreenWidth(), h = GetScreenHeight();
        int scale = w / WIDTH < h / HEIGHT ? w / WIDTH : h / HEIGHT;
        if (scale < 1) {
            scale = 1;
        }
        Rectangle dest = {(w - WIDTH * scale) / 2, (h - HEIGHT * scale) / 2, WIDTH * scale,
                          HEIGHT * scale};
        BeginDrawing();
        ClearBackground(BLACK);
        DrawTexturePro(texture, (Rectangle){0, 0, WIDTH, HEIGHT}, dest, (Vector2){0, 0}, 0, WHITE);
        if (paused) {
            DrawRectangle(w / 2 - 14, h / 2 - 16, 9, 32, WHITE);
            DrawRectangle(w / 2 + 5, h / 2 - 16, 9, 32, WHITE);
        }
        EndDrawing();
    }
    close_audio();
    UnloadTexture(texture);
    CloseWindow();
    return 0;
}
