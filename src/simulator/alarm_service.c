#include "alarm_service.h"

#include <SDL.h>
#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <sys/time.h>

static SDL_AudioDeviceID speaker;

int64_t alarm_service_now_ms(void)
{
    struct timeval now;
    gettimeofday(&now, NULL);
    return (int64_t)now.tv_sec * 1000 + now.tv_usec / 1000;
}

void alarm_service_load(AlarmState *state)
{
    *state = (AlarmState){0};
    FILE *file = fopen("alarms.txt", "r");
    if (!file)
        return;

    AlarmState saved = {0};
    for (unsigned i = 0; i < RECENT_ALARMS; i++)
    {
        if (fscanf(file, "%u", &saved.recent[i]) != 1 || saved.recent[i] > MAX_DURATION)
            goto done;
    }
    if (fscanf(file, "%u", &saved.count) != 1 || saved.count > MAX_ALARMS)
        goto done;
    for (unsigned i = 0; i < saved.count; i++)
    {
        Alarm *alarm = &saved.items[i];
        unsigned mode;
        if (fscanf(file, "%" SCNd64 " %u %u", &alarm->deadline_ms, &alarm->seconds, &mode) != 3 ||
            alarm->deadline_ms <= 0 || !alarm->seconds || alarm->seconds > MAX_DURATION || mode > BREAK)
            goto done;
        alarm->mode = (AlarmMode)mode;
    }
    *state = saved;
done:
    fclose(file);
}

bool alarm_service_save(const AlarmState *state)
{
    FILE *file = fopen("alarms.txt.tmp", "w");
    if (!file)
        return false;
    for (unsigned i = 0; i < RECENT_ALARMS; i++)
        fprintf(file, "%u ", state->recent[i]);
    fprintf(file, "\n%u\n", state->count);
    for (unsigned i = 0; i < state->count; i++)
    {
        const Alarm *alarm = &state->items[i];
        fprintf(file, "%" PRId64 " %u %u\n", alarm->deadline_ms, alarm->seconds, (unsigned)alarm->mode);
    }
    bool ok = !ferror(file);
    return fclose(file) == 0 && ok && rename("alarms.txt.tmp", "alarms.txt") == 0;
}

void alarm_service_chime(void)
{
    if (!speaker)
    {
        if (!SDL_WasInit(SDL_INIT_AUDIO) && SDL_InitSubSystem(SDL_INIT_AUDIO) != 0)
            return;
        SDL_AudioSpec spec = {.freq = 24000, .format = AUDIO_S16SYS, .channels = 1, .samples = 512};
        speaker = SDL_OpenAudioDevice(NULL, 0, &spec, NULL, 0);
        if (!speaker)
            return;
        SDL_PauseAudioDevice(speaker, 0);
    }

    int16_t pulse[6000] = {0};
    for (int i = 0; i < 4800; i++)
        pulse[i] = (int16_t)((4800 - i) * 2 * sin(i * 6.283185307 * 880 / 24000));
    SDL_ClearQueuedAudio(speaker);
    for (int i = 0; i < 3; i++)
        SDL_QueueAudio(speaker, pulse, sizeof pulse);
}

void alarm_service_shutdown(void)
{
    if (speaker)
        SDL_CloseAudioDevice(speaker);
    speaker = 0;
}
