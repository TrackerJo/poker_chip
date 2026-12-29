#include "voice_service.h"
#include "friend_service.h"

#include <SDL.h>
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

enum
{
    SAMPLE_RATE = 16000,
    BYTES_PER_SECOND = SAMPLE_RATE * 2,
    MAX_BYTES = BYTES_PER_SECOND * VOICE_MAX_SECONDS
};

static SDL_AudioDeviceID device;
static bool recording;
static Uint8 samples[MAX_BYTES];
static Uint32 length;

// Claim at most one durable alert per tick. A replay of the same note
// observes the receipt in either location, including after a restart.
bool voice_service_take_alert(const FriendCollection *friends)
{
    DIR *directory = opendir(".klippy-puck/alerts");
    if (!directory) return false;
    bool notify = false;
    struct dirent *entry;
    while (!notify && (entry = readdir(directory)))
    {
        const char *key = entry->d_name;
        if (strlen(key) > 128 || key[strspn(key,
                "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")])
            continue;
        char pending[160], stored[160], path[320], name[256];
        snprintf(pending, sizeof pending, ".klippy-puck/alerts/%s", key);
        FILE *file = fopen(pending, "r");
        if (!file) continue;
        bool valid = fgets(name, sizeof name, file) != NULL;
        fclose(file);
        if (!valid || strchr(name, '/')) continue;
        name[strcspn(name, "\n")] = 0;
        unsigned sender;
        int end = 0;
        if (sscanf(name, "%9u-%n", &sender, &end) != 1 || !end) continue;
        snprintf(path, sizeof path, "voice-notes/inbox/%s", name);
        bool unread = !access(path, F_OK);
        if (unread && !friend_service_find(friends, sender)) continue;
        snprintf(stored, sizeof stored, ".klippy-puck/stored-%s", key);
        if (!rename(pending, stored)) notify = unread;
    }
    closedir(directory);
    return notify;
}

bool voice_service_fetch_pending(VoiceInbox *inbox, const FriendCollection *friends)
{
    inbox->count = 0;
    DIR *directory = opendir("voice-notes/inbox");
    if (!directory)
        return errno == ENOENT;

    struct dirent *entry;
    while ((entry = readdir(directory)))
    {
        const char *name = entry->d_name;
        unsigned id;
        int end = 0;
        if (sscanf(name, "%9u-%n", &id, &end) != 1 || !end ||
            strlen(name) <= end + 4 || strcmp(name + strlen(name) - 4, ".wav") ||
            !friend_service_find(friends, id))
            continue;

        size_t i = 0;
        while (i < inbox->count && inbox->items[i].sender_id != id)
            i++;
        if (i == inbox->count)
            inbox->count++;
        else if (strcmp(name, inbox->items[i].filename) >= 0)
            continue;

        inbox->items[i].sender_id = id;
        snprintf(inbox->items[i].filename, sizeof inbox->items[i].filename, "%s", name);
    }
    closedir(directory);
    return true;
}

static void capture(void *data, Uint8 *stream, int size)
{
    (void)data;
    Uint32 bytes = SDL_min((Uint32)size, MAX_BYTES - length);
    memcpy(samples + length, stream, bytes);
    length += bytes;
}

void voice_service_stop(void)
{
    if (device)
        SDL_CloseAudioDevice(device);
    device = 0;
    recording = false;
}

void voice_service_reset(void)
{
    voice_service_stop();
    length = 0;
}

static bool open_audio(bool input)
{
    if (!SDL_WasInit(SDL_INIT_AUDIO) && SDL_InitSubSystem(SDL_INIT_AUDIO) != 0)
        return false;

    SDL_AudioSpec spec = {.freq = SAMPLE_RATE, .format = AUDIO_S16LSB,
                          .channels = 1, .samples = 512, .callback = input ? capture : NULL};
    device = SDL_OpenAudioDevice(NULL, input, &spec, NULL, 0);
    return device != 0;
}

bool voice_service_start_recording(void)
{
    voice_service_reset();
    if (!open_audio(true))
        return false;
    recording = true;
    SDL_PauseAudioDevice(device, 0);
    return true;
}

void voice_service_pause(bool paused)
{
    if (recording)
        SDL_PauseAudioDevice(device, paused);
}

unsigned voice_service_duration_ms(void)
{
    if (recording)
        SDL_LockAudioDevice(device);
    Uint32 bytes = length;
    if (recording)
        SDL_UnlockAudioDevice(device);
    return bytes * 1000 / BYTES_PER_SECOND;
}

bool voice_service_play(const VoiceNote *note)
{
    voice_service_stop();
    Uint8 *audio = samples;
    Uint32 bytes = length;
    if (note)
    {
        char path[320];
        snprintf(path, sizeof path, "voice-notes/inbox/%s", note->filename);
        SDL_AudioSpec spec;
        struct stat info;
        if (stat(path, &info) || !S_ISREG(info.st_mode) || info.st_size > MAX_BYTES + 4096 ||
            !SDL_LoadWAV(path, &spec, &audio, &bytes))
            return false;
        if (spec.freq != SAMPLE_RATE || spec.channels != 1 || spec.format != AUDIO_S16LSB)
            bytes = 0;
    }

    bool ready = bytes && bytes <= MAX_BYTES && open_audio(false) &&
                 SDL_QueueAudio(device, audio, bytes) == 0;
    if (note)
        SDL_FreeWAV(audio);
    if (ready)
        SDL_PauseAudioDevice(device, 0);
    else
        voice_service_stop();
    return ready;
}

bool voice_service_playing(void)
{
    return device && !recording && SDL_GetQueuedAudioSize(device) > 0;
}

bool voice_service_mark_read(const VoiceNote *note)
{
    char path[320], read_path[336];
    snprintf(path, sizeof path, "voice-notes/inbox/%s", note->filename);
    snprintf(read_path, sizeof read_path, "%s.read", path);
    return rename(path, read_path) == 0;
}

static bool write_wav(FILE *file)
{
    Uint8 header[44] = "RIFF\0\0\0\0WAVEfmt \x10\0\0\0\x01\0\x01\0";
    Uint32 size = SDL_SwapLE32(length + 36);
    Uint32 rate = SDL_SwapLE32(SAMPLE_RATE);
    Uint32 speed = SDL_SwapLE32(BYTES_PER_SECOND);
    Uint32 bytes = SDL_SwapLE32(length);
    memcpy(header + 4, &size, 4);
    memcpy(header + 24, &rate, 4);
    memcpy(header + 28, &speed, 4);
    header[32] = 2;
    header[34] = 16;
    memcpy(header + 36, "data", 4);
    memcpy(header + 40, &bytes, 4);
    return fwrite(header, sizeof header, 1, file) == 1 &&
           fwrite(samples, length, 1, file) == 1;
}

bool voice_service_save(const unsigned *recipients, size_t count)
{
    if (recording || !length || !count || count > MAX_FRIENDS ||
        (mkdir("voice-notes", 0700) && errno != EEXIST) ||
        (mkdir("voice-notes/outbox", 0700) && errno != EEXIST))
        return false;

    // Publish audio and recipients together by renaming the completed directory.
    char temp[] = "voice-notes/outbox/.draft-XXXXXX";
    if (!mkdtemp(temp))
        return false;
    char audio[96], ids[96], destination[96];
    snprintf(audio, sizeof audio, "%s/note.wav", temp);
    snprintf(ids, sizeof ids, "%s/recipients.txt", temp);
    snprintf(destination, sizeof destination, "voice-notes/outbox/note-%s", temp + strlen(temp) - 6);

    FILE *file = fopen(audio, "wb");
    bool saved = file && write_wav(file);
    if (file && fclose(file))
        saved = false;

    file = fopen(ids, "w");
    saved = saved && file;
    for (size_t i = 0; saved && i < count; i++)
        saved = fprintf(file, "%u\n", recipients[i]) > 0;
    if (file && fclose(file))
        saved = false;

    if (saved && rename(temp, destination) == 0)
    {
        voice_service_reset();
        return true;
    }
    unlink(audio);
    unlink(ids);
    rmdir(temp);
    return false;
}
