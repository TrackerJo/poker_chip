#undef NDEBUG
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <assert.h>
#include <glob.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <cjson/cJSON.h>
#include "score_service.h"
#include "nfc_service.h"

static void await_save(ScoreStorageResult expected)
{
    ScoreStorageResult result = SCORE_STORAGE_NO_RESULT;
    for (int i = 0; i < 5000 && result == SCORE_STORAGE_NO_RESULT; i++) {
        result = score_service_check_storage();
        SDL_Delay(1);
    }
    assert(result == expected);
}

static void load_presets(PresetCollection *presets)
{
    nfc_service_fetch_presets(presets);
    assert(presets->state == PRESETS_LOADING);
    for (int tries = 0; tries < 5000 && !nfc_service_check_presets(presets); tries++)
        SDL_Delay(1);
    assert(presets->state == PRESETS_READY && !nfc_service_presets_changed());
}

static void record_hands(GameState *game)
{
    size_t player, field;
    for (int round = 0; round < 32; ++round) {
        for (int p = 0; p < 2; ++p) {
            if (game->settings->kind == OH_HELL) {
                assert(game_set_field(game, p, OH_HELL_BID, round % 4));
                assert(game_set_field(game, p, OH_HELL_TRICKS, round % 4 + p));
            } else {
                assert(game_set_field(game, p, PINOCHLE_BID, 20));
                assert(game_set_field(game, p, PINOCHLE_POINTS, 12 + p));
                assert(game_set_field(game, p, PINOCHLE_WINNER, p == 0));
            }
        }
        assert(game_finish_hand(game, &player, &field) == FINISH_HAND_OK);
    }
}

int main(int argc, char **argv)
{
    SDL_SetMainReady();
    char temp[] = "/tmp/klippy-test-XXXXXX";
    // The cross-platform relay test supplies an isolated working directory.
    bool relay = argc == 2 && getenv("KLIPPY_TEST_DIR");
    if (relay) {
        assert(!chdir(getenv("KLIPPY_TEST_DIR")));
        if (!strcmp(argv[1], "write")) {
            PresetCollection presets = {0};
            load_presets(&presets);
            assert(presets.count > 0);
            assert(nfc_service_select_preset(&presets.items[0]) == !getenv("KLIPPY_FAIL_WRITE"));
            return 0;
        }
        assert(!strcmp(argv[1], "archive") && access("game-state.json", F_OK) &&
               access("finished-games", F_OK));
    } else {
        assert(argc == 1 && mkdtemp(temp) && !chdir(temp));
    }
    for (int i = GAME_POINT_COUNTER; i <= CRIBBAGE; i++) {
        GameState game = {0};
        assert(game_start(&game, game_settings_for_kind(i)));
        assert(game_add_player(&game, "Alex", 5));
        assert(game_add_player(&game, "Maya", 7));
        assert(score_service_save_game(&game));
        score_service_shutdown();
        game_destroy(&game);
        score_service_fetch_game(&game);
        for (int tries = 0; tries < 5000 && !score_service_check_game(&game); tries++) SDL_Delay(1);
        assert(game.load_state == SCORES_READY && game.settings->kind == i);
        assert(game.player_count == 2 && game.players[1].score == 7);
        if (i == GAME_POINT_COUNTER) {
            FILE *block = fopen("finished-games", "w");
            assert(block && !fclose(block));
            assert(score_service_end_game(&game));
            await_save(SCORE_STORAGE_END_FAILED);
            assert(!access("game-state.json", F_OK));
            assert(!unlink("finished-games"));
        }
        assert(game_add_point(&game, 0));
        if (relay && (i == OH_HELL || i == PINOCHLE)) record_hands(&game);
        assert(score_service_end_game(&game));
        await_save(SCORE_STORAGE_ENDED);
        assert(access("game-state.json", F_OK));
        game_destroy(&game);
    }
    if (relay) return 0;
    glob_t archive;
    assert(glob("finished-games/game-*.json", 0, NULL, &archive) == 0 && archive.gl_pathc == 5);
    for (size_t i = 0; i < archive.gl_pathc; ++i) {
        char data[4096];
        FILE *f = fopen(archive.gl_pathv[i],"r");
        assert(f && fgets(data,sizeof data,f));
        fclose(f);
        cJSON *root = cJSON_Parse(data), *game = cJSON_GetObjectItem(root, "game");
        assert(cJSON_IsNumber(cJSON_GetObjectItem(game, "completed")));
        assert(cJSON_GetNumberValue(cJSON_GetObjectItem(cJSON_GetArrayItem(cJSON_GetObjectItem(game,"players"),0),"score")) == 6);
        cJSON_Delete(root);
        assert(!unlink(archive.gl_pathv[i]));
    }
    globfree(&archive);
    rmdir("finished-games");
    PresetCollection presets = {0};
    load_presets(&presets);
    assert(presets.count == 0);
    for (int revision = 0; revision < 2; ++revision) {
        FILE *next = fopen("pending", "wb");
        assert(next);
        fprintf(next, "{\"presets\":[{\"id\":\"1\",\"name\":\"Version %d\",\"data\":\"https://example.com\"}]}", revision);
        assert(!fclose(next) && !rename("pending", "nfc-presets.json"));
        assert(nfc_service_presets_changed());
        load_presets(&presets);
        assert(presets.count == 1 && presets.items[0].name[8] == '0' + revision);
    }
    assert(!unlink("nfc-presets.json") && nfc_service_presets_changed());
    load_presets(&presets);
    assert(presets.count == 0);
    Preset p = {.id="link",.name="Example",.data="https://example.com"};
    assert(nfc_service_select_preset(&p));
    setenv("KLIPPY_FAIL_WRITE","1",1);
    strcpy(p.data, "https://new.example");
    assert(!nfc_service_select_preset(&p));
    char data[1024];
    FILE *tag = fopen("nfc-tag.json","r");
    assert(tag && fgets(data,sizeof data,tag) && strstr(data, "https://example.com"));
    fclose(tag);
    unlink("nfc-tag.json");
    unlink("nfc-tag.json.failed");
    assert(!chdir("/") && !rmdir(temp));
    return 0;
}
