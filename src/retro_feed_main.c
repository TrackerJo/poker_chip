#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>

#include "retro_feed_ui.h"
#include "retro_feed_files.h"

int main(int argc, char **argv)
{
    if (argc < 2 || argc > 3) {
        fprintf(stderr, "Usage: %s FEED_DIRECTORY [SECONDS_PER_PHOTO]\n", argv[0]);
        return EXIT_FAILURE;
    }
    char *end = NULL;
    unsigned long seconds = argc == 3 ? strtoul(argv[2], &end, 10) : 8;
    if (seconds < 1 || seconds > 3600 || (argc == 3 && (!*argv[2] || *end))) {
        fprintf(stderr, "Photo duration must be 1–3600 seconds.\n");
        return EXIT_FAILURE;
    }
    SDL_SetMainReady();
    lv_init();
    lv_display_t *display = lv_sdl_window_create(RETRO_FEED_SIZE, RETRO_FEED_SIZE);
    if (display == NULL)
        return EXIT_FAILURE;

    lv_sdl_window_set_title(display, "Retro Photo Feed");
    lv_sdl_mouse_create();
    RetroFeedFiles feed = { .directory = argv[1] };
    if (!retro_feed_ui_create(lv_display_get_screen_active(display),
                               retro_feed_files_next, &feed, (uint32_t)seconds * 1000)) {
        fprintf(stderr, "Unable to create photo player.\n");
        lv_display_delete(display);
        return EXIT_FAILURE;
    }
    while (lv_display_get_default()) {
        uint32_t delay = lv_timer_handler();
        SDL_Delay(delay == LV_NO_TIMER_READY ? 16 : delay);
    }
    lv_deinit();
    return EXIT_SUCCESS;
}
