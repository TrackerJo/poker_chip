#ifndef FRIEND_TYPES_H
#define FRIEND_TYPES_H

#include <stddef.h>

#define MAX_FRIENDS 64

typedef struct
{
    unsigned id;
    char name[64];
} Friend;

typedef struct
{
    Friend items[MAX_FRIENDS];
    size_t count;
} FriendCollection;

#endif
