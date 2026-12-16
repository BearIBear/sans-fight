#include "raylib.h"
#include "battle.h"
#include "render.h"
#include "playback.h"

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
    return (Input){
        .dx = right - left,
        .dy = down - up,
        .move = next - prev,
        .row = down_press - jump,
        .ok = IsKeyPressed(KEY_Z) || IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE),
        .back = IsKeyPressed(KEY_X) || IsKeyPressed(KEY_BACKSPACE),
        .jump = jump,
        .focus = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT),
    };
}

static void present(Texture2D texture, bool paused) {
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

int main(void) {
    SetConfigFlags(FLAG_WINDOW_RESIZABLE);
    InitWindow(WIDTH, HEIGHT, "Sans | Bone Battle");
    if (!IsWindowReady()) {
        return 1;
    }
    SetWindowMinSize(WIDTH, HEIGHT);
    int monitor = GetCurrentMonitor();
    if (GetMonitorHeight(monitor) >= 1060 && GetMonitorWidth(monitor) >= 1280) {
        SetWindowSize(2 * WIDTH, 2 * HEIGHT);
        SetWindowPosition((GetMonitorWidth(monitor) - 2 * WIDTH) / 2,
                          (GetMonitorHeight(monitor) - 2 * HEIGHT) / 2);
    }
    Image image = {pixels, WIDTH, HEIGHT, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    Texture2D texture = LoadTextureFromImage(image);
    if (!IsTextureValid(texture)) {
        CloseWindow();
        return 1;
    }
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
        update_audio(freeze, IsKeyPressed(KEY_M));
        if (freeze) {
            elapsed = 0;
            pending = (Input){0};
        } else {
            Input now = read_input();
            // Сохраняем нажатия до ближайшего шага физики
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
                play_cues(game.cues, game.touching);
                pending.move = pending.row = 0;
                pending.ok = pending.jump = pending.back = false;
                elapsed -= 1.0 / HZ;
            }
        }
        render(&game, pixels);
        present(texture, paused);
    }
    close_audio();
    UnloadTexture(texture);
    CloseWindow();
    return 0;
}
