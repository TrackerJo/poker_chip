#ifndef SCORE_SERVICE_H
#define SCORE_SERVICE_H

#include "game_state.h"
#include "score_types.h"

struct cJSON;

/* Restore completed hands from a JSON array ordered oldest first. */
bool score_service_parse_hands(const struct cJSON *hands, size_t field_count, GameState *state);

void score_service_fetch_game(GameState *state);

bool score_service_check_game(GameState *state);

// Platform-specific recovery instructions for the current music connection.
const char *score_service_connection_help(ScoreLoadError error);

void score_service_shutdown(void);

typedef enum
{
    SCORE_STORAGE_NO_RESULT,
    SCORE_STORAGE_SAVED,
    SCORE_STORAGE_SAVE_FAILED,
    SCORE_STORAGE_ENDED,
    SCORE_STORAGE_END_FAILED
} ScoreStorageResult;

/* These calls queue work. Poll for the result on the UI thread. */
bool score_service_save_game(const GameState *state);
bool score_service_end_game(const GameState *state);
ScoreStorageResult score_service_check_storage(void);

#endif
