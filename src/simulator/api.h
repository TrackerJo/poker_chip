#ifndef API_H
#define API_H

#include <stddef.h>
#include <string.h>

typedef struct {
    char *body;
    size_t capacity;
    size_t length;
} ResponseBuffer;

void bridge_request(const char *url, const char *json);

long bridge_get(const char *url, char *body, size_t capacity);

#endif
