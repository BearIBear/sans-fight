#ifndef DIALOGUE_H
#define DIALOGUE_H
#include <stdbool.h>

typedef enum { NORMAL, SIDE, CLOSED, DARK, WINK_LEFT, WORRIED, LOOK_LEFT } Expression;

typedef struct {
    const char *text;
    Expression face;
    bool arms_out;
} Speech;

enum { SPEECH_COUNT = 5, SPEECH_SPEED = 4 };

const Speech *speech_at(int turn, int page);
const char *menu_text(int turn, bool offer);
extern const char *const food_names[4];
extern const char check_text[];
#endif
