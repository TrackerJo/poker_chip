# Smart puck software baseline · 546d08e

The desktop app already has substantial scoring, navigation, and music functionality. The next milestone is to make one existing player action round-trip through the existing service interface, then let the same UI use a phone adapter. Keep the existing game logic independent of that work.

## What exists and what remains

| Path | Implemented today | Next change |
|---|---|---|
| Startup and navigation | `src/main.c` creates seven screens including welcome, home, game selection, player entry, score, Retro and music. `components.c` provides reusable controls and hold-to-home handling. | Keep these screens. Separate desktop startup from shared UI creation. Add voice and NFC destinations to `UiScreens`. |
| Home | `src/home_ui.c` wires Score to games and Music to the player. Voice, Golf and NFC have icons that all open game selection. The Retro button is commented out. | Replace two placeholder callbacks for V1. Decide whether to expose or hide Golf and Retro. Avoid allocating unused screens on the ESP. |
| Scoring | `game_select_ui.c` defines Euchre, Oh Hell, Pinochle, Cribbage and Score Counter. `add_player_ui.c` has name entry and roster management. `score_ui.c` includes touch/drag scoring, player switching, leaderboard, Euchre trump selection and hand completion. | Preserve the existing UI and rules. Verify gestures on the real panel and add a resume path. Check intended Cribbage finish behavior since its current field caps at 120. |
| Local state | `game_state.c` manages players, score bounds, current fields, previews, validated hand completion and linked history. Starting a new game destroys the old state. | Save stable game kind, players, scores, active player and unfinished hand fields. Reconstruct pointers on load. Bound history growth for device memory. Include trump selection if it should survive restart. |
| Desktop Spotify | `tools/spotify_bridge.py` implements PKCE, refresh, /state, /commands and paged playlist/item APIs. `src/simulator/music_service.c` uses SDL workers and the curl adapter for fetching and starting playback. | Retain the bridge for desktop development. Add asynchronous state and command-result operations to `src/music_service.h`. The current worker can launch successfully even if the HTTP command later fails. |
| Playlist playback | `music_ui.c` sends playlist URI plus position 0 for playlist play, or original item position for track play. Browsing handles songs, episodes, empty results, load errors and retries. | Support ordinary nonempty next pages. The C playlist fetch asks for 10 with no offset. Track Next is offered on empty filtered pages. Keep original Spotify positions after filtering. |
| Main player | `main.c` seeds MusicState with a sample track. `music_ui.c` toggles play locally, changes mock tracks for previous/next, cycles local repeat/shuffle, and has empty volume callbacks. The Python bridge already supports play, pause, next and previous. | Poll /state through the service, send commands, refresh and reconcile after completion. Hide unsupported controls. Give incoming strings owned storage and explicit command counts. Avoid indexing mock tracks with real queue data. |
| Retro | `tools/retro_feed.py`, file adapter, feed display, friend picker and standalone viewer exist. `retro_feed_ui.c` includes an ESP PSRAM allocation branch. | Resolve the navigation test against intended home design. Defer photo transfer for V1. The feed size option does not resize the main app. |
| Device | Four Arduino sketches cover wire tracing, probing, display and touch diagnostics. Root CMake builds SDL programs. | Create the embedded application target, LVGL display/input drivers, storage, power, wake, haptics and BLE adapters. Preserve the sketches for bench work. |
| New product code | No companion project, BLE transport, voice mailbox, audio recording/playback service or NFC writer found in the project sources. | Build these as new features. Test with simulated adapters before the custom board arrives. |

## Checks performed

Fresh CMake build of main, music_load_test, retro_feed_test and retro_app_test succeeded. Tests used local fixtures, without account or hardware access.

- **13 Python tests passed** covering Spotify playlist/item handling and Retro export.
- **music_load_test passed** with stubbed bridge responses, including failure states, retry and empty-page navigation. It explicitly forbids playback during browsing. It does not verify a real playback command.
- **retro_feed_test passed** using the three-frame demo at 240 pixels.
- **retro_app_test failed at tests/retro_app_test.c:76**. The test clicks home child 3 and expects Retro. No active Retro button exists. Decide the intended route before updating the test. Prefer identifying a named control over an index.
- **Temporary C scoring check passed for all five modes** using the actual game definitions and game_state.c. Covered adding/removing players, rotation, score bounds, missing fields, one matching Oh Hell bid and one failed Pinochle bid. This was a local smoke check, not a permanent test or full UI exercise.

Live Spotify, native phone builds, BLE, panel output, touch gestures and hardware performance remain unverified by this audit.
