#ifndef VOICE_SERVICE_H
#define VOICE_SERVICE_H

#include "voice_types.h"
#include <stdbool.h>

bool voice_service_take_alert(const FriendCollection *friends);
bool voice_service_fetch_pending(VoiceInbox *inbox, const FriendCollection *friends);
bool voice_service_start_recording(void);
void voice_service_pause(bool paused);
unsigned voice_service_duration_ms(void);
void voice_service_stop(void);
bool voice_service_play(const VoiceNote *note);
bool voice_service_playing(void);
bool voice_service_mark_read(const VoiceNote *note);
bool voice_service_save(const unsigned *recipients, size_t count);
void voice_service_reset(void);

#endif
