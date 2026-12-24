#include "nfc_service.h"

#include <SDL_thread.h>
#include <SDL_atomic.h>

#include <cjson/cJSON.h>
#include <string.h>
#include <stdio.h>
#include <errno.h>

typedef struct
{
    SDL_Thread *thread;
    SDL_atomic_t done;
    char body[32768];
} PresetsFetch;

static PresetsFetch preset_fetch = {0};

const char *nfc_service_connection_help(PresetLoadError error)
{
    return "Something went wrong!\nPlease try again.";
}

static bool parse_presets(
    const char *body,
    PresetCollection *presets)
{
    presets->count = 0;

    cJSON *root = cJSON_Parse(body);

    if (root == NULL)
    {
        return false;
    }

    cJSON *items = cJSON_GetObjectItemCaseSensitive(root, "presets");

    if (!cJSON_IsArray(items))
    {
        cJSON_Delete(root);
        return false;
    }

    cJSON *item = NULL;

    cJSON_ArrayForEach(item, items)
    {
        if (presets->count >= MAX_PRESETS)
        {
            break;
        }

        cJSON *name = cJSON_GetObjectItemCaseSensitive(item, "name");
        cJSON *data = cJSON_GetObjectItemCaseSensitive(item, "data");
        cJSON *id = cJSON_GetObjectItemCaseSensitive(item, "id");

        if (!cJSON_IsString(name) || !cJSON_IsString(id))
        {
            continue;
        }

        Preset *preset = &presets->items[presets->count];
        if (strlen(name->valuestring) >= sizeof preset->name ||
            strlen(data->valuestring) >= sizeof preset->data ||
            strlen(id->valuestring) >= sizeof preset->id)
        {
            continue;
        }

        strcpy(preset->name, name->valuestring);
        strcpy(preset->data, data->valuestring);
        strcpy(preset->id, id->valuestring);

        presets->count++;
    }
    bool success = presets->count > 0 ||
                   cJSON_GetArraySize(items) == 0;

    cJSON_Delete(root);

    return success;
}

static int fetch_presets(void *data)
{
    PresetsFetch *fetch = data;

    PresetFileResult result = PRESET_FILE_ERROR;
    FILE *file = fopen("nfc-presets.json", "rb");

    if (file == NULL)
    {
        result = errno == ENOENT ? PRESET_FILE_MISSING : PRESET_FILE_ERROR;
    }
    else
    {
        size_t length = fread(fetch->body, 1, sizeof fetch->body - 1, file);
        int next = fgetc(file);

        if (next == EOF && !ferror(file))
        {
            fetch->body[length] = '\0';
            result = PRESET_FILE_OK;
        }

        fclose(file);
    }

    SDL_AtomicSet(&fetch->done, 1);
    return 0;
}

void nfc_service_fetch_presets(PresetCollection *presets)
{
    PresetsFetch *fetch = &preset_fetch;

    if (presets->state == PRESETS_LOADING ||
        presets->state == PRESETS_READY ||
        fetch->thread != NULL)
    {
        return;
    }

    presets->error = PRESET_ERROR_NONE;
    presets->state = PRESETS_LOADING;

    SDL_AtomicSet(&fetch->done, 0);

    fetch->thread = SDL_CreateThread(
        fetch_presets,
        "presets",
        fetch);

    if (fetch->thread == NULL)
    {
        presets->error = PRESET_ERROR_LOAD;
        presets->state = PRESETS_ERROR;
    }
}

bool nfc_service_check_presets(PresetCollection *presets)
{
    PresetsFetch *fetch = &preset_fetch;

    if (fetch->thread == NULL ||
        !SDL_AtomicGet(&fetch->done))
    {
        return false;
    }

    int result;
    SDL_WaitThread(fetch->thread, &result);
    fetch->thread = NULL;

    if (result == PRESET_FILE_MISSING)
    {
        presets->count = 0;
    }
    else if (result != PRESET_FILE_OK || !parse_presets(fetch->body, presets))
    {
        presets->error = PRESET_ERROR_LOAD;
        presets->state = PRESETS_ERROR;
        return true;
    }

    presets->error = PRESET_ERROR_NONE;
    presets->state = PRESETS_READY;
    return true;
}

void nfc_service_shutdown(void)
{
    if (preset_fetch.thread != NULL)
    {
        SDL_WaitThread(preset_fetch.thread, NULL);
        preset_fetch.thread = NULL;
    }
}

bool nfc_service_select_preset(Preset *preset)
{
    return false;
}
