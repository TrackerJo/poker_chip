# Klippy

Flutter companion for the smart puck. The home screen opens device management and four feature pages. A shared theme follows the system or a saved override. The pointer listener above the navigator requests a selection haptic on every in-app touch, including dialogs and menus. The OS controls actual feedback. The keyboard, browser authorization sheet and OS permission prompts are system UI.

## Run

Use Flutter 3.44.1 or a compatible Dart 3.12 SDK, Xcode and CocoaPods for iOS 15+, or Android SDK 36 and Java 17 for Android 7+. Run from this directory.

```sh
flutter pub get
flutter run -d <device-id>
```

Normal builds use real BLE, the Poker Chip Spotify application and the kazoom-klippy Firebase project. Spotify uses AppAuth with PKCE and the registered redirect `com.kazoom.klippy://spotify`. No desktop Spotify process or client secret is required. Start playback in Spotify on a supported device first. The app requests private and collaborative playlist read access and playback read and control access. Spotify determines accessible playlists and playable items.

The Firebase project has iOS and Android registrations, email/password authentication and a free Firestore database in us-central1. Sign in, choose a display name and exchange exact friend codes. The mobile app uses atomic writes checked by Firestore rules. A friend code is a Firebase UID. Signed-in users who know it can look up the corresponding display name. Contacts, invitations and mailbox records are owner-readable only.

**Live voice transport remains off until the storage and function deployment below.** The phone accepts recordings into its local encrypted queue. Signing out discards that queue after confirmation. Use the local emulators to exercise the full service without billing.

## Test without hardware

The packaged debug builds in `build/klippy` include a **Simulator** APK for the Android emulator and a **Bluetooth** APK for Android phones. Simulator builds use the local puck and the [local mailbox](#local-mailbox). They still use Spotify's real login when you connect Music. The builds share an app ID, so use separate emulators or a clean app sandbox to avoid mixing accounts. Use synthetic contact and recording data locally.

From the repository root on macOS, launch the LVGL puck and local adapter with one command. You need Python 3.10+, CMake, SDL2, curl and cJSON. The default data directory is build/klippy-demo.

```sh
python3 tools/klippy_demo.py
```

The launcher sets KLIPPY_PUCK=1 for the simulator. The original desktop Spotify bridge stays available when running the simulator without this variable. Use `--fail-write` for a failed NFC write, `--data <folder>` for a new simulated owner or `--ble` to advertise a Mac Bluetooth peripheral instead of the local socket.

From this Flutter directory, use an iOS simulator or Android emulator with the development transport.

```sh
flutter run -d <simulator-id> --dart-define=PUCK_SIMULATOR=true
```

Choose Pair your puck, Find my puck and My puck. Confirm with `y` in the Python terminal. The fixture binds loopback port 8754 and serves one session at a time. Release builds ignore this switch. To pair a real phone over Bluetooth instead, stop the launcher and run `python3 tools/klippy_demo.py --ble` from the repository root. Use a fresh simulator data directory as described in [the protocol](PROTOCOL.md). Approve the OS pairing prompt and type `yes` in the terminal. Grant the terminal Bluetooth access if prompted.

## Local mailbox

With Node 22, Firebase CLI and Java available, start local services from the Flutter directory.

```sh
cd backend/functions
npm ci
cd ..
firebase emulators:start --project demo-klippy --only auth,functions,firestore,storage
```

In another terminal, run the app with `--dart-define=EMULATOR_HOST=127.0.0.1` on an iOS simulator. Use `--dart-define=EMULATOR_HOST=10.0.2.2` on the standard Android emulator. Add the puck simulator flag above to use both. These builds use the demo project and disable push. Use a clean app sandbox when changing environments. Test accounts can be created on the Voice screen. Run `npm test` in backend/functions after all emulators report ready.

For a native end-to-end test, use an empty simulator with no existing Klippy data. The test installs a test build and uses temporary accounts, two separate simulated puck directories and silent WAV fixtures. It runs the LVGL voice controls and SDL dummy audio driver to play each delivered note. It injects an interrupted block and a lost acknowledgment, checks receipts in both directions and counts the alerts. Stop any other running Firebase emulators and run from backend. For Android substitute 10.0.2.2 for 127.0.0.1.

```sh
cmake -S ../.. -B ../../build
cmake --build ../../build --target voice_test
firebase emulators:exec --project demo-klippy --only auth,functions,firestore,storage "python3 ../integration_test/pucks.py <device-id> 127.0.0.1"
```

## Verification

```sh
flutter analyze
flutter test
flutter build apk --debug
flutter build ios --simulator --debug
cd ..
python3 -m unittest discover -s tests -p klippy_puck_test.py
swiftc -typecheck tools/KlippyPeripheral.swift
cmake --build build --target companion_test music_load_test voice_test alarm_test random_test klippy_remote_test
for test in companion_test music_load_test voice_test alarm_test random_test
do
  "build/$test" || exit 1
done
cd klippy
flutter test test/relay.dart
```

The offline relay test imports all five game types across a disconnect, reopens the saved history and checks NFC writes and readback against the C simulator. The music relay test starts the compiled puck client and Python peripheral in a temporary directory. It uses the actual Flutter transport, database and Spotify request code with a simulated Spotify HTTP endpoint. The test closes the link after a skip, reopens the phone database and reconnects. It checks the original playlist position, updated player state and exactly one skip. The desktop Spotify bridge is disabled for this test.

## Release preparation

1. Confirm the final board and firmware implement [the protocol](PROTOCOL.md). Bench-check authenticated pairing, sleep, phone restart, storage exhaustion, transfer interruption, version rejection and reset. OTA is outside this build. Use the board’s USB recovery process.
2. Before enabling paid services, review [Firebase pricing](https://firebase.google.com/pricing), choose a compatible US region, obtain billing approval, enable Blaze and set a budget alert. An alert does not cap spending. Provision the default Cloud Storage bucket in us-central1 and set cleanup for abandoned uploads. Verify retention and authorization with two independent accounts.
3. From backend/functions run `npm ci`, then from backend run `firebase deploy --project kazoom-klippy --only firestore:rules,storage,functions` after billing approval. Configure APNs in Firebase and enable push for the iOS identifier. Build with `--dart-define=MAILBOX_DEPLOYED=true` only after deployment succeeds. The scheduled function removes expired records and files. Confirm Cloud Scheduler is running and the runtime service account has access to the intended bucket.
4. Choose the Apple signing team and provisioning profile for com.kazoom.klippy with Push Notifications. Use a development device for haptic and lock-screen checks. For Android release signing, supply ignored android/key.properties with storeFile, storePassword, keyAlias and keyPassword. Use an absolute keystore path. The release build never falls back to a debug key. Keep credentials out of version control.
5. On iPhone and Android verify Spotify authorization and external player changes with the desktop bridge off, tag taps after successful and failed writes and a reboot, invitation blocking, two-way recording with two pucks, a single alert per ID, and catch-up after force-stop or screen lock. Foreground resync is the designed baseline. Background delivery is unverified.
6. Publish a privacy policy and monitored support address, complete the store data disclosures, and verify account erasure before public distribution. The app’s local diagnostics share sheet deliberately excludes identity, recordings, links and credentials. Do not share database files or raw simulator directories.

Alarm and Random stay on the puck. Golf, Retro, cloud history backup, multiple simultaneous pucks and phone recording or playback are outside this version.

See [release checks](RELEASE.md) and the [data and privacy summary](PRIVACY.md).
