# Klippy release checks

Use a fresh simulator data directory per test owner. For hardware runs, record the app version, OS, firmware revision, board and outcome. Do not include private data or raw logs. A simulator pass does not establish physical behavior.

## Simulator verification

The native mailbox test passed on an iPhone 17 Pro simulator and an Android API 36 emulator. Both runs used the local Auth, Firestore, Functions and Storage emulators and two independent puck directories. Each run created two accounts, accepted a friendship, exchanged one silent recording each way, interrupted a read, dropped the commit acknowledgment and checked one alert per ID. The native test opens the banner on the LVGL home screen, taps the sender and waits for SDL to finish playing a silent WAV before forwarding the played receipt. It verified played receipts, removed the test accounts and checked that deleting one account preserved the other’s mailbox copies.

The playback relay test passed through the C simulator client, Python peripheral and Flutter app logic with a simulated Spotify endpoint. The puck selected position 11 after an unavailable item, received confirmed playback and skipped once. A dropped connection after the skip forced the phone to reload its database and return the cached result. The test rejects desktop bridge calls. Separate tests cover token renewal, revocation and playback changes during a pending poll.

The current project stays on the free plan. Cloud audio delivery, push registration, a public support address and physical board testing are deferred. Live Spotify authentication and playback still need an authorized Spotify user and active output.

| Check | Automated or observed evidence | Physical or live check remaining |
|---|---|---|
| Setup | Flutter fake link covers denial, ownership refusal, firmware mismatch and reconnect. The Android loopback run paired and persisted data. | Deny then grant permissions on each OS. Confirm ownership on the device, reject a second phone, reboot, move out of range, reconnect, release and re-pair. |
| Game history | C archive test covers all five modes, reload and storage failure. The relay test drops the first acknowledgment, reopens the phone database and compares all five games with the original archives, including 32 hands each of Oh Hell and Pinochle. | Finish multiple offline games. Interrupt transfer during each phase. Confirm one record per game and verify scores and hands after a cold restart. |
| Spotify | Mock HTTP tests cover position mapping, track selection, external changes, restrictions, network failures and rate limits. A retry test covers duplicate control suppression. The mobile redirect is registered. | Turn off the desktop bridge. Use an authorized account and active player on iOS and Android. Test page boundaries, local or unavailable tracks, external track changes, player restrictions, offline state, expired login, throttling and disconnect. |
| NFC | The relay test saves an offline preset, checks a failed write, fills a 2,048-byte tag, rejects an oversized link, deletes the list and detects a corrupt tag after restart. | At maximum capacity, verify successful tap, failed write, edit, delete, reboot and repeated tap using each platform. |
| Voice | Firebase emulator suites exercise private mailbox access, consent, quota checks, blocking, retry and deletion. The Python peripheral tests interrupted transfers, duplicate receipts and resuming a full ten-second note after a storage failure. The Flutter queue rejects reused IDs with different destinations or audio. | Confirm deployment, push credentials, two phones and two pucks. Use a full-length recording, repeat each transfer, test storage exhaustion, block and replay attempts, and count alerts. |
| Interaction | Flutter tests count haptic requests and check the light and dark routes. Screenshots are in previews. | Check vibration, reduced motion, VoiceOver and TalkBack, text sizes and orientation. |
| Resumption | The foreground timer retries pending work and the lifecycle observer refreshes on resume. | Test lock, backgrounding, app termination and phone restart independently of internet and Bluetooth. Only foreground catch-up is promised. |

Check the [setup guide](README.md) for signing and deployment. Before distribution, review the [data summary](PRIVACY.md) with the operator, publish the reviewed policy and support channel, verify store disclosures and run the checks above on signed builds.
