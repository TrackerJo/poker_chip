#include "friend_service.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const Friend *friend_service_find(const FriendCollection *friends, unsigned id)
{
    for (size_t i = 0; i < friends->count; i++)
        if (friends->items[i].id == id)
            return &friends->items[i];
    return NULL;
}

bool friend_service_fetch_friends(FriendCollection *friends)
{
    *friends = (FriendCollection){0};
    FILE *file = fopen("friends.txt", "r");
    if (!file)
    {
        if (errno != ENOENT)
            return false;

        // Sample IDs must never become destinations on a linked puck.
        if (getenv("KLIPPY_PUCK")) return true;
        *friends = (FriendCollection){
            .items = {{1, "Alex"}, {2, "Maya"}, {3, "Sam"}, {4, "Jo"}, {5, "Kai"}},
            .count = 5};
        return true;
    }

    bool valid = true;
    char line[128];
    while (fgets(line, sizeof line, file))
    {
        Friend entry = {0};
        line[strcspn(line, "\r\n")] = '\0';
        if (!line[0])
            continue;

        int end = 0;
        if (line[0] < '0' || line[0] > '9' ||
            sscanf(line, "%9u%*[ \t]%63[^\n]%n", &entry.id, entry.name, &end) != 2 ||
            !entry.id || line[end] || friends->count == MAX_FRIENDS ||
            friend_service_find(friends, entry.id))
        {
            valid = false;
            break;
        }

        friends->items[friends->count++] = entry;
    }
    bool loaded = valid && !ferror(file);
    fclose(file);
    if (!loaded)
        friends->count = 0;
    return loaded;
}
