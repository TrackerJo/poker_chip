#ifndef VOICE_TYPES_H
#define VOICE_TYPES_H

#include "friend_types.h"

#define VOICE_MAX_SECONDS 10

typedef struct
{
    unsigned sender_id;
    char filename[256];
} VoiceNote;

// One unread note per sender. Refresh after listening to get the next one.
typedef struct
{
    VoiceNote items[MAX_FRIENDS];
    size_t count;
} VoiceInbox;

#endif
