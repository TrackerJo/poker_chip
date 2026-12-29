# Klippy data and controls

This summary describes the mobile app and service in this repository. The simulator is for testing with synthetic data. Keep its working directory private.

## Local use

Pairing, games and NFC presets work without an account. Klippy asks for Bluetooth access to discover the puck, confirm ownership and transfer data. On older Android versions, discovery can require location permission. Klippy does not collect location coordinates.

The phone stores the pairing credential, puck status, game history, NFC links, settings and queued transfers in an encrypted database. Its key is held by platform secure storage. Games and links have no Klippy cloud backup. Forgetting the device removes the phone pairing and partial puck transfers. Saved games and presets remain on this phone. Before transferring ownership, clear the puck separately, including pending games and recordings. A verified NFC link remains readable by anyone who taps the tag until the tag is rewritten. Editing or deleting a preset does not change the physical tag.

## Music

Spotify handles authorization and playback. Klippy stores the session in platform secure storage and requests access to playlists, playback status and controls. The paired puck receives the selected library pages, playback metadata and command results. The puck does not receive Spotify credentials. Disconnect in Music to clear the phone session.

## Voice and friends

The Firebase project uses email and password authentication for Voice. Firestore stores display names, invitations, contact state and invitation limits. The friend code is an account identifier. Anyone signed in with the exact code can look up its display name. Share it with people you know. Removing a friend ends the connection. Blocking prevents new invitations and sends. Neither action can retract a copy already delivered.

With live delivery disabled, recordings stay in the encrypted phone queue. With the mailbox service deployed, Klippy uploads selected recordings of up to ten seconds and recipient IDs for delivery. Server functions verify friendship, format, size and quotas. The service can access the audio and stores it in a private Firebase Storage bucket. Mailbox records include sender, timestamps and delivery state. The sender can see the recipient list and receipts. Each recipient can read their own entry. Optional push uses a device token and a generic notification. The message does not include audio or a sender name.

Published notes expire after 30 days, unfinished uploads after a day. The scheduled cleanup removes expired records and files. Delete removes your copy. When everyone has removed their copies the service schedules the original for cleanup. A queued recording can be canceled before uploading. Played or downloaded copies on another device cannot be recalled.

Signing out removes the local contacts, mailbox cache and queued recordings. Use **Voice → Delete account** and confirm with your password to remove the sign-in, profile, contacts and mailbox copies. Other users may retain delivered messages and blocks. The service retains rate-limit counters to prevent abuse. Local games, links and Spotify are independent of Voice.

## Diagnostics

Open **Settings → Help and privacy** for troubleshooting. **Share diagnostics** opens the phone share sheet only when selected. The report contains the operating system, protocol version, connection flags, game and queue counts, sync revisions and last sync time. It excludes names, credentials, friend codes, URLs and recordings. Choose a recipient you trust.
