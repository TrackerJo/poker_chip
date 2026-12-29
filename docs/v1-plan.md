# Smart puck V1 · break and campus build plan

[Current hardware spec](smart-puck-v1.md) · December 23, 2026

**Break goal** — arrive with a reviewable board, printable case and dock prototypes, a reproducible display test and a working phone-to-puck software path that can run without visible pixels. **First campus goal** — get a reliable image and touch on the existing kit. Print fit tests next. Release the custom board after proving the interface.

No fixed deadline. Work down the numbered checkpoints. The time boxes below are suggested first passes for one person, excluding learning time, supplier replies, fabrication and debugging. Repeat a checkpoint if its test fails. Start the hardware and software tracks together so supplier delays do not block development.

## Mechanical progress · Fit D

Start with the [Fusion assembly and exported fit parts](../mechanical/README.md). The side-vented enclosure with rear screws, printed motor tabs, keyed alignment and rounded component guides, layout, board template and keyed rear contact interface now exist. For H3–H5 use the 53 mm template, check the actual component STEP models and route, print and measure the case, then design the mating cradle. The 46 mm proposal and 5 mm pack are historical.

## Existing code to build on

Read the [feature audit and test results](v1-code-audit.md) before estimating work. Five scoring modes, roster controls, shared UI components, game state, a music service interface, Spotify bridge, playlist browsing and playback requests already exist. Preserve them. The remaining state work is synchronization, persistence and recovery.

## First three work sessions

- [ ] **1 · Preserve the bench baseline.** Save the working touch sketch/version, Arduino core, board selection, wiring photos, serial log and any known power arrangement. Record the ESP module marking when accessible. Prepare the campus test sheet below. Draft the supplier questions now.
- [ ] **2 · Open Fusion Parts.** Duplicate the assembly for V1. Add named parameters for outer diameter, total height, PCB plane, screen seat, flex fold and rear contacts. Cut sections through the battery, ESP, flex and speaker. Mark collisions and space available for bosses before adding detail.
- [ ] **3 · Prove the interface in software.** Extend music_service.h with asynchronous playback state and command completion. Connect the existing LVGL play/pause button to the existing desktop bridge. Use a recorded fixture for success, failure and stale state, then reuse the same contract in the companion. Start BLE on the dev board over serial whenever available. Keep the panel out of this test.

**Supplier request to prepare** — For the received TOH143XRT-01CG2 with populated BV6802 flex, please confirm the 31-pin connector callout and mating PCB part number, footprint and mated height, direct connection without the extension, breakout mapping, rail inputs versus outputs, required power/reset sequence and VCI_EN timing. Please share a known-good QSPI trace or example including a color fill, address offsets, readback support and touch report format. Include photos and the observed blank-screen log.

## Hardware track during break

| Step | Work and output | Completion test |
|---|---|---|
| H1 · 1–2 sessions | Build a BOM with part number, source, footprint, max XYZ, stock, price, current, assembly method, CAD link and unresolved fields. Separate owned parts, candidates and confirmed parts. | Price one assembled prototype and a spare, dock, shipping and one revision separately. Get quotes before committing. |
| H2 · 2–4 sessions | Build a pin/rail spreadsheet and schematic sheets for power, boot/recovery, module, display/touch, audio, NFC, haptics, wake and dock input. Include bypass components, test points and measurement links. | Every net has an owner, voltage, direction and reset state. Check I²S, USB, QSPI, shared I²C, wake and flash/PSRAM conflicts. Mark unresolved nets explicitly. |
| H3 · 2–4 sessions | Place true-size footprints on a provisional 53 mm board. Reserve antenna zones, screw access, flex insertion and battery exit first. Import STEP into Fusion and return revised outline and holes to ECAD. | Section cuts fit worst-case parts and a plausible assembly order. If tight, move tall parts side by side or revise diameter before shrinking the cell. |
| H4 · 2–3 sessions | Model a removable rear tray and front bezel, screen ledge, lip, bosses, mic port, speaker gasket and vents. Export a dummy PCB, screen ring, fastener coupon and shell as separate 3MF/STL files. | Show how to assemble and reopen without prying glass, pinching the flex or loading the cell. Leave fit offsets adjustable until printed. |
| H5 · 1–3 sessions | Freeze shared contact coordinates. Model a keyed USB-C cradle with guarded pogo pins, a stop, cable clearance and optional magnet pockets. Draft its small power PCB and export a contact coupon. | Check travel at both tolerance extremes, wrong-angle insertion, contact polarity, cable strain and retention. Dry-fit print precedes any powered test. |
| H6 · iterative | Route confirmed blocks using the chosen fabricator’s stack and limits. Keep uncertain display nets editable. Run electrical and layout checks, inspect footprints at 1:1 and prepare assembly drawings. | Save draft schematic, board, STEP, BOM, placement file, drill and Gerber previews. List every waiver. Hold ordering for the campus release checklist. |

**Assembly choice** — quote professional assembly of dense parts and the fine-pitch connector. Use campus tools for bring-up, case iteration and accessible wiring. Compare with a campus reflow option only after confirming stencil, package limits, inspection and training. [Purdue Bechtel](https://www.purdue.edu/bidc/about/about-the-center/) offers student training and equipment. Confirm availability of a meter, current-limited supply, scope or logic analyzer, microscope, printer and any required reservations before arrival.

## Software track during break

Recommended starting stack is React Native with TypeScript and native BLE support for both phones, C/LVGL shared with the simulator, and an ESP-IDF target using NimBLE. Keep Arduino diagnostics independently reproducible. These are proposed implementation choices.

### S1 · Complete one existing playback path, then switch transports

- [ ] Start with the simulator. Replace mock_state on first load with loading, signed-out, no-track or ready from /state. Wire play/pause, then next/previous through /commands. Return status to the UI and fetch fresh state. Preserve playlist play and selected track position. Disable unimplemented controls.
- [ ] Test a failed command, an empty queue, a track changed externally and normal pagination beyond ten items. Pass when the displayed player follows the actual Spotify device without a restart.

- [ ] Create a companion device page with permission, scan, pair, reconnect, forget and diagnostic log. Start with one paired owner per puck. Use authenticated pairing and explicit physical confirmation for ownership changes. Use test data until pairing is verified.
- [ ] Phone acts as BLE central, ESP as peripheral. Define one versioned service with command writes, event notifications and a bounded bulk channel. Define direction, message ID, length, sequence, revision, timeout, error and retry semantics. Negotiate capabilities and payload size. Sync a fresh snapshot on reconnect.
- [ ] Send a puck play/pause request to a fake phone player, return confirmed state and show it over serial and in a simulated view. Retry the same ID without toggling twice. Test disconnect mid-request. With no dev board, replay identical fixtures on both ends and leave the physical test open.
- [ ] Repeat with a real iPhone and Android individually. Test denied permission, Bluetooth off, lock, background, out of range, process restart and reconnect. Log which events require reopening the app. [Apple documents background execution limits](https://developer.apple.com/library/archive/documentation/NetworkingInternetWeb/Conceptual/CoreBluetooth_concepts/CoreBluetoothBackgroundProcessingForIOSApps/PerformingTasksWhileYourAppIsInTheBackground.html). Guarantee catch-up on reconnect before promising instant delivery.

### S2 · Separate state from screens (2–4 sessions)

- [ ] Keep GameState and MusicState. Add a bounded event queue for service results and shared connection state. UI actions emit intents. Adapters do I/O off the LVGL thread. Apply results and render on the LVGL thread. Ignore stale responses and retain pending actions across navigation. Keep audio bytes outside UI state.
- [ ] Keep active GameState local to the puck. Archive finished games on the puck and sync them to Klippy's saved game history. Phone owns Spotify state, friends and preset definitions. Puck owns active tag readback, hardware status and unsent recordings. Server owns accepted message IDs and delivery receipts. Persist versioned settings and queues. Define full-queue and reset behavior.
- [ ] Add a feature registry with icon, route, capability, initialization and event handler. Replace placeholder routes in home_ui.c. Give each service a simulator fake and ESP adapter. Demonstrate adding a dummy feature without changing the BLE transport.
- [ ] Add a 466² simulator profile alongside 240². Clip or disable the welcome animation, scale fonts, icons and hit areas, check circular clipping, and run memory checks on transitions. Add a separate embedded build without SDL, desktop curl or Python. Compile early and log heap and flash use.

### S3 · Deliver the four features in order

| Feature | Implementation | Pass condition |
|---|---|---|
| Scoring | Keep all five modes. Preserve active-game resume, save a completed record before clearing the active game, and sync finished games by stable ID to Klippy's Games screen. See the [scoring requirements](companion-app-outline.md#6-scoring-and-saved-games). | Resume after restart, finish offline, and reconnect. Verify each finished game appears once and remains viewable offline after app restart. |
| Music · 2–4 sessions | Mobile sign-in with OAuth PKCE and system secure storage. Implement the phone adapter behind the existing interface, retaining playlist and item positions. Send player state on changes and resync after commands. Reuse error views. | Control real phone playback with the Mac bridge off. Verify expired login, no active player, rate limits and unsupported items. [Spotify playback control requires Premium](https://developer.spotify.com/personal/documentation/web-api/reference/start-a-users-playback). |
| NFC · 2–3 sessions | Phone editor → synchronized preset list → puck preview → activate → writing → active or retry. Validate length and URI. Read back the NDEF record before showing success. | Simulate a failed write without falsely marking success. Later tap both phones inside the assembled case after switching presets and after reboot. |
| Voice · multiple iterations | Build the mailbox and audio transfer below. Design friend picker, hold-to-record, timer, cancel, review, send, queued, inbox, playback, delete and error states. | Two accounts exchange one note in each direction, with one alert per received ID. Test interrupted transfers and full storage. |

### S4 · Build voice delivery on Firebase

Set up FlutterFire for iOS and Android. Use Firebase Authentication for accounts, Cloud Firestore for friends and mailbox metadata, Cloud Storage for private clips, Cloud Functions for send validation and notification dispatch, and Firebase Cloud Messaging for delivery hints. Configure Firestore and Storage Security Rules and test sender and recipient access with separate accounts. Cloud Storage requires Blaze billing. Set a billing alert before deployment. [Companion backend scope](companion-app-outline.md#5-accounts-friends-and-voice-notes) · [FlutterFire setup](https://firebase.google.com/docs/flutter/setup)

1. Start with a 10-second cap, mono 16 kHz, 16-bit PCM for bench tests. That is 320,000 bytes per clip. Stream chunks to bounded storage. Measure sustained BLE throughput and choose compression and final duration after listening tests. At an illustrative 20 kB/s one raw transfer takes 16 seconds, and delivery involves two BLE transfers.
2. Use two test accounts and one phone on each platform. Build friend invitations, accepted contacts, authenticated clip upload, private storage, recipient mailbox, push hint, fetch, receipt and deletion. Enforce recipient access, size limits, retention and blocking. Keep tokens and recordings out of logs.
3. Puck A saves locally → phone A persists and uploads → server acknowledges → phone B fetches → puck B verifies and persists → vibrate once. Distinguish queued, server accepted, delivered and played. Resume using note ID, chunk offset and checksum. Keep a local copy until durable acknowledgment.
4. Start with audio fixtures and a simulated second puck. Then test local mic capture and speaker playback independently, followed by the full route. Interrupt each hop, replay duplicate IDs, lock both phones and verify eventual delivery. Check that one user cannot fetch another user’s clip.

## First campus sessions

### 1 · Get pixels before printing

- [ ] Photograph the actual setup. With power removed verify the full mapping, especially D2/D3, reset, enable, grounds and extension orientation. WireCheck checks loose leads only. Confirm the rail design before powering. Measure rails under load and reset timing against the supplier response. Do not guess a higher voltage from a blank screen.
- [ ] Run PanelDiagnostic at 115200. Capture boot output, touch ACKs, coordinates and releases, white flash, RGB sequence and center square. Log supply readings and wiring revision. If no white flash, scope reset, enable, CS, clock and command lane and compare framing with supplier data. FF/00 bias-dependent reads alone cannot identify the fault.
- [ ] If white works but RGB fails, inspect quad lane order, pixel format, windows and timing. If colors work but LVGL fails, isolate offset, byte order, dirty-region alignment and buffer lifetime. Change one variable per run. If still blank with verified rails and trace, send evidence to the supplier before redesigning the board.
- [ ] Require three cold boots, edge markers, RGB, taps and releases at center plus four quadrants, then a playable LVGL score screen and sleep/wake. Archive the passing sketch, photos, trace and pin map.

### 2 · Print and measure

Print the screen seat, dummy board, fastener and dock coupons. Measure actual offsets, then print the shell and cradle. Check cable bend, audio paths, antenna space, screw access and contact alignment with inert substitutes. Open and close ten times. Revise Fusion parameters and reimport the board.

### 3 · Release and bring up the first board

- [ ] Close display uncertainties, pin budget, memory profile, current peaks, cell and charging review, antenna plan, printed fit, programming access and supplier footprint checks. Get a second schematic/layout review. Re-run ERC/DRC and compare fabrication preview against the approved assembly.
- [ ] Order the smallest practical assembled run. Inspect unpowered, check for shorts, verify power rails with a suitable limited bench source, then boot and test recovery. Add display/touch, BLE, NFC, audio and haptics one block at a time. Validate the dock with a dummy load before integrating the approved pack.
- [ ] Run the four end-to-end tests on both platforms. Measure thermal behavior, charge/unplug transitions, radio range, tap reliability, actual daily energy and alert latency in the closed case. Record board revision, firmware commit, phone OS and results. Use this evidence to decide on thinner packaging or a second board.
