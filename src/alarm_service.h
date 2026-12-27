#ifndef ALARM_SERVICE_H
#define ALARM_SERVICE_H

#include <stdbool.h>
#include <stdint.h>

enum { MAX_ALARMS = 8, RECENT_ALARMS = 3, MAX_DURATION = 5999, FOCUS_SECONDS = 1500, BREAK_SECONDS = 300 };

typedef enum
{
    COUNTDOWN,
    FOCUS,
    BREAK
} AlarmMode;

typedef struct
{
    int64_t deadline_ms;
    unsigned seconds;
    AlarmMode mode;
} Alarm;

typedef struct
{
    Alarm items[MAX_ALARMS];
    unsigned count;
    unsigned recent[RECENT_ALARMS];
} AlarmState;

int64_t alarm_service_now_ms(void);
void alarm_service_load(AlarmState *state);
bool alarm_service_save(const AlarmState *state);
void alarm_service_chime(void);
void alarm_service_shutdown(void);

#endif
