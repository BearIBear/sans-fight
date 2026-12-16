#include "dialogue.h"
#include <stddef.h>

const char *const food_names[] = {"SnowPiece", "SnowPiece", "Pie", "Steak"};
const char check_text[] = "* Sans - 1 ATK 1 DEF\n  The easiest enemy.";

static const Speech first[] = {{"oh, hey, didn't see ya", NORMAL, false},
                               {"how long have you been standing there?", NORMAL, false},
                               {". . .", NORMAL, false},
                               {"dumb question, eh?", SIDE, false},
                               {"anyways...", CLOSED, false},
                               {"you have a debt to pay off.", DARK, false}};
static const Speech second[] = {
    {"what? did you really think skipping PL lectures and seminars would go unnoticed?", WINK_LEFT,
     true},
    {"y'know, Loginov puts a lot of effort into them", WINK_LEFT, true},
    {"shame you never bothered to even visit a single one.", DARK, true}};
static const Speech third[] = {
    {"it's kinda funny, really", NORMAL, false},
    {"why even go to ITMO if you have no intention on studying?", NORMAL, false}};
static const Speech fourth[] = {
    {"did you really only apply here to get a diploma?", WORRIED, true}};
static const Speech fifth[] = {{"heh, whatever", LOOK_LEFT, false},
                               {"i guess you paid off your debt", WINK_LEFT, true},
                               {"one last attack and i'll let ya go", NORMAL, false}};

#define GROUP(lines) {lines, (int)(sizeof(lines) / sizeof(lines[0]))}

static const struct {
    const Speech *lines;
    int count;
} groups[SPEECH_COUNT] = {GROUP(first), GROUP(second), GROUP(third), GROUP(fourth), GROUP(fifth)};

const Speech *speech_at(int turn, int page) {
    if (turn < 0 || turn >= SPEECH_COUNT || page < 0 || page >= groups[turn].count) {
        return NULL;
    }
    return &groups[turn].lines[page];
}

const char *menu_text(int turn, bool offer) {
    static const char *const descriptions[] = {
        "* You feel the weight of your\n  sins on your shoulders.",
        "* Sans checks the attendance\n  sheet.",
        "* You try to remember the last\n  lecture you went to.",
        "* The next deadline is getting\n  dangerously close.", "* Sans has one last question."};
    if (offer) {
        return "* Sans is sparing you.\n* Choose FIGHT or MERCY.";
    }
    return descriptions[turn % SPEECH_COUNT];
}
