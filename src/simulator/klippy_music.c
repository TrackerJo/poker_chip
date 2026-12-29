#include "music_service.h"
#include <SDL.h>
#include <cjson/cJSON.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

bool klippy_enabled(void) { return getenv("KLIPPY_PUCK") != NULL; }

static cJSON *read_document(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    char body[16385];
    size_t size = fread(body, 1, sizeof body - 1, f);
    fclose(f);
    body[size] = 0;
    return cJSON_Parse(body);
}

// Worker threads exchange command files with the simulator's BLE adapter.
// A retry reuses the same ID until a terminal result arrives.
long klippy_request(const char *json, char *body, size_t size)
{
    cJSON *cmd = cJSON_Parse(json);
    if (!cmd) return 0;
    mkdir(".klippy-puck", 0700);
    char id[80], path[160], reply[160], temp[160];
    snprintf(id, sizeof id, "%lld-%d-%llu", (long long)time(NULL), getpid(),
             (unsigned long long)SDL_GetPerformanceCounter());
    snprintf(path, sizeof path, ".klippy-puck/cmd-%s.json", id);
    snprintf(temp, sizeof temp, ".klippy-puck/tmp-%s", id);
    snprintf(reply, sizeof reply, ".klippy-puck/result-%s", id);
    cJSON_AddStringToObject(cmd, "id", id);
    cJSON_AddNumberToObject(cmd, "created", (double)time(NULL));
    char *data = cJSON_PrintUnformatted(cmd);
    cJSON_Delete(cmd);
    if (!data) return 0;
    FILE *out = fopen(temp, "wb");
    bool ok = out && fputs(data, out) >= 0;
    if (out && fclose(out)) ok = false;
    cJSON_free(data);
    if (!ok || rename(temp, path)) { remove(temp); return 0; }

    cJSON *result = NULL;
    for (int i = 0; i < 400 && !result; i++) {
        SDL_Delay(50);
        result = read_document(reply);
    }
    remove(path);
    remove(reply);
    if (!result) return 0;
    long code = cJSON_IsString(cJSON_GetObjectItem(result, "error")) ? 403 : 200;
    if (body && code == 200) {
        cJSON *items = cJSON_GetObjectItem(result, "items");
        cJSON *next = cJSON_GetObjectItem(result, "next");
        if (cJSON_IsNumber(next)) cJSON_AddNumberToObject(result, "nextOffset", next->valueint);
        for (int i = cJSON_GetArraySize(items) - 1; i >= 0; i--) {
            cJSON *item = cJSON_GetArrayItem(items, i);
            const char *name = cJSON_GetStringValue(cJSON_GetObjectItem(item, "name"));
            if (name && cJSON_IsTrue(cJSON_GetObjectItem(item, "available")))
                cJSON_AddStringToObject(item, "title", name);
            else cJSON_DeleteItemFromArray(items, i);
        }
        if (!cJSON_PrintPreallocated(result, body, (int)size, false)) code = 500;
    }
    cJSON_Delete(result);
    return code;
}

static const char *text_or(cJSON *doc, const char *key, const char *fallback)
{
    const char *text = cJSON_GetStringValue(cJSON_GetObjectItem(doc, key));
    return text ? text : fallback;
}

bool klippy_player(MusicState *state)
{
    static Uint32 last;
    static char title[256], artist[256], album[256];
    if (!klippy_enabled() || (last && SDL_GetTicks() - last < 500)) return false;
    last = SDL_GetTicks();
    cJSON *message = read_document(".klippy-puck/player");
    cJSON *player = cJSON_GetObjectItem(message, "player");
    const char *error = text_or(message, "error", NULL);
    struct stat stamp;
    cJSON *result = NULL;
    if (stat(".klippy-puck/heartbeat", &stamp) || time(NULL) - stamp.st_mtime > 20) {
        error = "Open Klippy to reconnect";
        player = NULL;
    } else if (!stat(".klippy-puck/command-state", &stamp)) {
        result = read_document(".klippy-puck/command-state");
        double age = difftime(time(NULL), stamp.st_mtime);
        if (age <= 20 && !strcmp(text_or(result, "status", ""), "pending"))
            error = "Waiting for Spotify";
        else if (age <= 8)
            error = text_or(result, "error", error);
    }
    snprintf(title, sizeof title, "%s", error ? "Spotify" : text_or(player, "name", "Spotify"));
    snprintf(artist, sizeof artist, "%s", error ? error : text_or(player, "artist", "Start playing on phone"));
    snprintf(album, sizeof album, "%s", error ? "Klippy" : text_or(player, "album", "Klippy"));
    double duration = cJSON_GetNumberValue(cJSON_GetObjectItem(player, "duration"));
    double elapsed = cJSON_GetNumberValue(cJSON_GetObjectItem(player, "elapsed"));
    double volume = cJSON_GetNumberValue(cJSON_GetObjectItem(player, "volume"));
    state->track = (Track){title, artist, album, duration > 0 ? duration : 1};
    state->player.elapsedSeconds = elapsed > 0 ? elapsed : 0;
    state->player.volume = volume > 0 ? volume : 0;
    state->player.state = cJSON_IsTrue(cJSON_GetObjectItem(player, "playing")) ? PLAYING : PAUSED;
    state->queue.shuffleMode = cJSON_IsTrue(cJSON_GetObjectItem(player, "shuffle")) ? ALL : OFF;
    const char *repeat = text_or(player, "repeat", "off");
    state->queue.repeatMode = !strcmp(repeat, "track") ? ONE : !strcmp(repeat, "context") ? ALL : OFF;
    for (int i = 0; i < 14; i++) state->supportedCommands[i] = BOOKMARK_TRACK;
    size_t n = 0;
    cJSON *value;
    cJSON_ArrayForEach(value, cJSON_GetObjectItem(player, "controls")) {
        const char *v = cJSON_GetStringValue(value);
        if (!v || n > 12 || error) break;
        if (!strcmp(v, "play")) state->supportedCommands[n++] = PLAY;
        if (!strcmp(v, "pause")) state->supportedCommands[n++] = PAUSE;
        if (!strcmp(v, "next")) state->supportedCommands[n++] = NEXT_TRACK;
        if (!strcmp(v, "previous")) state->supportedCommands[n++] = PREVIOUS_TRACK;
        if (!strcmp(v, "shuffle")) state->supportedCommands[n++] = ADVANCE_SHUFFLE_MODE;
        if (!strcmp(v, "repeat")) state->supportedCommands[n++] = ADVANCE_REPEAT_MODE;
        if (!strcmp(v, "volume")) {
            state->supportedCommands[n++] = VOLUME_UP;
            state->supportedCommands[n++] = VOLUME_DOWN;
        }
    }
    cJSON_Delete(result);
    cJSON_Delete(message);
    return true;
}
