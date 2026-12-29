#include "nfc_service.h"

#include <SDL_thread.h>
#include <SDL_atomic.h>

#include <cjson/cJSON.h>
#include <string.h>
#include <stdio.h>
#include <errno.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

typedef struct
{
    SDL_Thread *thread;
    SDL_atomic_t done;
    struct stat source;
    char body[32768];
} PresetsFetch;

static PresetsFetch preset_fetch = {0};

bool nfc_service_presets_changed(void)
{
    struct stat current;
    if (preset_fetch.thread) return false;
    if (stat("nfc-presets.json", &current))
        return errno != ENOENT || preset_fetch.source.st_ino != 0;
    // The phone publishes each revision by atomic rename.
    return current.st_ino != preset_fetch.source.st_ino ||
           current.st_size != preset_fetch.source.st_size ||
           current.st_mtime != preset_fetch.source.st_mtime;
}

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

        if (!cJSON_IsString(name) || !cJSON_IsString(id) || !cJSON_IsString(data))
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
        fetch->source = (struct stat){0};
        result = errno == ENOENT ? PRESET_FILE_MISSING : PRESET_FILE_ERROR;
    }
    else
    {
        size_t length = fread(fetch->body, 1, sizeof fetch->body - 1, file);
        int next = fgetc(file);

        if (next == EOF && !ferror(file) && !fstat(fileno(file), &fetch->source))
        {
            fetch->body[length] = '\0';
            result = PRESET_FILE_OK;
        }

        fclose(file);
    }

    SDL_AtomicSet(&fetch->done, 1);
    return result;
}

void nfc_service_fetch_presets(PresetCollection *presets)
{
    PresetsFetch *fetch = &preset_fetch;

    if (presets->state == PRESETS_LOADING ||
        (presets->state == PRESETS_READY && !nfc_service_presets_changed()) ||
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

// Encode one NFC Forum URI record. The simulated tag stores the complete
// NDEF TLV in hex so the adapter can independently verify it on every boot.
static bool encode_uri(const char *url, char *hex)
{
    if (strncmp(url, "https://", 8) || !url[8]) return false;
    const char *suffix = url + 8;
    size_t payload = strlen(suffix) + 1;
    size_t record = payload + (payload <= 255 ? 4 : 7);
    if (record + (record < 255 ? 3 : 5) > NFC_PRESET_MAX_DATA_BYTES) return false;
    unsigned char tag[NFC_PRESET_MAX_DATA_BYTES];
    size_t n = 0;
    tag[n++] = 0x03;
    if (record >= 255) {
        tag[n++] = 0xff;
        tag[n++] = record >> 8;
    }
    tag[n++] = record & 0xff;
    tag[n++] = payload <= 255 ? 0xd1 : 0xc1;
    tag[n++] = 1;
    if (payload > 255) {
        tag[n++] = 0;
        tag[n++] = 0;
        tag[n++] = payload >> 8;
    }
    tag[n++] = payload & 0xff;
    tag[n++] = 'U';
    tag[n++] = 0x04;
    memcpy(tag + n, suffix, payload - 1);
    n += payload - 1;
    tag[n++] = 0xfe;
    const char *digits = "0123456789abcdef";
    for (size_t i = 0; i < n; i++) {
        hex[2*i] = digits[tag[i] >> 4];
        hex[2*i+1] = digits[tag[i] & 0xf];
    }
    hex[2*n] = 0;
    return true;
}

// A failed readback never replaces the last verified tag.
bool nfc_service_select_preset(Preset *preset)
{
    char hex[NFC_PRESET_MAX_DATA_BYTES * 2 + 1];
    if (!preset || !encode_uri(preset->data, hex)) return false;
    cJSON *tag = cJSON_CreateObject();
    bool valid = tag && cJSON_AddStringToObject(tag, "name", preset->name) &&
        cJSON_AddStringToObject(tag, "data", preset->data) &&
        cJSON_AddStringToObject(tag, "id", preset->id) &&
        cJSON_AddStringToObject(tag, "ndef", hex) &&
        cJSON_AddBoolToObject(tag, "verified", true);
    char *data = valid ? cJSON_PrintUnformatted(tag) : NULL;
    cJSON_Delete(tag);
    if (!data) return false;
    FILE *file = fopen("nfc-tag.json.tmp", "w+b");
    char readback[16384];
    size_t length = strlen(data);
    bool ok = file && !getenv("KLIPPY_FAIL_WRITE") && length <= sizeof readback &&
        fwrite(data, 1, length, file) == length && !fflush(file) && !fsync(fileno(file)) &&
        !fseek(file, 0, SEEK_SET) && fread(readback, 1, length, file) == length &&
        !memcmp(data, readback, length);
    if (file && fclose(file)) ok = false;
    cJSON_free(data);
    if (ok && rename("nfc-tag.json.tmp", "nfc-tag.json") == 0) {
        remove("nfc-tag.json.failed");
        return true;
    }
    remove("nfc-tag.json.tmp");
    FILE *flag = fopen("nfc-tag.json.failed", "w");
    if (flag) fclose(flag);
    return false;
}
