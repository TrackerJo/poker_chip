#include "game_settings.h"

#include <limits.h>
#include <string.h>

static const GameSettings point_counter_settings = {
    .kind = GAME_POINT_COUNTER,
    .allow_negative_scores = true,
    .max_players = 8,
    .score_field_count = 1,
    .score_fields = {{.label = "Score", .min_value = INT_MIN, .max_value = INT_MAX}}};

static const GameSettings euchre_settings = {
    .kind = EUCHRE,
    .allow_negative_scores = false,
    .max_players = 2,
    .score_field_count = 1,
    .score_fields = {{.label = "Score", .min_value = 0, .max_value = INT_MAX}}};

static int score_oh_hell_hand(const int values[MAX_SCORE_FIELDS])
{
    int bid = values[OH_HELL_BID];
    return bid == values[OH_HELL_TRICKS] ? 10 + bid : values[OH_HELL_TRICKS];
}

static const GameSettings oh_hell_settings = {
    .kind = OH_HELL,
    .max_players = 7,
    .score_field_count = OH_HELL_FIELD_COUNT,
    .score_fields = {
        [OH_HELL_BID] = {.label = "Bid", .max_value = 17},
        [OH_HELL_TRICKS] = {.label = "Tricks", .max_value = 17},
    },
    .score_hand = score_oh_hell_hand,
};

static int score_pinochle_hand(const int values[MAX_SCORE_FIELDS])
{
    int bid = values[PINOCHLE_BID];
    int points = values[PINOCHLE_POINTS];
    int is_winner = values[PINOCHLE_WINNER];
    return is_winner == 0 ? points : points >= bid ? points
                                                   : -bid;
}

static const GameSettings pinochle_settings = {
    .kind = PINOCHLE,
    .max_players = 7,
    .score_field_count = PINOCHLE_FIELD_COUNT,
    .allow_negative_scores = true,
    .score_fields = {
        [PINOCHLE_BID] = {.label = "Bid", .max_value = 150},
        [PINOCHLE_POINTS] = {.label = "Points", .max_value = 150, .hidden = true},
        [PINOCHLE_WINNER] = {.label = "Winner", .max_value = 1, .hidden = true}},
    .score_hand = score_pinochle_hand,
};

static const GameSettings cribbage_settings = {
    .kind = CRIBBAGE,
    .allow_negative_scores = false,
    .max_players = 4,
    .score_field_count = 1,
    .score_fields = {{.label = "Score", .min_value = 0, .max_value = 120}}};

static const struct {
    const char *key;
    const GameSettings *settings;
} modes[] = {
    {"point_counter", &point_counter_settings},
    {"euchre", &euchre_settings},
    {"oh_hell", &oh_hell_settings},
    {"pinochle", &pinochle_settings},
    {"cribbage", &cribbage_settings},
};

const GameSettings *game_settings_for_kind(GameKind kind)
{
    for (size_t i = 0; i < sizeof modes / sizeof modes[0]; i++) {
        if (modes[i].settings->kind == kind) {
            return modes[i].settings;
        }
    }

    return NULL;
}

const GameSettings *game_settings_for_key(const char *key)
{
    if (key == NULL) {
        return NULL;
    }

    for (size_t i = 0; i < sizeof modes / sizeof modes[0]; i++) {
        if (strcmp(key, modes[i].key) == 0) {
            return modes[i].settings;
        }
    }

    return NULL;
}

const char *game_settings_key_for_kind(GameKind kind)
{
    for (size_t i = 0; i < sizeof modes / sizeof modes[0]; i++) {
        if (modes[i].settings->kind == kind) {
            return modes[i].key;
        }
    }

    return NULL;
}
