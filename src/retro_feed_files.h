#ifndef RETRO_FEED_FILES_H
#define RETRO_FEED_FILES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { RETRO_FEED_FRIEND_NAME_SIZE = 96, RETRO_FEED_MAX_FRIENDS = 64 };

typedef struct {
    const char *directory;
    size_t next;
    char friend_name[RETRO_FEED_FRIEND_NAME_SIZE]; /* Empty selects all photos. */
} RetroFeedFiles;

size_t retro_feed_files_friends(const RetroFeedFiles *feed,
                               char names[][RETRO_FEED_FRIEND_NAME_SIZE], size_t capacity);
bool retro_feed_files_next(void *context, uint8_t *pixels, size_t capacity,
                           char *caption, size_t caption_capacity);

#endif
