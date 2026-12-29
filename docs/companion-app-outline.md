# Klippy companion app capability outline

Klippy is the iPhone and Android companion for the smart puck. It pairs and manages the device, keeps a history of finished games, connects puck controls to Spotify playback, edits NFC presets, and carries voice notes between friends. It gives owners a place to see device status, check what has synced, and recover when a connection fails.

The existing [Klippy project](../klippy/) is a Flutter starter. Use it as the mobile starting point. The older [V1 plan](v1-plan.md) proposed React Native before the current scaffold. The [hardware spec](smart-puck-v1.md) defines the original four product flows. The current simulator also has Alarm and Random screens, local voice and friend data, and file-backed NFC presets. Those prototypes establish behavior to build from. The mobile BLE connection, hardware integration, and network voice delivery still need implementation.

## 1. Product scope

| Feature | Phone responsibility | Puck responsibility | Scope |
| --- | --- | --- | --- |
| Device | Pair, reconnect, show status and transfers, help recover | Confirm ownership and report capabilities and status | V1 foundation |
| Spotify | Link account, browse Spotify data, relay controls, refresh playback state | Browse and control from the puck using confirmed state | V1 |
| NFC | Create, edit, organize, and sync link presets | Select and write the active tag, verify by reading it back | V1 |
| Voice notes | Manage friends and the Firebase-backed mailbox, relay clips, show delivery status | Record, review, send, alert, and play | V1 |
| Scoring | Sync, save, and view finished games | Score, resume, and archive games offline | V1 |
| Alarm | Phone time sync or timer management if needed | Run countdown, focus, and break timers locally | Phone integration to decide |
| Random | Custom presets if useful | Roll dice, flip a coin, spin | Phone integration to decide |
| Golf, Retro, and expansion | Revisit once feature and sync requirements exist | Golf is a placeholder route. Retro has a separate prototype. | Later |

## 2. First run and device management

- Guide the user to wake the puck, enable Bluetooth, grant the necessary permission, and select their puck from nearby devices. Request notification permission when voice notifications are enabled.
- Pair with physical confirmation and start with one owner per puck. Keep pairing available for local use, with account sign-in when enabling voice and separate authorization when connecting Spotify.
- Show the device name, connection and last sync, battery and charging when reported, firmware version, and available features. Distinguish paired, connecting, connected, syncing, out of range, and needs attention.
- Reconnect after sleep, range loss, phone restart, or app restart. Offer manual reconnect, rename, and forget. Define how to re-pair after a phone change, transfer ownership, or recover after a reset. Explain what happens to pending data before actions that remove it.
- Provide troubleshooting for permissions, Bluetooth being off, stale data, incompatible firmware, and failed transfers. Offer a user-initiated diagnostic export with credentials, private links, and recordings excluded.
- Decide how firmware updates ship. If Klippy owns updates, it needs version and hardware checks, visible progress, interrupted-update recovery, and a way to restore a working version where the device supports it.

## 3. Spotify remote

- Connect, reconnect, and disconnect Spotify through the supported mobile authorization flow. Keep tokens in OS-backed storage and handle expired authorization and missing account access.
- Load playlists and their tracks with pagination. Preserve original track positions so selecting a playable item starts the correct item. Handle empty lists and unavailable or unsupported items.
- Relay play/pause, next, previous, and play-from-playlist requests to the active Spotify player. Expose shuffle, repeat, and volume only when the integration and playback target support them.
- Show the actual current track and playback state, including changes made outside Klippy. Give the puck a pending result followed by success or an actionable error. Catch up on reconnect and handle no active player, unavailable internet, and rate limits.
- Verify playback control on iPhone and Android with the desktop bridge turned off. Playback stays with Spotify and its selected audio output.

## 4. NFC presets

- Create, name, edit, reorder, and delete presets. Start with HTTPS links and validate the encoded size against the puck's advertised limits.
- Save changes on the phone when disconnected and sync on reconnect. Show which revision the puck has applied and surface write or sync failures with retry.
- Let the puck preview and activate a saved preset. Distinguish the saved list from the preset currently written to the tag. Display a preset as active only after the puck reports a verified readback.
- Define how deleting or editing an active preset affects the tag so the phone accurately reflects what a tap opens. Verify tap behavior on both platforms after activation, a failed write, and a puck reboot.

## 5. Accounts, friends, and voice notes

Firebase is the V1 backend for accounts, friends, and voice notes. Klippy connects to Firebase through the FlutterFire plugins. [FlutterFire setup](https://firebase.google.com/docs/flutter/setup)

| Firebase service | Klippy responsibility |
| --- | --- |
| Firebase Authentication | Sign in and identify users for friends and voice delivery |
| Cloud Firestore | Store friend invitations, accepted friendships, mailbox records, and delivery receipts |
| Cloud Storage for Firebase | Store private audio clips with access limited to the sender and authorized recipients |
| Cloud Functions for Firebase | Validate send requests and recipient eligibility, publish mailbox entries after upload, and trigger push notifications |
| Firebase Cloud Messaging | Notify a recipient's phone to fetch new mailbox entries |

Cloud Storage requires the Blaze pay-as-you-go plan. Use a region eligible for the Cloud Storage free tier and set a billing alert before deploying the voice backend. Usage above included quotas is billable. [Storage requirements](https://firebase.google.com/docs/storage/flutter/start) · [Firebase pricing](https://firebase.google.com/pricing)

- Support sign-in, session recovery, and sign-out for the mailbox. Manage display names, invitations, acceptance, and removing or blocking contacts. Sync accepted friends to the puck using stable IDs.
- Accept recordings from the puck with the selected recipients. Persist the clip and its destination before acknowledging the transfer. Queue and resume uploads when internet returns. Start with the current 10-second cap and validate audio format, size, storage limits, and recipient eligibility.
- Show incoming and outgoing notes and their recipients or senders. Make queued, server accepted, delivered to puck, played, and failed states understandable. Give retry and deletion clear effects. Phone recording, review, and playback are separate product decisions.
- Fetch incoming notes on push hints and resync on app open and puck reconnect. Deliver the clip to the puck, verify it, and acknowledge durable storage. Alert once per received note. Preserve multiple notes from one sender in the mailbox, even if the puck shows one unread note per sender at a time.
- Build the supporting service for authenticated accounts and invitations, private clip storage, recipient-scoped mailbox access, push notifications, receipts, blocking, quotas, retention, and deletion. Define what a sender can delete or recall after delivery and what sign-out does to queued notes and cached clips.

## 6. Scoring and saved games

- Keep Euchre, Oh Hell, Pinochle, Cribbage, and Score Counter playable offline. Autosave the active game so players can resume after sleep or restart with their scores and progress intact.
- When players finish a game, save a completed record on the puck before clearing the active game. Include the game type, completion time, players or teams, final scores, and any hand or round history that the mode records. Preserve the active game and offer retry if saving fails.
- Sync finished games over Bluetooth when Klippy reconnects, even without internet. Use stable game IDs to avoid duplicate entries on retry. Keep the puck's pending copy until Klippy confirms it saved the game to persistent storage.
- Show a Games screen with newest games first. Open any saved game to see its players or teams, final standings, and available hand or round history. Saved games are readable while the puck is disconnected and after the phone app restarts.
- Store game history in Klippy's local database. Cloud backup and restoring history on a replacement phone remain product decisions.

## 7. Local puck features and possible phone extensions

- **Alarm.** Keep countdown, focus, and break timers usable without the phone. If Klippy gains timer controls, show puck-confirmed deadlines and completion state, define behavior across restart and clock changes, and avoid duplicate alerts.
- **Random.** Keep dice, coin flips, and spinner results local. If users need custom options or presets, edit them on the phone and sync them to the puck.
- **Golf and Retro.** Define the product workflow before adding app surfaces. A Retro import would need photo access, device-sized media preparation, and transfer and storage limits.

## 8. Synchronization, storage, and failure recovery

- Run the phone as BLE central and the puck as peripheral. Agree on versioned messages and feature capabilities at connection time. Support command results, state notifications, and resumable bulk transfers with bounded payloads, checksums, and timeouts.
- Give each command or transfer a stable ID. Ignore duplicate commands and stale results, and refresh state after reconnect. Persist settings and queued work across restarts. Report full storage and failed transfers so the user knows what was saved and what still needs attention.
- Assign one authority for each state. Klippy stores NFC preset definitions, the cached friend list, and its saved game history. Spotify provides playback state through Klippy. The puck owns the active tag readback, hardware status, active game, completed games pending sync, local timers, and unsent recordings. The mailbox service owns accepted message IDs, friendship state, and delivery receipts.
- Work with BLE and internet failing independently. A connected phone can edit and sync NFC presets offline. An online phone can receive mailbox messages while the puck is away. Wait for the puck to confirm delivery when it returns. Document background and locked-phone behavior based on real tests, with catch-up on reconnect as the release baseline.
- Protect owner-only commands, tokens, and private recordings. Retain files only as long as needed. Clear account-bound caches according to the sign-out and deletion rules. Keep operational logs free of note contents and secrets.

## 9. Main app screens

Klippy should feel playful, fun, and clean. Use generous spacing, clear typography, and a restrained palette with bright accents drawn from the puck’s app icons. Let each screen’s main action stand out, such as pairing a puck, adding an NFC preset, or opening a saved game.

- Give pairing and other successful actions a little personality. A brief puck animation on first connection or a small celebration when a finished game arrives can make those moments feel rewarding. Respect the phone’s reduced-motion setting.
- Keep the Games list easy to scan. Use a small game icon and show the game name, date, and result at a glance. Put detailed scores and recorded rounds on the game detail screen.
- Keep labels short and conversational. Use direct status text like “Looking for your puck,” “Saved on this phone,” and “Waiting to send.” Put a clear next action beside errors users can resolve.
- Use icons and color to add character and reinforce status. Give essential controls and status indicators text labels, readable contrast, and comfortable tap targets.

| Screen | What the user can do |
| --- | --- |
| Setup | Find and pair a puck, resolve permission or connection issues |
| Device | See status, last sync and active transfers, reconnect or manage ownership |
| Games | Browse past games and view final standings and recorded rounds |
| NFC presets | Manage links and see sync and active-tag status |
| Music | Connect Spotify, see player status, resolve account and playback errors |
| Voice and friends | See mailbox and delivery status, manage invitations and contacts, retry transfers |
| Settings and help | Manage permissions, notification preferences and privacy, access troubleshooting and diagnostics |

Use accessible labels, scalable text, and clearly distinguish pending, confirmed, and failed actions. Show feature availability based on the paired puck and the relevant service state.

## 10. Build order and release checks

1. **Pairing and a round trip.** Pair on iPhone and Android, return device status, and send one puck playback command through a fake phone player. Disconnect mid-command and confirm retry cannot apply it twice. Start with simulator or dev-board fixtures, then repeat on physical devices.
2. **Scoring.** Resume a saved game after a puck restart. Finish it while the phone is disconnected, start a new game, then reconnect and check that the finished game appears once with the correct results. Interrupt and retry the sync. Reopen Klippy away from the puck and verify that the game is still viewable.
3. **Spotify.** Browse and play a chosen item, then confirm the puck follows changes made in Spotify. Check expired login, no active player, a failed command, and reconnect.
4. **NFC.** Edit a link offline, sync it, activate on the puck, and tap successfully with both phones. Simulate a failed write and verify the app still shows the last confirmed state.
5. **Voice.** Exchange notes in both directions between two accounts and two pucks. Interrupt each transfer hop, retry, and verify one stored note and one puck alert per ID. Test blocked recipients, full storage, and access control.
6. **Release readiness.** Test permission denial, Bluetooth or network off, sleep, phone lock, backgrounding, process death, ownership transfer, and firmware compatibility. Verify local puck features still work during those failures. Set up signed iOS and Android test builds, backend environments, production release configuration, privacy disclosures, and a support path.

## 11. Product decisions still open

- Whether Klippy can record or play voice notes directly, and whether to ship multi-recipient sending when the simulator already accepts multiple recipients.
- How long clips are kept, how invites work, and what happens to delivered copies on deletion.
- Which hardware status and controls the puck exposes, how firmware updates and recovery are delivered, and whether one phone should eventually manage multiple pucks.
- Whether profiles, saved games, and NFC presets follow an owner to a new phone. Whether alarms and random presets need phone screens.
- Which OS versions, playback controls, and background delivery behaviors are supported at launch, after testing on real devices.
