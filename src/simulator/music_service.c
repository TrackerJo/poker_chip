#include "music_service.h"
#include "api.h"

#include <SDL_thread.h>
#include <SDL_timer.h>
#include <SDL_atomic.h>

#include <cjson/cJSON.h>
#include <string.h>
#include <stdio.h>

typedef struct
{
    SDL_Thread *thread;
    SDL_atomic_t done;
    long http_status;
    char body[32768];
    char query[256];
} PlaylistFetch;

typedef struct
{
    SDL_Thread *thread;
    SDL_atomic_t done;
    char body[256];
    SDL_SpinLock guard;
    char queued[4][256];
    Uint32 queued_at[4];
    unsigned head, count;
} CommandRequest;

static CommandRequest command_request = {0};

static PlaylistFetch playlist_fetch = {0};

typedef struct
{
    SDL_Thread *thread;
    SDL_atomic_t done;
    long http_status;
    char url[256];
    char body[32768];
    char query[256];
} TrackFetch;

static TrackFetch track_fetch = {0};

// Keep transport-specific status codes out of the shared LVGL views.
static MusicLoadError load_error(long status)
{
    switch (status)
    {
    case 0:   return MUSIC_ERROR_CONNECTION;
    case 401: return MUSIC_ERROR_SIGN_IN;
    case 403: return MUSIC_ERROR_ACCESS;
    case 404: return MUSIC_ERROR_UNAVAILABLE;
    case 429: return MUSIC_ERROR_RATE_LIMIT;
    default:  return status >= 500 ? MUSIC_ERROR_SPOTIFY : MUSIC_ERROR_LOAD;
    }
}

const char *music_service_connection_help(MusicLoadError error)
{
    if (klippy_enabled()) return "Check Spotify in Klippy,\nthen tap Retry.";
    if (error == MUSIC_ERROR_SIGN_IN)
        return "On your Mac, open\n127.0.0.1:8765/login\nthen tap Retry.";
    return "Check that the Spotify\nbridge is running\non your Mac.";
}

static bool parse_playlists(
    const char *body,
    PlaylistCollection *playlists)
{
    playlists->count = 0;

    cJSON *root = cJSON_Parse(body);

    if (root == NULL)
    {
        return false;
    }

    cJSON *items = cJSON_GetObjectItemCaseSensitive(root, "items");

    if (!cJSON_IsArray(items))
    {
        cJSON_Delete(root);
        return false;
    }

    cJSON *next = cJSON_GetObjectItem(root, "nextOffset");
    playlists->next_offset = cJSON_IsNumber(next) ? next->valueint : -1;
    cJSON *item = NULL;

    cJSON_ArrayForEach(item, items)
    {
        if (playlists->count >= MAX_PLAYLISTS)
        {
            break;
        }

        cJSON *name = cJSON_GetObjectItemCaseSensitive(item, "name");
        cJSON *uri = cJSON_GetObjectItemCaseSensitive(item, "uri");

        if (!cJSON_IsString(name) || !cJSON_IsString(uri))
        {
            continue;
        }

        Playlist *playlist = &playlists->items[playlists->count];
        if (strlen(name->valuestring) >= sizeof playlist->name ||
            strlen(uri->valuestring) >= sizeof playlist->uri)
        {
            continue;
        }

        strcpy(playlist->name, name->valuestring);
        strcpy(playlist->uri, uri->valuestring);

        playlists->count++;
    }
    bool success = playlists->count > 0 ||
                   cJSON_GetArraySize(items) == 0;

    cJSON_Delete(root);

    return success;
}

static int fetch_playlists(void *data)
{
    PlaylistFetch *fetch = data;

    fetch->http_status = klippy_enabled()
        ? klippy_request(fetch->query, fetch->body, sizeof fetch->body)
        : bridge_get(
        "http://127.0.0.1:8765/playlists?limit=10",
        fetch->body, sizeof fetch->body);

    SDL_AtomicSet(&fetch->done, 1);
    return 0;
}

static int fetch_tracks(void *data)
{
    TrackFetch *fetch = data;

    fetch->http_status = klippy_enabled()
        ? klippy_request(fetch->query, fetch->body, sizeof fetch->body)
        : bridge_get(
        fetch->url,
        fetch->body,
        sizeof fetch->body);

    SDL_AtomicSet(&fetch->done, 1);

    return 0;
}

static int send_command(void *data)
{
    CommandRequest *request = data;

    if (!klippy_enabled()) {
        bridge_request("http://127.0.0.1:8765/commands", request->body);
        SDL_AtomicSet(&request->done, 1);
        return 0;
    }

    // The player update can arrive just before the command worker reads its
    // result. Keep quick follow-up taps in order without blocking the UI.
    for (;;) {
        long result = klippy_request(request->body, NULL, 0);
        Uint32 now = SDL_GetTicks();
        SDL_AtomicLock(&request->guard);
        if (!result) request->count = 0;
        while (request->count && now - request->queued_at[request->head] > 10000) {
            request->head = (request->head + 1) % SDL_arraysize(request->queued);
            --request->count;
        }
        if (!request->count) {
            SDL_AtomicSet(&request->done, 1);
            SDL_AtomicUnlock(&request->guard);
            break;
        }
        strcpy(request->body, request->queued[request->head]);
        request->head = (request->head + 1) % SDL_arraysize(request->queued);
        --request->count;
        SDL_AtomicUnlock(&request->guard);
    }

    return 0;
}

static bool start_command(const char *json)
{
    CommandRequest *request = &command_request;
    if (strlen(json) >= sizeof request->body) return false;

    if (request->thread != NULL)
    {
        SDL_AtomicLock(&request->guard);
        if (!SDL_AtomicGet(&request->done))
        {
            bool room = klippy_enabled() && request->count < SDL_arraysize(request->queued);
            if (room) {
                unsigned slot = (request->head + request->count) % SDL_arraysize(request->queued);
                strcpy(request->queued[slot], json);
                request->queued_at[slot] = SDL_GetTicks();
                ++request->count;
            }
            SDL_AtomicUnlock(&request->guard);
            return room;
        }
        SDL_AtomicUnlock(&request->guard);
        SDL_WaitThread(request->thread, NULL);
        request->thread = NULL;
    }

    strcpy(request->body, json);

    SDL_AtomicSet(&request->done, 0);

    request->thread = SDL_CreateThread(
        send_command,
        "music_command",
        request);

    return request->thread != NULL;
}

bool music_service_control(const char *command, const char *value)
{
    char json[128];
    snprintf(json, sizeof json, "{\"command\":\"%s\",\"value\":%s}", command, value ? value : "null");
    return start_command(json);
}

static bool parse_tracks(
    const char *body,
    TrackCollection *tracks)
{
    tracks->count = 0;
    tracks->next_offset = -1;

    cJSON *root = cJSON_Parse(body);

    if (root == NULL)
    {
        return false;
    }

    cJSON *items = cJSON_GetObjectItemCaseSensitive(
        root, "items");

    if (!cJSON_IsArray(items))
    {
        cJSON_Delete(root);
        return false;
    }

    cJSON *next = cJSON_GetObjectItemCaseSensitive(
        root, "nextOffset");

    if (cJSON_IsNumber(next))
    {
        tracks->next_offset = next->valueint;
    }

    cJSON *item = NULL;

    cJSON_ArrayForEach(item, items)
    {
        if (tracks->count >= MAX_PLAYLIST_TRACKS)
        {
            break;
        }

        cJSON *title = cJSON_GetObjectItemCaseSensitive(
            item, "title");

        cJSON *artist = cJSON_GetObjectItemCaseSensitive(
            item, "artist");

        cJSON *position = cJSON_GetObjectItemCaseSensitive(
            item, "position");

        if (!cJSON_IsString(title) ||
            !cJSON_IsString(artist) ||
            !cJSON_IsNumber(position) ||
            position->valueint < 0)
        {
            continue;
        }

        PlaylistTrack *track = &tracks->items[tracks->count];

        if (strlen(title->valuestring) >= sizeof track->title ||
            strlen(artist->valuestring) >= sizeof track->artist)
        {
            continue;
        }

        strcpy(track->title, title->valuestring);
        strcpy(track->artist, artist->valuestring);

        track->position = position->valueint;

        tracks->count++;
    }

    bool success = tracks->count > 0 ||
                   cJSON_GetArraySize(items) == 0;

    cJSON_Delete(root);

    return success;
}

bool music_service_play_playlist(const char *uri, int position)
{
    if (uri == NULL || position < 0)
    {
        return false;
    }

    char json[256];

    int length = snprintf(
        json,
        sizeof json,
        klippy_enabled() ? "{\"command\":\"track\",\"playlist\":\"%s\",\"position\":%d}" :
        "{\"command\":\"play_playlist_track\","
        "\"playlistUri\":\"%s\","
        "\"position\":%d}",
        uri,
        position);

    if (length < 0 || (size_t)length >= sizeof json)
    {
        return false;
    }

    return start_command(json);
}

void music_service_fetch_playlists(PlaylistCollection *playlists)
{
    PlaylistFetch *fetch = &playlist_fetch;

    if (playlists->state == PLAYLISTS_LOADING ||
        playlists->state == PLAYLISTS_READY ||
        fetch->thread != NULL)
    {
        return;
    }

    snprintf(fetch->query, sizeof fetch->query, "{\"command\":\"browse\",\"offset\":%d}", playlists->offset);
    playlists->error = MUSIC_ERROR_NONE;
    playlists->state = PLAYLISTS_LOADING;

    SDL_AtomicSet(&fetch->done, 0);

    fetch->thread = SDL_CreateThread(
        fetch_playlists,
        "playlists",
        fetch);

    if (fetch->thread == NULL)
    {
        playlists->error = MUSIC_ERROR_LOAD;
        playlists->state = PLAYLISTS_ERROR;
    }
}

bool music_service_check_playlists(PlaylistCollection *playlists)
{
    PlaylistFetch *fetch = &playlist_fetch;

    if (fetch->thread == NULL ||
        !SDL_AtomicGet(&fetch->done))
    {
        return false;
    }

    SDL_WaitThread(fetch->thread, NULL);
    fetch->thread = NULL;

    if (fetch->http_status == 200 &&
        parse_playlists(fetch->body, playlists))
    {
        playlists->state = PLAYLISTS_READY;
    }
    else
    {
        playlists->error = load_error(fetch->http_status);
        playlists->state = PLAYLISTS_ERROR;
    }

    return true;
}

bool music_service_fetch_tracks(
    TrackCollection *tracks,
    const char *playlist_uri,
    int offset)
{
    TrackFetch *fetch = &track_fetch;

    if (fetch->thread != NULL ||
        playlist_uri == NULL ||
        offset < 0)
    {
        return false;
    }

    const char *id = strrchr(playlist_uri, ':');

    if (id == NULL || id[1] == '\0')
    {
        return false;
    }

    id++;

    int length = snprintf(
        fetch->url,
        sizeof fetch->url,
        "http://127.0.0.1:8765/playlists/%s/items?limit=%d&offset=%d",
        id,
        MAX_PLAYLIST_TRACKS,
        offset);

    if (length < 0 || (size_t)length >= sizeof fetch->url)
    {
        return false;
    }

    snprintf(fetch->query, sizeof fetch->query,
             "{\"command\":\"browse\",\"playlist\":\"%s\",\"offset\":%d}", playlist_uri, offset);
    tracks->count = 0;
    tracks->next_offset = -1;
    tracks->error = MUSIC_ERROR_NONE;
    tracks->state = PLAYLISTS_LOADING;

    SDL_AtomicSet(&fetch->done, 0);

    fetch->thread = SDL_CreateThread(
        fetch_tracks,
        "playlist_tracks",
        fetch);

    if (fetch->thread == NULL)
    {
        tracks->error = MUSIC_ERROR_LOAD;
        tracks->state = PLAYLISTS_ERROR;
        return false;
    }

    return true;
}

bool music_service_check_tracks(TrackCollection *tracks)
{
    TrackFetch *fetch = &track_fetch;

    if (fetch->thread == NULL ||
        !SDL_AtomicGet(&fetch->done))
    {
        return false;
    }

    SDL_WaitThread(fetch->thread, NULL);
    fetch->thread = NULL;

    if (fetch->http_status == 200 &&
        parse_tracks(fetch->body, tracks))
    {
        tracks->state = PLAYLISTS_READY;
    }
    else
    {
        tracks->error = load_error(fetch->http_status);
        tracks->state = PLAYLISTS_ERROR;

        fprintf(stderr, "Failed to load tracks: HTTP %ld\n",
                fetch->http_status);
    }

    return true;
}

void music_service_shutdown(void)
{
    if (playlist_fetch.thread != NULL)
    {
        SDL_WaitThread(playlist_fetch.thread, NULL);
        playlist_fetch.thread = NULL;
    }

    if (command_request.thread != NULL)
    {
        SDL_WaitThread(command_request.thread, NULL);
        command_request.thread = NULL;
    }

    if (track_fetch.thread != NULL)
    {
        SDL_WaitThread(track_fetch.thread, NULL);
        track_fetch.thread = NULL;
    }
}
