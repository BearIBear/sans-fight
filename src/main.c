#include "raylib.h"
#include "battle.h"
#include "audio.h"

static Sound effects[S_COUNT];
static bool audio_ready;

static void start_audio(void) {
    InitAudioDevice();
    audio_ready=IsAudioDeviceReady();
    if (!audio_ready) return;
    for (int i=0;i<S_COUNT;++i) {
        Wave wave={clips[i].length,SAMPLE_RATE,16,1,(void *)clips[i].samples};
        effects[i]=LoadSoundFromWave(wave);
        if (IsSoundValid(effects[i])) SetSoundVolume(effects[i],clips[i].gain);
    }
}

static void play(unsigned cues, bool touching) {
    if (!audio_ready) return;
    if (!touching) {
        cues &= ~(1u<<S_HURT);
        if (IsSoundValid(effects[S_HURT]) && IsSoundPlaying(effects[S_HURT]))
            StopSound(effects[S_HURT]);
    }
    for (int i=0;i<S_COUNT;++i)
        if ((cues & (1u<<i)) && IsSoundValid(effects[i])) PlaySound(effects[i]);
}

static void silence(void) {
    if (audio_ready) for (int i=0;i<S_COUNT;++i)
        if (IsSoundValid(effects[i])) StopSound(effects[i]);
}

static void close_audio(void) {
    if (!audio_ready) return;
    for (int i=0;i<S_COUNT;++i)
        if (IsSoundValid(effects[i])) UnloadSound(effects[i]);
    CloseAudioDevice();
}

static uint32_t pixels[WIDTH*HEIGHT];

static Input read_input(void) {
    bool right = IsKeyDown(KEY_RIGHT) || IsKeyDown(KEY_D);
    bool left = IsKeyDown(KEY_LEFT) || IsKeyDown(KEY_A);
    bool up = IsKeyDown(KEY_UP) || IsKeyDown(KEY_W);
    bool down = IsKeyDown(KEY_DOWN) || IsKeyDown(KEY_S);
    bool forward = IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D) ||
                   IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S);
    bool jump = IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W);
    bool backward = IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A) || jump;
    return (Input){
        .dx=right-left, .dy=down-up, .move=forward-backward,
        .ok=IsKeyPressed(KEY_Z) || IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE),
        .back=IsKeyPressed(KEY_X) || IsKeyPressed(KEY_BACKSPACE),
        .jump=jump, .focus=IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT)
    };
}

int main(void) {
    SetConfigFlags(FLAG_WINDOW_RESIZABLE);
    InitWindow(WIDTH,HEIGHT,"Sans | Bone Battle");
    SetWindowMinSize(WIDTH,HEIGHT);
    int monitor=GetCurrentMonitor();
    if (GetMonitorHeight(monitor)>=1060 && GetMonitorWidth(monitor)>=1280) {
        SetWindowSize(2*WIDTH,2*HEIGHT);
        SetWindowPosition((GetMonitorWidth(monitor)-2*WIDTH)/2,(GetMonitorHeight(monitor)-2*HEIGHT)/2);
    }
    Image image={pixels,WIDTH,HEIGHT,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    Texture2D texture=LoadTextureFromImage(image);
    SetTextureFilter(texture,TEXTURE_FILTER_POINT);
    SetTargetFPS(60);
    start_audio();
    Battle game;
    battle_init(&game);
    double elapsed=0;
    Input pending={0};
    bool paused=false;
    while (!WindowShouldClose()) {
        if (IsKeyPressed(KEY_F11)) ToggleBorderlessWindowed();
        if (IsKeyPressed(KEY_R)) { silence(); battle_init(&game); paused=false; }
        if (IsKeyPressed(KEY_P)) { paused=!paused; if (paused) silence(); }
        if (paused || !IsWindowFocused()) { elapsed=0; pending=(Input){0}; }
        else {
            Input now=read_input();
            // При быстром рендере между двумя кадрами может не быть шага физики.
            now.ok |= pending.ok;
            now.jump |= pending.jump;
            now.back |= pending.back;
            if (!now.move) now.move=pending.move;
            pending=now;
            double dt=GetFrameTime();
            elapsed += dt>0.1 ? 0.1 : dt;
            while (elapsed>=1.0/HZ) {
                battle_step(&game,pending);
                play(game.cues,game.touching);
                pending.move=0;
                pending.ok=pending.jump=pending.back=false;
                elapsed-=1.0/HZ;
            }
        }
        render(&game,pixels);
        UpdateTexture(texture,pixels);
        int w=GetScreenWidth(), h=GetScreenHeight();
        int scale=w/WIDTH < h/HEIGHT ? w/WIDTH : h/HEIGHT;
        if (scale<1) scale=1;
        Rectangle dest={(w-WIDTH*scale)/2,(h-HEIGHT*scale)/2,WIDTH*scale,HEIGHT*scale};
        BeginDrawing();
        ClearBackground(BLACK);
        DrawTexturePro(texture,(Rectangle){0,0,WIDTH,HEIGHT},dest,(Vector2){0,0},0,WHITE);
        if (paused) {
            DrawRectangle(w/2-14,h/2-16,9,32,WHITE);
            DrawRectangle(w/2+5,h/2-16,9,32,WHITE);
        }
        EndDrawing();
    }
    close_audio();
    UnloadTexture(texture);
    CloseWindow();
    return 0;
}
