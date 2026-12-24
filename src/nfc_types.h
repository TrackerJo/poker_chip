#ifndef NFC_TYPES_H
#define NFC_TYPES_H

#include <stdbool.h>
#include <stddef.h>

#define MAX_PRESETS 10
#define NFC_PRESET_MAX_DATA_BYTES 2048

typedef enum
{
    PRESETS_IDLE,
    PRESETS_LOADING,
    PRESETS_READY,
    PRESETS_ERROR
} NFCLoadState;

typedef enum
{
    PRESET_ERROR_NONE,
    PRESET_ERROR_CONNECTION,
    PRESET_ERROR_SIGN_IN,
    PRESET_ERROR_ACCESS,
    PRESET_ERROR_UNAVAILABLE,
    PRESET_ERROR_RATE_LIMIT,
    PRESET_ERROR_SPOTIFY,
    PRESET_ERROR_LOAD
} PresetLoadError;

typedef struct
{
    char name[128];
    char id[128];
    char data[NFC_PRESET_MAX_DATA_BYTES + 1];
} Preset;

typedef struct
{
    NFCLoadState state;
    PresetLoadError error;
    Preset items[MAX_PRESETS];
    size_t count;
} PresetCollection;

typedef enum
{
    PRESET_FILE_OK,
    PRESET_FILE_MISSING,
    PRESET_FILE_ERROR
} PresetFileResult;

#endif
