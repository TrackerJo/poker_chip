# Poker Chip

An LVGL interface for a 466 × 466 round display. The desktop simulator uses SDL2.

## Run the simulator

Install CMake, a C/C++ compiler, SDL2, libcurl and cJSON. On macOS, run `brew install cmake sdl2 cjson`.

```sh
git submodule update --init lvgl
cmake -S . -B build
cmake --build build --target run
```

## Regenerate icons and fonts

The simulator uses the checked-in C assets. To change them, edit `tools/ui-assets/generate.mjs` and run these commands from the repository root with Node.js and npm installed.

```sh
npm --prefix tools/ui-assets ci
npm --prefix tools/ui-assets run generate
cmake --build build --target run
```

The generator draws the six launcher icons at 96 × 96 and writes both PNG previews and LVGL RGB565 data. It also builds the repeat icons, podium and font subsets from the LVGL submodule's font files. The 94 px display font covers score digits, signs and “Hello”. Extend the glyph selection before using it for other text. General text uses Montserrat sizes enabled in `lv_conf.h`.

For the ESP32-S3 build, include the generated C assets listed in the simulator target in `CMakeLists.txt` and match the LVGL font settings. Display and touch drivers still need to be validated on hardware.

## Alarms

Tap the purple clock to start a 30-second, 1-minute or 5-minute alarm, repeat one of the last three custom durations that differ from the presets, or set a custom time from 00:01 to 99:59. Pomodoro starts a 25-minute focus period. Tap Break when it finishes to start a five-minute break.

Use Add to run up to eight alarms at once. The arrows cycle through alarms. Cancel or Dismiss removes only the displayed alarm. Hold to return home. Alarms chime in the background and remain available until dismissed.

The simulator stores deadlines and recent durations in `alarms.txt` in its working directory. Startup and window restore prioritize an active game, then alarms. Alarms that expire while the simulator is closed chime when it next runs.

Run `cmake --build build --target alarm_test && ./build/alarm_test` to test the alarm screen with dummy audio.

## Voice notes

Open Voice Notes and tap the red circle to record up to 10 seconds. Pause and resume as needed. Stop opens the friend picker. Use the arrows to page through friends, tap initials to toggle recipients, then tap the checkmark to queue the note. Play previews the recording. The X or returning home discards an unsaved recording.

The simulator uses files relative to its working directory.

- `friends.txt` replaces the five sample friends. Use one unique positive numeric ID and name per line, such as `1 Alex` or `2 Maya Chen`. Up to 64 friends are supported.
- `voice-notes/outbox/note-*/` contains `note.wav` and `recipients.txt` with one ID per line. Delivery is pending future mailbox integration.
- To simulate an incoming note, copy a queued WAV into `voice-notes/inbox/1-001.wav` and reopen Voice Notes. The number before the dash identifies the sender. Use a unique suffix per note and mono 16 kHz, 16-bit PCM audio. Tap an avatar to play the first unread note from that friend. Completed playback adds a `.read` suffix.

Run `cmake --build build --target voice_test && ./build/voice_test` for the simulator test with dummy audio.

## Spotify bridge

The standalone bridge uses Python 3's standard library and listens on `127.0.0.1:8765`. Create a [Spotify Developer app](https://developer.spotify.com/dashboard) with Web API access, register `http://127.0.0.1:8765/callback` as its redirect URI, and run:

```sh
python3 tools/spotify_bridge.py --client-id YOUR_SPOTIFY_CLIENT_ID
```

Open [Spotify bridge sign-in](http://127.0.0.1:8765/login) and approve access. The bridge refreshes tokens in memory. Sign in again after restarting it. For playback commands, start Spotify playback on your iPhone with the same Premium account.

| Local endpoint | Response or request |
| --- | --- |
| `GET /state` | JSON with `status` set to `signed_out`, `no_track`, or `ready`. When ready, it includes `player`, `track`, `queue`, `device`, and `supportedCommands`. Time values are in seconds. Metadata fields may be null. |
| `POST /commands` | JSON such as `{"command":"pause"}`. Supports `play`, `pause`, `next`, and `previous`. Optional `deviceId` targets a specific Spotify Connect device. |
| `GET /playlists` | Returns `items` with just `name` and `uri`, plus `nextOffset`. Defaults to `limit=10&offset=0`. |
| `GET /playlists/<id>/items` | Returns songs and podcast episodes with `title`, `artist`, and `position`, plus `nextOffset`. Defaults to `limit=10&offset=0`. |
| `POST /commands` with `play_playlist_track` | Provide `playlistUri` and a zero-based `position` to start a song in its playlist. |

Example response from `GET /playlists/<id>/items`

```json
{
  "items": [{"title": "Frog on the Floor", "artist": "100 gecs", "position": 2}],
  "nextOffset": null
}
```

Pass each track's original zero-based `position` to `play_playlist_track`. For episodes, `artist` contains the show name, publisher, or `Podcast`. The bridge skips missing, local, explicitly unplayable and unsupported entries, so the visible row index can differ from the playback position. Both text fields fit in 128-byte C buffers including the terminator. Continue using `nextOffset` even if a filtered page is empty.

Example response from `GET /playlists`

```json
{
  "items": [{"name": "Gym Music", "uri": "spotify:playlist:0123456789ABCDEFGHIJKL"}],
  "nextOffset": null
}
```

Use the array length for the current page's count. Names fit in 127 UTF-8 bytes plus a terminator. The bridge skips entries without a usable playlist URI. If `nextOffset` is a number, request the next page with that offset and the same limit. Pass the full `uri` as `playlistUri` for playback. For the items endpoint, use the ID after the final colon.

```sh
curl http://127.0.0.1:8765/playlists
curl http://127.0.0.1:8765/state
curl -X POST http://127.0.0.1:8765/commands \
  -H 'Content-Type: application/json' -d '{"command":"pause"}'
```

For simulator integration, poll `/state` every few seconds in a background worker and apply updates on the LVGL thread. Send button presses to `/commands` and refresh the state after each successful response. Follow `Retry-After` if Spotify returns HTTP 429.

## Retro photo feed

Open **Retro** beside **Score** on the chip's home screen to start viewing photos. Tap a photo to advance, tap the name to switch friends, or hold the screen to return home. See the [Retro feed guide](docs/retro-feed.md) for downloading photos and board integration.
