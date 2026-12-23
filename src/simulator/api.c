#include "api.h"

#include <curl/curl.h>
#include <stdio.h>

void bridge_request(const char *url, const char *json)
{
    CURL *curl = curl_easy_init();
    if (curl == NULL) {
        return;
    }

    curl_easy_setopt(curl, CURLOPT_URL, url);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, 6000L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);

    struct curl_slist *headers = NULL;
    if (json != NULL) {
        headers = curl_slist_append(NULL, "Content-Type: application/json");
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, json);
    }

    CURLcode result = curl_easy_perform(curl);
    if (result == CURLE_OK) {
        long status = 0;
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
        fprintf(stderr, "\nBridge returned HTTP %ld\n", status);
    } else {
        fprintf(stderr, "Bridge request failed: %s\n", curl_easy_strerror(result));
    }

    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);
}

static size_t append_response(char *chunk, size_t size, size_t count,
                              void *user_data)
{
    ResponseBuffer *buffer = user_data;
    size_t bytes = size * count;

    if (bytes > buffer->capacity - buffer->length - 1) {
        return 0;
    }

    memcpy(buffer->body + buffer->length, chunk, bytes);
    buffer->length += bytes;
    buffer->body[buffer->length] = '\0';

    return bytes;
}

long bridge_get(const char *url, char *body, size_t capacity)
{
    if (body == NULL || capacity == 0) {
        return 0;
    }
    body[0] = '\0';

    CURL *curl = curl_easy_init();
    if (curl == NULL) {
        return 0;
    }

    ResponseBuffer buffer = {
        .body = body,
        .capacity = capacity,
        .length = 0,
    };

    curl_easy_setopt(curl, CURLOPT_URL, url);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, 6000L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, append_response);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &buffer);

    long status = 0;
    CURLcode result = curl_easy_perform(curl);
    if (result == CURLE_OK) {
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
    } else {
        fprintf(stderr, "Bridge GET failed: %s\n", curl_easy_strerror(result));
        body[0] = '\0';
    }

    curl_easy_cleanup(curl);
    return status;
}
