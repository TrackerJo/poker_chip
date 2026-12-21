# Retro photo feed

The photo player is C and LVGL. Open **Retro** beside **Score** on the chip's home screen to start viewing a friend's photos. The first visit opens the first available friend; later visits remember your selection while the app is running. Photos rotate every eight seconds, and tapping advances immediately. Tap the name at the bottom to choose another friend. Hold the screen to return home. There is no Home button. Rotation pauses while choosing a friend or using another app.

The integrated poker simulator remains 240 × 240. The feed reader scales 240- or 466-pixel source frames to fit, so existing exports work. A separate photo-only simulator also supports the planned 466 × 466 AMOLED.

The downloader currently runs on a computer using the existing Python Retro SDK. It refreshes a folder of prepared images; the C player reads that folder. Authentication and Firestore access have not been ported to ESP32 firmware.

## Planned hardware

The earlier chat **Hardware Feasibility Analysis** identifies a Tailor Pixels **TOH143XRT-01CG2** round touch AMOLED, connected over **QSPI**, and proposes an **ESP32-S3-MINI-1-N4R2** module for the custom PCB. The existing development board's exact variant was not established in that discussion.

The [panel specification](https://tailorpixels.com/product/1-43-inch-amoled-display-on-cell-touch-466x466-mipi-qspi/) lists 466 × 466 pixels. The N4R2 variant has 4 MB flash and 2 MB PSRAM, per the [Espressif module datasheet](https://documentation.espressif.com/esp32-s3-mini-1_mini-1u_datasheet_en.pdf). An SD card was not confirmed in the retrieved design discussion. Do not assume one is present.

The supplier offered a matching connector breakout and provided QSPI connection and initialization material in that chat. Those files are not in this repository, so pin assignments, panel initialization, touch setup, and power circuitry are not implemented here.

## Try the simulator

From the poker chip project directory:

```sh
cmake -S . -B build
cmake --build build --target run
```

Continue past the welcome screen, then tap **Retro**. The app uses `retro-feed-data/` in the project directory. Set `POKER_CHIP_RETRO_FEED_DIR` to use another directory. Without exported photos the picker shows “No photos yet”; export photos and reopen the app to refresh the list.

To run just the photo player:

```sh
cmake -S . -B build
cmake --build build --target retro_feed
retro-sdk/.venv/bin/python tools/retro_feed.py --demo
./bin/retro_feed retro-feed-data
```

The demo creates three sample images without contacting Retro. Pass a duration in seconds to change the rotation speed:

```sh
./bin/retro_feed retro-feed-data 5
```

For the planned AMOLED resolution, build and export matching 466-pixel frames:

```sh
cmake -S . -B build -DRETRO_FEED_SIZE=466
cmake --build build --target retro_feed
retro-sdk/.venv/bin/python tools/retro_feed.py --demo --size 466
./bin/retro_feed retro-feed-data
```

Add `--size 466` to live exports for full-resolution photos. The loader can also scale between 240 and 466 using a single source row. Use `-DRETRO_FEED_SIZE=240` to switch back; changing this setting does not alter the poker screen layout.

## Use Retro photos

Sign in through the SDK's terminal client first so `retro-sdk/.retro-session.json` contains a working refresh session. The exporter uses that session and only reads photos.

Export the current week's photos from your own account and accepted friends:

```sh
retro-sdk/.venv/bin/python tools/retro_feed.py
```

Or choose particular profiles and refresh every five minutes:

```sh
retro-sdk/.venv/bin/python tools/retro_feed.py \
  --username annathecitrus --username chryzm --watch 300
```

Run the player in another terminal. Each rotation rereads the manifest, so refreshed photos appear without restarting it. If no new photos can be downloaded, the existing feed remains available. Close the exporter with Ctrl+C.

The default feed holds up to 32 recent still photos from the current ISO week. Use `--limit` to select 1–64 photos. Videos are skipped. The week uses the computer's local date. Access still depends on what your Retro account can read; an empty historical week list is not used to exclude current-week photos.

The friend picker lists names represented in the exported photos, not every account in your friend list. Playback stays within the selected person's photos. If a friend is missing, include them with `--username`, or export more photos with `--limit 64`. Reopen the picker by tapping the current name to read the refreshed manifest.

`retro-feed-data/` is ignored by Git. Its images are private local copies. Old frame files are retained when the manifest changes; remove the folder when you want to clear all cached photos. Alternate `--output` folders need their own Git exclusion if stored inside a repository.

## Use the C player in board firmware

`src/retro_feed_ui.c` and `src/retro_feed_ui.h` contain the LVGL player. After the board has initialized LVGL and its display, call:

```c
retro_feed_ui_create(screen, load_next_frame, context, 8000);
```

Implement `load_next_frame` using the `RetroFeedLoad` signature. It fills the supplied pixel buffer with a complete native-endian RGB565 image and returns a short author caption. Return `false` when no valid new frame is available; the current photo stays visible. The callback runs on the LVGL thread: download photos separately, then read prepared frames from local storage.

The included `retro_feed_files` adapter reads `feed.txt` and image files through standard C file I/O. It can be used with a mounted SD card or filesystem that supports those calls. Its desktop manifest reader uses about 16 KB of stack, so configure the board task accordingly or provide a smaller custom adapter.

The player allocates two frame buffers: 230,400 bytes total at 240 pixels, or 868,624 bytes total at 466 pixels, plus LVGL widget/display memory. ESP-IDF builds explicitly allocate them in PSRAM and return failure if allocation is unavailable. Enable PSRAM in the board configuration. The planned 2 MB module has enough nominal PSRAM for these two buffers, but total memory use with networking and display drivers still needs measurement. Frames are cropped to a circle during export to avoid an extra runtime clipping layer.

Deleting the parent screen releases the player timer and buffers. Keep its callback context alive until the screen is deleted. The code targets the LVGL version checked out in this repository; other versions may require API adjustments.

This repository currently has an SDL simulator, not a complete ESP32 firmware project. Flashing, Wi-Fi setup, transferring the feed to the device, and board-specific display/touch/storage drivers still need the actual board configuration. Preloading the prepared files onto mounted storage avoids needing Retro credentials on the chip.

## Frame format

`feed.txt` contains up to 64 rows, each with a frame filename, a tab, and the caption. Frames have an eight-byte header: ASCII `RPF1`, little-endian width, and little-endian height. Dimensions are 240 × 240 or 466 × 466. The header is followed by exactly width × height × 2 bytes of little-endian RGB565 pixels. The file adapter validates filenames, dimensions, and length, skips invalid frames, and handles native byte order.

The exporter publishes each file atomically and replaces the manifest after preparing the photos. It does not include image URLs or authentication tokens in the manifest.

## Check the implementation

```sh
retro-sdk/.venv/bin/python -m unittest discover -s tests -p test_retro_feed.py -v
cmake --build build --target retro_feed_test
retro-sdk/.venv/bin/python tools/retro_feed.py --demo --output /tmp/retro-feed-demo
./build/retro_feed_test /tmp/retro-feed-demo /tmp/retro-feed-preview.ppm
```

The C check runs without a window, verifies rotation and missing-feed handling, and renders a preview. It does not contact Retro.

If building the test at 466 pixels, add `--size 466` when generating its demo frames.

Check the integrated home-screen navigation (accepts either demo frame size):

```sh
cmake --build build --target retro_app_test
./build/retro_app_test /tmp/retro-feed-demo /tmp/chip-home.ppm /tmp/chip-retro.ppm
```
