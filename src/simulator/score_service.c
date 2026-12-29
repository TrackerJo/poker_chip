#include "score_service.h"
#include "game_settings.h"

#include <SDL_thread.h>
#include <SDL_atomic.h>

#include <cjson/cJSON.h>
#include <string.h>
#include <stdio.h>
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <unistd.h>
#include <time.h>
#include <sys/stat.h>

typedef struct
{
    SDL_Thread *thread;
    SDL_atomic_t done;
    char body[32768];
} ScoresFetch;

static ScoresFetch score_fetch = {0};
static const char game_state_path[] = "game-state.json";
static const uint64_t max_json_id = UINT64_C(9007199254740991);

/* The UI owns the queue. The worker owns active_save until joined. */
static struct
{
    SDL_Thread *thread;
    SDL_atomic_t done;
    GameState active_save;
    GameState pending_save;
    bool pending_end, active_end;
} score_storage;

static ScoreStorageResult advance_score_storage(bool wait);

const char *score_service_connection_help(ScoreLoadError error)
{
    return "Something went wrong!\nPlease try again.";
}

static bool parse_player_id(const cJSON *item, size_t *result)
{
    if (!cJSON_IsNumber(item))
    {
        return false;
    }

    double id = item->valuedouble;
    /* cJSON stores numbers as doubles. Keep IDs in the exact integer range. */
    if (!(id >= 0 && id <= (double)max_json_id && id <= (double)SIZE_MAX) ||
        id != (double)(size_t)id)
    {
        return false;
    }

    *result = (size_t)id;
    return true;
}

static bool parse_hand_entry(const cJSON *item, size_t field_count, HandEntry *entry)
{
    const cJSON *player_id = cJSON_GetObjectItemCaseSensitive(item, "player_id");
    const cJSON *values = cJSON_GetObjectItemCaseSensitive(item, "values");
    const cJSON *points = cJSON_GetObjectItemCaseSensitive(item, "points_earned");

    if (!parse_player_id(player_id, &entry->player_id) || !cJSON_IsArray(values) ||
        (size_t)cJSON_GetArraySize(values) != field_count ||
        !cJSON_IsNumber(points) || points->valuedouble != points->valueint)
    {
        return false;
    }

    entry->points_earned = points->valueint;

    size_t field = 0;
    const cJSON *value = NULL;
    cJSON_ArrayForEach(value, values)
    {
        if (!cJSON_IsNumber(value) || value->valuedouble != value->valueint)
        {
            return false;
        }
        entry->values[field++] = value->valueint;
    }

    return true;
}

bool score_service_parse_hands(const cJSON *hands, size_t field_count, GameState *state)
{
    if (!cJSON_IsArray(hands) || field_count == 0 || field_count > MAX_SCORE_FIELDS)
    {
        return false;
    }

    GameState history = {0};
    const cJSON *item = NULL;
    cJSON_ArrayForEach(item, hands)
    {
        const cJSON *entries = cJSON_GetObjectItemCaseSensitive(item, "entries");
        int entry_count = cJSON_GetArraySize(entries);
        if (!cJSON_IsArray(entries) || entry_count < 1 || entry_count > MAX_PLAYERS)
        {
            game_destroy(&history);
            return false;
        }

        GameHand *hand = calloc(1, sizeof *hand + (size_t)entry_count * sizeof hand->entries[0]);
        if (hand == NULL)
        {
            game_destroy(&history);
            return false;
        }

        hand->entry_count = (size_t)entry_count;
        hand->previous = history.last_hand;
        history.last_hand = hand;

        size_t index = 0;
        const cJSON *entry = NULL;
        cJSON_ArrayForEach(entry, entries)
        {
            if (!parse_hand_entry(entry, field_count, &hand->entries[index]))
            {
                game_destroy(&history);
                return false;
            }
            index++;
        }
    }

    GameHand *previous_history = state->last_hand;
    state->last_hand = history.last_hand;
    history.last_hand = previous_history;
    game_destroy(&history);
    return true;
}

static bool parse_player(const cJSON *item, size_t next_id, GameState *game)
{
    const cJSON *name = cJSON_GetObjectItemCaseSensitive(item, "name");
    const cJSON *score = cJSON_GetObjectItemCaseSensitive(item, "score");
    const cJSON *id = cJSON_GetObjectItemCaseSensitive(item, "id");
    const cJSON *fields = cJSON_GetObjectItemCaseSensitive(item, "hand_values");
    size_t player_id;
    if (!cJSON_IsString(name) || !parse_player_id(id, &player_id) || player_id >= next_id ||
        !cJSON_IsNumber(score) || score->valuedouble != score->valueint ||
        score->valueint < game_min_score(game) || !cJSON_IsArray(fields) ||
        (size_t)cJSON_GetArraySize(fields) != game->settings->score_field_count)
    {
        return false;
    }

    for (size_t index = 0; index < game->player_count; index++)
    {
        if (game->players[index].id == player_id)
        {
            return false;
        }
    }

    size_t player_index = game->player_count;
    if (!game_add_player(game, name->valuestring, 0))
    {
        return false;
    }
    Player *player = &game->players[player_index];
    player->id = player_id;
    player->score = score->valueint;

    size_t field = 0;
    const cJSON *entry = NULL;
    cJSON_ArrayForEach(entry, fields)
    {
        const cJSON *value = cJSON_GetObjectItemCaseSensitive(entry, "value");
        const cJSON *entered = cJSON_GetObjectItemCaseSensitive(entry, "entered");
        if (!cJSON_IsNumber(value) || value->valuedouble != value->valueint ||
            !cJSON_IsBool(entered))
        {
            return false;
        }
        player->hand_values[field++] = (HandValue){
            .value = value->valueint,
            .entered = cJSON_IsTrue(entered),
        };
    }

    return true;
}

static bool parse_game_snapshot(const cJSON *snapshot, GameState *game)
{
    const cJSON *kind = cJSON_GetObjectItemCaseSensitive(snapshot, "kind");
    const GameSettings *settings = game_settings_for_key(cJSON_GetStringValue(kind));
    const cJSON *players = cJSON_GetObjectItemCaseSensitive(snapshot, "players");
    size_t next_id, active_id;
    if (settings == NULL || !cJSON_IsArray(players) ||
        cJSON_GetArraySize(players) > settings->max_players ||
        !parse_player_id(cJSON_GetObjectItemCaseSensitive(snapshot, "next_player_id"), &next_id) ||
        !parse_player_id(cJSON_GetObjectItemCaseSensitive(snapshot, "active_player_id"), &active_id) ||
        !game_start(game, settings))
    {
        return false;
    }

    bool found_active = cJSON_GetArraySize(players) == 0 && active_id == 0;
    const cJSON *item = NULL;
    cJSON_ArrayForEach(item, players)
    {
        if (!parse_player(item, next_id, game))
        {
            return false;
        }

        size_t index = game->player_count - 1;
        if (game->players[index].id == active_id)
        {
            game->active_player = index;
            found_active = true;
        }
    }

    game->total_player_count = next_id;
    const cJSON *hands = cJSON_GetObjectItemCaseSensitive(snapshot, "hands");
    return found_active && score_service_parse_hands(hands, settings->score_field_count, game);
}

static bool parse_game_state(const char *body, GameState *game_state)
{
    cJSON *root = cJSON_ParseWithOpts(body, NULL, true);
    const cJSON *version = cJSON_GetObjectItemCaseSensitive(root, "schemaVersion");
    const cJSON *snapshot = cJSON_GetObjectItemCaseSensitive(root, "game");
    GameState restored = {0};
    bool parsed = cJSON_IsNumber(version) && version->valuedouble == 1 &&
                  cJSON_IsObject(snapshot) && parse_game_snapshot(snapshot, &restored);
    cJSON_Delete(root);

    if (!parsed)
    {
        game_destroy(&restored);
        return false;
    }

    game_destroy(game_state);
    *game_state = restored;
    return true;
}

static int fetch_game_state(void *data)
{
    ScoresFetch *fetch = data;

    ScoreFileResult result = SCORE_FILE_ERROR;
    FILE *file = fopen(game_state_path, "rb");

    if (file == NULL)
    {
        result = errno == ENOENT ? SCORE_FILE_MISSING : SCORE_FILE_ERROR;
    }
    else
    {
        size_t length = fread(fetch->body, 1, sizeof fetch->body - 1, file);
        int next = fgetc(file);

        if (next == EOF && !ferror(file))
        {
            fetch->body[length] = '\0';
            result = SCORE_FILE_OK;
        }

        fclose(file);
    }

    SDL_AtomicSet(&fetch->done, 1);
    return result;
}

void score_service_fetch_game(GameState *game)
{
    ScoresFetch *fetch = &score_fetch;

    if (game->load_state == SCORES_LOADING ||
        game->load_state == SCORES_READY ||
        fetch->thread != NULL)
    {
        return;
    }

    game->load_error = SCORE_ERROR_NONE;
    game->load_state = SCORES_LOADING;

    SDL_AtomicSet(&fetch->done, 0);

    fetch->thread = SDL_CreateThread(
        fetch_game_state,
        "game_state",
        fetch);

    if (fetch->thread == NULL)
    {
        game->load_error = SCORE_ERROR_LOAD;
        game->load_state = SCORES_ERROR;
    }
}

bool score_service_check_game(GameState *game)
{
    ScoresFetch *fetch = &score_fetch;

    if (fetch->thread == NULL ||
        !SDL_AtomicGet(&fetch->done))
    {
        return false;
    }

    int result;
    SDL_WaitThread(fetch->thread, &result);
    fetch->thread = NULL;

    if (result != SCORE_FILE_MISSING && (result != SCORE_FILE_OK || !parse_game_state(fetch->body, game)))
    {
        game->load_error = SCORE_ERROR_LOAD;
        game->load_state = SCORES_ERROR;
        return true;
    }

    game->load_error = SCORE_ERROR_NONE;
    game->load_state = SCORES_READY;
    return true;
}

void score_service_shutdown(void)
{
    if (score_fetch.thread != NULL)
    {
        SDL_WaitThread(score_fetch.thread, NULL);
        score_fetch.thread = NULL;
    }

    while (score_storage.thread != NULL || score_storage.pending_end ||
           score_storage.pending_save.settings != NULL)
    {
        ScoreStorageResult result = advance_score_storage(true);
        if (result == SCORE_STORAGE_SAVE_FAILED || result == SCORE_STORAGE_END_FAILED)
        {
            fprintf(stderr, "Could not finish %s game state during shutdown.\n",
                    result == SCORE_STORAGE_SAVE_FAILED ? "saving" : "deleting");
        }
    }
}

static bool add_player_json(cJSON *players, const Player *player, size_t field_count)
{
    cJSON *item = cJSON_CreateObject();
    if (!cJSON_AddItemToArray(players, item))
    {
        cJSON_Delete(item);
        return false;
    }

    if (player->id > max_json_id ||
        !cJSON_AddNumberToObject(item, "id", (double)player->id) ||
        !cJSON_AddNumberToObject(item, "score", player->score) ||
        !cJSON_AddStringToObject(item, "name", player->name))
    {
        return false;
    }

    cJSON *fields = cJSON_AddArrayToObject(item, "hand_values");
    if (fields == NULL)
    {
        return false;
    }

    for (size_t field = 0; field < field_count; field++)
    {
        cJSON *value = cJSON_CreateObject();
        if (!cJSON_AddItemToArray(fields, value))
        {
            cJSON_Delete(value);
            return false;
        }

        const HandValue *hand_value = &player->hand_values[field];
        if (!cJSON_AddNumberToObject(value, "value", hand_value->value) ||
            !cJSON_AddBoolToObject(value, "entered", hand_value->entered))
        {
            return false;
        }
    }

    return true;
}

static bool add_hand_json(cJSON *hands, const GameHand *hand, size_t field_count)
{
    cJSON *item = cJSON_CreateObject();
    /* The list starts with the newest hand. Prepend to save oldest first. */
    if (!cJSON_InsertItemInArray(hands, 0, item))
    {
        cJSON_Delete(item);
        return false;
    }

    cJSON *entries = cJSON_AddArrayToObject(item, "entries");
    if (entries == NULL || hand->entry_count == 0 || hand->entry_count > MAX_PLAYERS)
    {
        return false;
    }

    for (size_t index = 0; index < hand->entry_count; index++)
    {
        const HandEntry *entry = &hand->entries[index];
        cJSON *entry_json = cJSON_CreateObject();
        if (!cJSON_AddItemToArray(entries, entry_json))
        {
            cJSON_Delete(entry_json);
            return false;
        }

        if (entry->player_id > max_json_id ||
            !cJSON_AddNumberToObject(entry_json, "player_id", (double)entry->player_id) ||
            !cJSON_AddNumberToObject(entry_json, "points_earned", entry->points_earned))
        {
            return false;
        }

        cJSON *values = cJSON_CreateIntArray(entry->values, (int)field_count);
        if (!cJSON_AddItemToObject(entry_json, "values", values))
        {
            cJSON_Delete(values);
            return false;
        }
    }

    return true;
}

static bool populate_game_json(cJSON *root, const GameState *game)
{
    const char *kind = game_settings_key_for_kind(game->settings->kind);
    size_t field_count = game->settings->score_field_count;
    if (kind == NULL || field_count == 0 || field_count > MAX_SCORE_FIELDS ||
        game->total_player_count > max_json_id || game->player_count > MAX_PLAYERS ||
        (game->player_count > 0 &&
         (game->players == NULL || game->active_player >= game->player_count)))
    {
        return false;
    }

    cJSON *snapshot = cJSON_AddObjectToObject(root, "game");
    if (snapshot == NULL || !cJSON_AddNumberToObject(root, "schemaVersion", 1) ||
        !cJSON_AddStringToObject(snapshot, "kind", kind) ||
        !cJSON_AddNumberToObject(snapshot, "next_player_id", (double)game->total_player_count))
    {
        return false;
    }

    // An empty roster uses 0 as its active-player placeholder.
    size_t active_id = game->player_count ? game->players[game->active_player].id : 0;
    if (active_id > max_json_id ||
        !cJSON_AddNumberToObject(snapshot, "active_player_id", (double)active_id))
    {
        return false;
    }

    cJSON *players = cJSON_AddArrayToObject(snapshot, "players");
    cJSON *hands = cJSON_AddArrayToObject(snapshot, "hands");
    if (players == NULL || hands == NULL)
    {
        return false;
    }

    for (size_t index = 0; index < game->player_count; index++)
    {
        if (!add_player_json(players, &game->players[index], field_count))
        {
            return false;
        }
    }

    for (const GameHand *hand = game->last_hand; hand != NULL; hand = hand->previous)
    {
        if (!add_hand_json(hands, hand, field_count))
        {
            return false;
        }
    }

    return true;
}

static bool write_game_json(const char *json)
{
    char temporary_path[] = "game-state.json.XXXXXX";
    int descriptor = mkstemp(temporary_path);
    if (descriptor == -1)
    {
        return false;
    }

    FILE *file = fdopen(descriptor, "wb");
    if (file == NULL)
    {
        close(descriptor);
        remove(temporary_path);
        return false;
    }

    bool written = fputs(json, file) != EOF && fflush(file) == 0 && fsync(descriptor) == 0;
    if (fclose(file) != 0)
    {
        written = false;
    }

    if (written && rename(temporary_path, game_state_path) == 0)
    {
        return true;
    }

    remove(temporary_path);
    return false;
}

static bool save_game_to_disk(const GameState *game, bool ending)
{
    cJSON *root = cJSON_CreateObject();
    if (root == NULL || !populate_game_json(root, game))
    {
        cJSON_Delete(root);
        return false;
    }

    if (ending && !cJSON_AddNumberToObject(cJSON_GetObjectItem(root, "game"),
                                            "completed", (double)time(NULL) * 1000))
    {
        cJSON_Delete(root);
        return false;
    }
    char *json = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    if (json == NULL)
    {
        return false;
    }

    bool saved = strlen(json) < sizeof score_fetch.body && write_game_json(json);
    cJSON_free(json);
    if (!saved || !ending) return saved;

    // One atomic rename publishes the archive and retires the active snapshot.
    // On failure game-state.json remains resumable, even after process death.
    if (mkdir("finished-games", 0700) && errno != EEXIST) return false;
    struct timespec ts;
    if (clock_gettime(CLOCK_REALTIME, &ts)) return false;
    char path[128];
    snprintf(path, sizeof path, "finished-games/game-%lld-%09ld-%d.json",
             (long long)ts.tv_sec, ts.tv_nsec, (int)getpid());
    return rename(game_state_path, path) == 0;
}

static bool copy_game_for_save(const GameState *game, GameState *copy)
{
    if (game == NULL || game->settings == NULL || game->player_count > MAX_PLAYERS ||
        (game->player_count != 0 && game->players == NULL))
    {
        return false;
    }

    *copy = *game;
    /* The built-in settings are immutable and live for the whole process. */
    copy->players = NULL;
    copy->last_hand = NULL;
    if (game->player_count != 0)
    {
        size_t bytes = game->player_count * sizeof *game->players;
        copy->players = malloc(bytes);
        if (copy->players == NULL)
        {
            return false;
        }
        memcpy(copy->players, game->players, bytes);
    }

    GameHand **next = &copy->last_hand;
    for (const GameHand *hand = game->last_hand; hand != NULL; hand = hand->previous)
    {
        if (hand->entry_count == 0 || hand->entry_count > MAX_PLAYERS)
        {
            return false;
        }

        size_t entry_bytes = hand->entry_count * sizeof hand->entries[0];
        GameHand *saved_hand = malloc(sizeof *saved_hand + entry_bytes);
        if (saved_hand == NULL)
        {
            return false;
        }
        saved_hand->entry_count = hand->entry_count;
        saved_hand->previous = NULL;
        memcpy(saved_hand->entries, hand->entries, entry_bytes);
        *next = saved_hand;
        next = &saved_hand->previous;
    }

    return true;
}

bool score_service_save_game(const GameState *game)
{
    if (score_storage.pending_end || score_storage.active_end) return false;
    GameState snapshot = {0};
    if (!copy_game_for_save(game, &snapshot))
    {
        game_destroy(&snapshot);
        return false;
    }

    game_destroy(&score_storage.pending_save);
    score_storage.pending_save = snapshot;
    return true;
}

bool score_service_end_game(const GameState *state)
{
    if (!state || !state->player_count || !score_service_save_game(state)) return false;
    score_storage.pending_end = true;
    return true;
}

static int run_score_storage(void *data)
{
    GameState *snapshot = data;
    bool ending = score_storage.active_end;
    bool saved = save_game_to_disk(snapshot, ending);
    game_destroy(snapshot);
    ScoreStorageResult result = ending
        ? (saved ? SCORE_STORAGE_ENDED : SCORE_STORAGE_END_FAILED)
        : (saved ? SCORE_STORAGE_SAVED : SCORE_STORAGE_SAVE_FAILED);

    SDL_AtomicSet(&score_storage.done, 1);
    return result;
}

static ScoreStorageResult advance_score_storage(bool wait)
{
    if (score_storage.thread != NULL)
    {
        if (!wait && !SDL_AtomicGet(&score_storage.done))
        {
            return SCORE_STORAGE_NO_RESULT;
        }

        int result;
        SDL_WaitThread(score_storage.thread, &result);
        score_storage.thread = NULL;
        score_storage.active_end = false;
        return result;
    }

    bool ending = score_storage.pending_end;
    score_storage.active_end = ending;
    score_storage.pending_end = false;
    if (score_storage.pending_save.settings != NULL)
    {
        score_storage.active_save = score_storage.pending_save;
        score_storage.pending_save = (GameState){0};
    }
    else
    {
        return SCORE_STORAGE_NO_RESULT;
    }

    SDL_AtomicSet(&score_storage.done, 0);
    score_storage.thread = SDL_CreateThread(run_score_storage, "score_storage",
                                           &score_storage.active_save);
    if (score_storage.thread == NULL)
    {
        score_storage.active_end = false;
        game_destroy(&score_storage.active_save);
        return ending ? SCORE_STORAGE_END_FAILED : SCORE_STORAGE_SAVE_FAILED;
    }

    return SCORE_STORAGE_NO_RESULT;
}

ScoreStorageResult score_service_check_storage(void)
{
    return advance_score_storage(false);
}
