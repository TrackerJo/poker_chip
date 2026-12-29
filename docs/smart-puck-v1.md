# Smart puck V1 · hardware specification

**December 23, 2026 · Design in progress · PCB release on hold**

This revision supersedes conflicting status, scope and dimensions in the earlier handoff. The original remains useful for its supplier references, candidate parts, pin table and historical costs. See the [implementation checklist](v1-plan.md).

## Component selection · Fit D

Use the [interactive bill of materials](../hardware/Fit-D-BOM.html) or [CSV](../hardware/Fit-D-BOM.csv) for current design choices and US listing prices. These take precedence over historical candidates. The proposed parts still require schematic, fit and bench checks. Do not release a purchase order from this list. Tailor Pixels PI20261124857 shows a $12 panel, $0 breakout and $25 shipping.

Fit D uses maximum mic and speaker envelopes, optional acoustic seals, printed retainers and flat charging discs on a proposed carrier board. Check physical tolerances, sound and contact retention. The supplied orange extension joins the display flex to the breakout. Confirm which connector mates directly to the populated display flex before committing the board footprint.

## Mechanical revision Fit D

[Case, PCB outline, print instructions and validation](../mechanical/README.md). This fit prototype supersedes the earlier Parts mockup dimensions below for printing. Use Ø57 × 10, Ø53 × 0.8 PCB with three locating holes, side speaker and mic ducts, recessed rear screws and protected 200 mAh VCELL 402030 candidate. The earlier 250 mAh pack will not fit this revision. Keep both the PCB and pack provisional pending routing, flex, power and physical fit checks.

## What V1 must do

| Feature | Puck | iPhone and Android companion |
|---|---|---|
| Scoring | Score and resume locally, archive finished games for sync | Sync and save finished games, view past results offline |
| Spotify | Browse playlists and tracks, control playback and show confirmed player state | Authenticate and control Spotify on the phone or its audio output |
| Dynamic NFC | Select a saved preset, write the active tag, confirm success and allow a phone tap | Edit and sync presets. Start with HTTPS links |
| Voice notes | Select friend, record, review, send, receive, vibrate and play on the built-in speaker | Relay between the puck and the [Firebase mailbox](companion-app-outline.md#5-accounts-friends-and-voice-notes) over the internet |

Keep button haptics and incoming-note alerts. Provide an expansion path for tilt, extra games and Retro. Prioritize the four flows above if space is tight. Tilt hardware is a proposed optional population. No payment capability, standalone Spotify streaming or direct Wi-Fi dependency in this baseline.

## Current prototype

Owner confirms ESP32 board, breadboard, jumpers, pin headers and screen. The handoff identifies an ESP32-S3 and the supplied breakout and extension. Record exact module suffix and memory before assigning final pins. **Touch responds. AMOLED remains blank.** The earlier wiring chat reports no image after direct wiring and resetting the wiring. In the saved log INT edges rose from 1 to 89 while successful reads stayed at 9. PanelProbe showed both ACK and non-ACK results, and panel reads followed pull bias (FF/00). Verify sustained coordinates and release events. Treat panel reads as inconclusive. No verified cause or successful panel readback is recorded here. Preserve the touch setup as a regression test. A working touch controller establishes neither CO5300 power nor QSPI operation.

**Fusion · PokerChip / Parts** — read-only inspection of component body bounds in mm. These are model sizes in local axes. They do not establish clearances or purchased parts.

| Body | X × Y × Z |
|---|---|
| Bottom | 54 × 54 × 10 |
| AMOLED / PCB | 41 × 41 × 1.58 / 46 × 46 × 0.8 |
| Battery / ESP | 20 × 30 × 5 / 15.4 × 20.5 × 2.4 |
| Speaker / SpeakerAmp / Mic | 13 × 18 × 2.5 / 3 × 3 × 0.75 / 2.65 × 3.5 × 0.98 |
| Vibration / HapticDriver | 10 × 10 × 2.7 / 3 × 4.9 × 1.1 |
| NFC / Accelerometer | 3 × 3 × 0.55 / 3 × 3 × 1 |

Start with the 54 mm envelope in place of the earlier approximate 50 mm. The 10 mm allowance includes glass, lid and bottom. Check whether the current Bottom volume includes them. Keep 6.6 mm as a stretch goal. Add missing charger, regulator and inductor, battery termination, flex mate, antenna, ferrite allowance, pads, retention, wake control and fastening volumes before declaring fit.

## What changed since the hardware notes

Reviewed against repository revision `546d08e` and the supplied SMART_PUCK_FULL_HANDOFF archive. The December 23 product priorities are already in that archive. The older display appendix describes an earlier point in the investigation. Keep the original PDFs, photos, initialization text and continuity measurements separate from software assumptions.

| Evidence | Implication for the design |
|---|---|
| Tailor Pixels TOH143XRT-01CG2 drawing, p. 5 | The 31-contact flex callout reads **OK-F302-31115**. Ask the supplier to confirm the text, exact board-side mate, footprint, pin 1, stack height and whether the orange extension can be removed. The nearby six-contact callout belongs to a different connection. |
| `docs/Display-pinout.svg`, `docs/PokerChip-breadboard.svg` | There is now a proposed breakout map. The drawing itself flags the alignment assumption. Record end-to-end continuity by net and board orientation. Pin numbers on the module, breakout holes and ESP GPIOs are three different things. |
| `firmware/{WireCheck,PanelProbe,PanelDiagnostic,ScreenTest}` | Arduino sketches exist for leads, register probing, panel patterns and touch. Keep the working revision and logs with the exact wiring. A successful SPI send alone cannot prove a visible image. |
| `src/ui_screens.h`, `src/welcome_ui.c`, `lv_conf.h` | The main simulator uses 240², RGB565 and SDL. The panel is 466². The Retro export size option does not resize the app. The welcome dissolve writes 4×4 tiles past the edge at 466. Clip both dimensions or disable it before testing native resolution. |
| `src/main.c`, `src/home_ui.c`, `src/game_state.c` | Preserve existing score/game state. Voice and NFC icons currently route to game selection. Retro has a file-backed implementation. No active Retro home route exists. The navigation test fails at line 76. See the [code audit](v1-code-audit.md). |
| `src/music_service.h`, `src/simulator/`, `tools/spotify_bridge.py` | Playlist and track browsing and playback requests have a desktop path. Now Playing starts from mock state. The Python bridge listens on Mac loopback. Reuse its semantics and fixtures on mobile, keep curl, SDL and desktop file access out of the board build. |

### Display interface under test

The following values come from PanelDiagnostic. They describe the test harness and must be reconciled with the working setup and final module before layout.

| Net | Module pin | Sketch GPIO |
|---|---|---|
| CS / CLK / reset | 15 / 18 / 14 | 4 / 5 / 11 |
| D0 / D1 / D2 / D3 | 16 / 17 / **20 / 19** | 6 / 7 / 8 / 10 |
| Touch SDA / SCL / reset / INT | 4 / 5 / 3 / 2 | 12 / 13 / 14 / 15 |

Keep the supplied QSPI column and original initialization bytes with the board revision. Check column offset +6, rows 0–465, RGB565 byte order, even window boundaries, touch address 0x15 and orientation on hardware. PanelDiagnostic uses paired rows while ScreenTest sends single rows. For LVGL, expand dirty regions to valid even boundaries **before** rendering, then signal flush completion after the transfer. Verify corner markers, edge pixels, partial redraws, sleep and repeated cold boots.

### Physical and electrical constraints

- Use the actual cover outline (40.48 × 41 mm bounds), 36.35 mm active circle and 36.85 mm viewing area. The bonded stack is 1.58 ± 0.15 mm. Model the rear components (up to 1.2 mm locally), bend, connector and adhesive separately. Trace the folded view and measure the sample.
- A 1.73 mm display, 0.8 mm PCB and nominal 5 mm pack already use **7.53 mm** wherever they overlap. At 10 mm that leaves 2.47 mm for everything else there, or only 1.27 mm under a 1.2 mm flex component. This omits pack tolerance, adhesive, shell and clearance. Generate section cuts at each tall part. A 6.6 mm version needs a different arrangement or parts.
- Close the rail table for VBAT, VCI, IOVCC, TP supply and VCI_EN against the assembled flex, including source direction, sequence and signal levels. Page 7 lists VBAT minimum 3.3 V. Check behavior as the power path falls below that threshold. Keep display VBAT distinct from raw cell and dock nets.
- Budget **434,312 bytes** per full RGB565 frame. Two 32-row stripes use 59,648 bytes together. A full color-plus-alpha transition costs roughly another 651 kB. Profile largest free DMA block, PSRAM, heap peak, firmware image, assets, retained notes and update partitions before locking a module. The desktop LVGL heap setting alone does not measure these.

## Proposed electrical design and selection criteria

| Block | Starting point | Must be resolved before manufacture |
|---|---|---|
| MCU | ESP32-S3-MINI-1-N4R2 volume from handoff, compare larger-memory S3 if profiling requires it | Check module max size, reserved pins, boot straps, memory, USB recovery and antenna placement against the [Espressif layout guide](https://docs.espressif.com/projects/esp-hardware-design-guidelines/en/latest/esp32s3/pcb-layout-design.html). Keep module antenna away from battery, dock metal and copper per the selected module drawing. |
| Battery | Protected VCELL VP402030, 200 mAh maximum envelope 32.5 × 20.5 × 4.2 mm | Obtain actual maximum dimensions, wire exit, protection limits, discharge peaks, charge limits and temperature requirements. The thinner 180 mAh candidate’s historical 90 mA charge limit conflicts with the old 100 mA proposal. |
| Power | Protected dock input → charger with power path → system rails. Cell connects to charger battery port. [TI BQ25185](https://www.ti.com/product/BQ25185) candidate with programmable low charge current and [TPS63802](https://www.ti.com/product/TPS63802) buck-boost stage | Select a regulated 3.3 V supply across the operating range and separate panel rails as required. Check low-cell operation, charger setting tolerance, termination, thermal limits, temperature sensing, unplug transitions, protection and reverse current. Verify against actual pack and IC sheets before connecting a cell. |
| Audio | 3S 3SM222KMT1KA-P top-port PDM input on [ESP32-S3 I²S0](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-reference/peripherals/i2s.html). Evaluate MAX98357A and PUI AS01808AO-3-R | Allocate I²S clocks, input and output, amplifier mute and power. Verify compatible formats, speaker power limit, mic port direction and acoustic isolation. Use sequential recording and playback. |
| NFC | [ST25DV64KC](https://www.st.com/en/nfc/st25dv64kc.html) candidate on I²C with NDEF URI record | Reserve loop or flex antenna, tuning access and ferrite volume. Compare tap faces with cell, display, screws and magnets installed. Test both phone platforms, RF write restrictions and retained preset through reboot. |
| Feedback and wake | ERM plus DRV2605L candidate, optional LIS2DW12TR, explicit wake input | Check I²C addresses, pull-ups, interrupt availability in sleep, motor transients and noise during recording. Provide accessible wake if touch rail is off. |
| Service | Internal flash, boot, reset and ground pads, rail test points, spare GPIO/I²C pads | Demonstrate recovery with bad application firmware and no functional display. Include isolation or current measurement links. |

At 200 mAh with 20% reserve, 48 hours allows **3.33 mA average at the battery**. Measure sleep, connected idle, bright screen, radio transfer, recording, playback and haptics. Sum mA × hours per day and compare with 80 mAh/day. Separately capture peaks during simultaneous loads. Test the tradeoff between prompt incoming alerts and deeper sleep. A disconnected sleeping puck will need mailbox sync on wake.

## Case and charging interface

Use one coordinate system with the display center as origin and a keyed rear feature defining rotation. Share the PCB outline, mounting points, flexible cable path, acoustic openings, contact centers and keep-outs between Fusion and ECAD. Retain the PCB on posts. Support glass at its perimeter and retain the cell in a smooth pocket with vendor-specified expansion space. Keep tips, bosses and contact force off the pouch.

Use the keyed rim, extended collars and three rear screws. Check the motor tabs with the printed coupon before full assembly. Check access to mate the flex, plug in the battery and reopen the unit without pulling either cable.

For one puck, use a keyed cradle, two flat recessed puck targets and spring contacts in the dock. Magnets are optional retention. Use physical keying to prevent polarity reversal. Select a matched contact pair by datasheet stroke, current, plating, PCB attachment and force. Calculate minimum and maximum compression including print tolerances and add a mechanical hard stop. Support pads mechanically. Use a protected, current-limited USB-C 5 V sink design with correct CC configuration, reverse protection and guarded contacts. Keep charging control on the puck. Validate misalignment and faults with a current-limited test setup and dummy load before testing the assembled unit.
