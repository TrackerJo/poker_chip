#undef NDEBUG
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include "home_ui.h"
#include "friend_service.h"
#include <string.h>
#include "voice_ui.h"
#include "voice_service.h"
#include <assert.h>
#include <glob.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/stat.h>

static void flush(lv_display_t *display, const lv_area_t *area, uint8_t *pixels)
{
    (void)area;
    (void)pixels;
    lv_display_flush_ready(display);
}

static void open_screen(lv_obj_t *screen, uint32_t duration)
{
    (void)duration;
    lv_screen_load(screen);
}

static void tap(lv_obj_t *button)
{
    assert(!lv_obj_is_hidden(button));
    lv_obj_send_event(button, LV_EVENT_SHORT_CLICKED, NULL);
}

int main(int argc, char **argv)
{
    char dir[] = "/tmp/puck-voice-XXXXXX";
    bool delivery = argc == 2 && !strcmp(argv[1], "delivery");
    if (!delivery) assert(argc == 1 && mkdtemp(dir) && chdir(dir) == 0);
    SDL_SetMainReady();
    SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
    lv_init();
    lv_display_t *display = lv_display_create(DISPLAY_SIZE, DISPLAY_SIZE);
    uint8_t draw[DISPLAY_SIZE * 20 * 2];
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display, draw, NULL, sizeof draw, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display, flush);
    UiScreens screens = {
        .home = lv_display_get_screen_active(display),
        .voice = lv_obj_create(NULL),
        .open_screen = open_screen};
    home_ui_create(&screens);
    VoiceUi ui = {0};
    voice_ui_create(&ui, &screens);
    if (delivery)
    {
        // The native integration harness supplied an isolated mailbox.
        assert(lv_obj_is_hidden(ui.alert));
        lv_tick_inc(600);
        lv_timer_handler();
        tap(ui.alert);
        assert(lv_obj_is_hidden(ui.alert) && lv_screen_active() == screens.voice);
        assert(ui.inbox.count == 1);
        tap(lv_obj_get_child(ui.avatars, 0));
        assert(ui.playing);
        for (unsigned i = 0; ui.playing && i < 130; i++)
        {
            SDL_Delay(100);
            lv_tick_inc(100);
            lv_timer_handler();
            assert(lv_obj_is_hidden(ui.alert));
        }
        assert(!ui.playing && !ui.inbox.count);
        lv_screen_load(screens.home);
        lv_tick_inc(600);
        lv_timer_handler();
        assert(lv_obj_is_hidden(ui.alert));
        SDL_Quit();
        return 0;
    }
    FriendCollection fresh;
    setenv("KLIPPY_PUCK", "1", 1);
    assert(friend_service_fetch_friends(&fresh) && fresh.count == 0);
    unsetenv("KLIPPY_PUCK");
    tap(lv_obj_get_child(screens.home, 3));
    assert(lv_screen_active() == screens.voice && !ui.inbox.count);
    tap(ui.record);
    SDL_Delay(160);
    tap(ui.pause);
    unsigned duration = voice_service_duration_ms();
    SDL_Delay(100);
    assert(ui.paused && duration && duration == voice_service_duration_ms());
    tap(ui.pause);
    SDL_Delay(160);
    tap(ui.stop);
    assert(ui.picking && voice_service_duration_ms() > duration);
    assert(lv_obj_has_state(ui.send, LV_STATE_DISABLED));
    tap(ui.preview);
    assert(voice_service_playing());
    tap(ui.preview);
    tap(lv_obj_get_child(ui.avatars, 0));
    tap(ui.next);
    tap(lv_obj_get_child(ui.avatars, 1));
    tap(ui.previous);
    assert(ui.selected[0] && ui.selected[4]);
    assert(!lv_obj_has_state(ui.send, LV_STATE_DISABLED));
    FILE *changed = fopen("friends.txt", "w");
    assert(changed && fputs("42 Casey", changed) > 0 && !fclose(changed));
    tap(ui.send);
    assert(ui.picking && voice_service_duration_ms() && !ui.selected[0]);
    assert(lv_obj_has_state(ui.send, LV_STATE_DISABLED));
    assert(ui.friends.count == 1 && ui.friends.items[0].id == 42);
    assert(!unlink("friends.txt"));
    lv_tick_inc(600);
    lv_timer_handler();
    assert(ui.friends.count == 5);
    tap(lv_obj_get_child(ui.avatars, 0));
    tap(ui.next);
    tap(lv_obj_get_child(ui.avatars, 1));
    assert(!mkdir("voice-notes", 0700));
    assert(!mkdir("voice-notes/inbox", 0700));
    FILE *blocker = fopen("voice-notes/outbox", "w");
    assert(blocker);
    fclose(blocker);
    tap(ui.send);
    assert(ui.picking && voice_service_duration_ms());
    unlink("voice-notes/outbox");
    tap(ui.send);
    assert(!ui.picking && !voice_service_duration_ms());

    glob_t files;
    assert(!glob("voice-notes/outbox/*/recipients.txt", 0, NULL, &files));
    assert(files.gl_pathc == 1);
    FILE *file = fopen(files.gl_pathv[0], "r");
    unsigned first, second;
    assert(file && fscanf(file, "%u%u", &first, &second) == 2 && first == 1 && second == 5);
    fclose(file);
    unlink(files.gl_pathv[0]);
    globfree(&files);
    assert(!glob("voice-notes/outbox/*/note.wav", 0, NULL, &files));
    assert(!rename(files.gl_pathv[0], "voice-notes/inbox/1-a.wav"));
    assert(!link("voice-notes/inbox/1-a.wav", "voice-notes/inbox/1-b.wav"));
    *strrchr(files.gl_pathv[0], '/') = 0;
    rmdir(files.gl_pathv[0]);
    globfree(&files);
    lv_screen_load(screens.home);
    lv_screen_load(screens.voice);
    assert(ui.inbox.count == 1);
    tap(lv_obj_get_child(ui.avatars, 0));
    assert(ui.playing);
    tap(ui.stop);
    assert(ui.inbox.count == 1);
    tap(lv_obj_get_child(ui.avatars, 0));
    SDL_Delay(600);
    lv_tick_inc(700);
    lv_timer_handler();
    assert(!ui.playing && ui.inbox.count == 1);
    assert(!strcmp(ui.inbox.items[0].filename, "1-b.wav"));
    tap(ui.record);
    lv_screen_load(screens.home);
    assert(!voice_service_duration_ms());
    file = fopen("friends.txt", "w");
    assert(file);
    fputs("7 Alex Smith\n42 Sam", file);
    fclose(file);
    assert(friend_service_fetch_friends(&ui.friends));
    assert(ui.friends.count == 2 && !strcmp(friend_service_find(&ui.friends, 7)->name, "Alex Smith"));
    file = fopen("friends.txt", "a");
    assert(file);
    fputs("\n7 Duplicate", file);
    fclose(file);
    assert(!friend_service_fetch_friends(&ui.friends) && !ui.friends.count);
    unlink("friends.txt");
    SDL_Quit();
    unlink("voice-notes/inbox/1-a.wav.read");
    unlink("voice-notes/inbox/1-b.wav");
    rmdir("voice-notes/inbox");
    rmdir("voice-notes/outbox");
    rmdir("voice-notes");
    chdir("/");
    assert(!rmdir(dir));
    return 0;
}
