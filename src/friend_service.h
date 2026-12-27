#ifndef FRIEND_SERVICE_H
#define FRIEND_SERVICE_H

#include "friend_types.h"
#include <stdbool.h>

bool friend_service_fetch_friends(FriendCollection *friends);
const Friend *friend_service_find(const FriendCollection *friends, unsigned id);

#endif
