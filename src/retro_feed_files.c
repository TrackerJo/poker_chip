#include "retro_feed_files.h"
#include "retro_feed_format.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MAX_FRAMES = 64, FRAME_BYTES = RETRO_FEED_BYTES };

static bool safe_name(const char *name)
{
    size_t length = strlen(name);
    if (length < 5 || length > 80 || strcmp(name + length - 4, ".rpf"))
        return false;

    for (size_t i = 0; i < length - 4; i++) {
        char c = name[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
              (c >= '0' && c <= '9') || c == '-' || c == '_'))
            return false;
    }
    return true;
}

static void skip_line(FILE *file)
{
    int c;
    while ((c = fgetc(file)) != '\n' && c != EOF)
        continue;
}

static int compare_names(const void *left, const void *right)
{
    return strcmp(left, right);
}

size_t retro_feed_files_friends(const RetroFeedFiles *feed,
                               char names[][RETRO_FEED_FRIEND_NAME_SIZE], size_t capacity)
{
    if (feed == NULL || feed->directory == NULL || names == NULL || capacity == 0)
        return 0;

    char path[1024];
    int length = snprintf(path, sizeof path, "%s/feed.txt", feed->directory);
    if (length < 0 || (size_t)length >= sizeof path)
        return 0;

    FILE *file = fopen(path, "r");
    if (file == NULL)
        return 0;

    size_t count = 0;
    char line[256];
    while (count < capacity && fgets(line, sizeof line, file)) {
        size_t size = strlen(line);
        if (size && line[size - 1] != '\n' && !feof(file)) {
            skip_line(file);
            continue;
        }
        line[strcspn(line, "\r\n")] = '\0';
        char *name = strchr(line, '\t');
        if (name == NULL)
            continue;

        *name++ = '\0';
        if (!safe_name(line) || *name == '\0' || strlen(name) >= RETRO_FEED_FRIEND_NAME_SIZE)
            continue;

        bool duplicate = false;
        for (size_t i = 0; i < count; i++) {
            if (strcmp(names[i], name) == 0) {
                duplicate = true;
                break;
            }
        }
        if (!duplicate)
            snprintf(names[count++], RETRO_FEED_FRIEND_NAME_SIZE, "%s", name);
    }
    fclose(file);
    qsort(names, count, RETRO_FEED_FRIEND_NAME_SIZE, compare_names);
    return count;
}

bool retro_feed_files_next(void *context, uint8_t *pixels, size_t capacity,
                           char *caption, size_t caption_capacity)
{
    RetroFeedFiles *feed = context;
    if (!feed || !feed->directory || !pixels || capacity < FRAME_BYTES ||
        !caption || !caption_capacity)
        return false;

    char path[1024];
    int written = snprintf(path, sizeof path, "%s/feed.txt", feed->directory);
    if (written < 0 || (size_t)written >= sizeof path)
        return false;

    FILE *manifest = fopen(path, "r");
    if (manifest == NULL)
        return false;

    char lines[MAX_FRAMES][256];
    size_t count = 0;
    while (count < MAX_FRAMES && fgets(lines[count], sizeof lines[count], manifest)) {
        size_t length = strlen(lines[count]);
        if (length && lines[count][length - 1] != '\n' && !feof(manifest)) {
            skip_line(manifest);
            continue;
        }
        lines[count][strcspn(lines[count], "\r\n")] = '\0';
        if (strchr(lines[count], '\t'))
            count++;
    }
    fclose(manifest);
    if (count == 0)
        return false;

    for (size_t attempt = 0; attempt < count; attempt++) {
        size_t index = (feed->next + attempt) % count;
        char *label = strchr(lines[index], '\t');
        *label++ = '\0';
        if (!safe_name(lines[index]))
            continue;
        if (*feed->friend_name && strcmp(label, feed->friend_name))
            continue;

        written = snprintf(path, sizeof path, "%s/%s", feed->directory, lines[index]);
        if (written < 0 || (size_t)written >= sizeof path)
            continue;

        FILE *file = fopen(path, "rb");
        if (file == NULL)
            continue;

        uint8_t header[8];
        bool valid = fread(header, 1, sizeof header, file) == sizeof header &&
                     memcmp(header, "RPF1", 4) == 0;
        unsigned width = valid ? (unsigned)(header[4] | (header[5] << 8)) : 0;
        unsigned height = valid ? (unsigned)(header[6] | (header[7] << 8)) : 0;
        valid = valid && width == height && (width == 240 || width == 466);
        if (valid) {
            valid = fseek(file, 0, SEEK_END) == 0 &&
                    ftell(file) == (long)(8 + width * height * 2) &&
                    fseek(file, 8, SEEK_SET) == 0;
        }
        if (valid && width == RETRO_FEED_SIZE) {
            valid = fread(pixels, 1, FRAME_BYTES, file) == FRAME_BYTES;
        }
        else if (valid) {
            /* Scale using one source row, without a third full-frame buffer. */
            uint8_t row[466 * 2];
            for (unsigned y = 0; valid && y < RETRO_FEED_SIZE; y++) {
                unsigned source_y = y * height / RETRO_FEED_SIZE;
                valid = fseek(file, (long)(8 + source_y * width * 2), SEEK_SET) == 0 &&
                        fread(row, 2, width, file) == width;
                if (!valid)
                    break;

                for (unsigned x = 0; x < RETRO_FEED_SIZE; x++) {
                    unsigned source_x = x * width / RETRO_FEED_SIZE;
                    size_t destination = (y * RETRO_FEED_SIZE + x) * 2;
                    pixels[destination] = row[source_x * 2];
                    pixels[destination + 1] = row[source_x * 2 + 1];
                }
            }
        }
        fclose(file);
        if (!valid)
            continue;

        /* The file is little endian; LVGL's in-memory RGB565 is native endian. */
        const uint16_t endian = 1;
        if (*(const uint8_t *)&endian != 1) {
            for (size_t i = 0; i < FRAME_BYTES; i += 2) {
                uint8_t low = pixels[i];
                pixels[i] = pixels[i + 1];
                pixels[i + 1] = low;
            }
        }
        snprintf(caption, caption_capacity, "%s", label);
        feed->next = (index + 1) % count;
        return true;
    }
    return false;
}
