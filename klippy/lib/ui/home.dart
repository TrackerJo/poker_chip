import 'package:permission_handler/permission_handler.dart';
import 'package:share_plus/share_plus.dart';
import 'kit.dart';
import 'library.dart';
import 'remote.dart';
import 'voice.dart';

class Home extends StatelessWidget {
  const Home({super.key});
  @override
  Widget build(BuildContext context) {
    final a = context.app;
    final newGames = a.received != null && now() - a.received! < 6000;
    final count = a.mail.timeline
        .where((n) => ['accepted', 'delivered'].contains(n['state']))
        .length;
    final captions = [
      newGames ? 'Game saved!' : '${a.games.length} saved',
      '${a.links.length} preset${a.links.length == 1 ? "" : "s"}',
      a.music.connected
          ? (a.music.player?['playing'] == true ? 'Playing' : 'Spotify')
          : 'Link Spotify',
      a.mail.uid == null ? 'Sign in' : '$count unread',
    ];
    return Scaffold(
      body: SafeArea(
        child: Center(
          child: ConstrainedBox(
            constraints: const BoxConstraints(maxWidth: 560),
            child: LayoutBuilder(
              builder: (context, box) {
                final height = box.maxHeight;
                final imageHeight = (height * .239).clamp(114.0, 222.0);
                final icon = (height * .095).clamp(48.0, 82.0);
                final compact =
                    box.maxWidth < 355 ||
                    MediaQuery.textScalerOf(context).scale(20) > 29;
                Widget tile(Feature f) {
                  final available = a.supports(f.name);
                  final enabled =
                      available || f == Feature.games || f == Feature.nfc;
                  return Panel(
                    Column(
                      mainAxisAlignment: MainAxisAlignment.center,
                      children: [
                        BadgeIcon(f, size: icon),
                        small,
                        Text(
                          f.label,
                          style: headline,
                          textAlign: TextAlign.center,
                        ),
                        Detail(
                          available ? captions[f.index] : 'Unavailable on puck',
                          center: true,
                        ),
                      ],
                    ),
                    radius: 29,
                    padding: ((height - 640) / 10 + 9).clamp(10.0, 23.0),
                    tap: enabled
                        ? () => context.push(
                            const [
                              GamesPage(),
                              LinksPage(),
                              MusicPage(),
                              VoicePage(),
                            ][f.index],
                          )
                        : null,
                  );
                }

                Widget pair(int index) => IntrinsicHeight(
                  child: Row(
                    crossAxisAlignment: CrossAxisAlignment.stretch,
                    children: [
                      Expanded(child: tile(Feature.values[index])),
                      const SizedBox(width: 12),
                      Expanded(child: tile(Feature.values[index + 1])),
                    ],
                  ),
                );
                return ListView(
                  padding: const EdgeInsets.fromLTRB(16, 8, 16, 16),
                  children: [
                    Row(
                      children: [
                        const SizedBox(width: 5),
                        const Expanded(
                          child: Text(
                            'Klippy',
                            style: TextStyle(
                              fontSize: 40,
                              fontWeight: FontWeight.w800,
                              letterSpacing: -1.6,
                            ),
                          ),
                        ),
                        IconButton(
                          tooltip: 'Settings',
                          icon: const Icon(CupertinoIcons.gear_alt, size: 31),
                          onPressed: () => context.push(const SettingsPage()),
                        ),
                      ],
                    ),
                    gap,
                    Semantics(
                      button: true,
                      label: a.paired ? 'Manage puck' : 'Start pairing',
                      child: Panel(
                        Column(
                          children: [
                            Puck(
                              height: imageHeight,
                              celebrate: a.online || newGames,
                            ),
                            Text(
                              a.paired ? a.name : 'Pair your puck',
                              textAlign: TextAlign.center,
                              style: headline.copyWith(fontSize: 30),
                            ),
                            if (a.paired) ...[
                              small,
                              const DeviceLine(),
                              small,
                            ] else ...[
                              small,
                              Text(
                                'Get started  ›',
                                style: TextStyle(
                                  color: context.tint,
                                  fontSize: 17,
                                  fontWeight: FontWeight.w600,
                                ),
                              ),
                              small,
                            ],
                          ],
                        ),
                        padding: 12,
                        radius: 30,
                        tap: () => context.push(const DevicePage()),
                      ),
                    ),
                    gap,
                    if (compact)
                      for (final f in Feature.values) ...[tile(f), gap]
                    else ...[pair(0), gap, pair(2)],
                  ],
                );
              },
            ),
          ),
        ),
      ),
    );
  }
}

class DeviceLine extends StatelessWidget {
  const DeviceLine({super.key});
  @override
  Widget build(BuildContext context) {
    final a = context.app;
    final battery = a.info['battery'];
    final issue = a.issue != null;
    return Wrap(
      alignment: WrapAlignment.center,
      crossAxisAlignment: WrapCrossAlignment.center,
      spacing: 12,
      runSpacing: 8,
      children: [
        Row(
          mainAxisSize: MainAxisSize.min,
          children: [
            Icon(
              Icons.circle,
              size: 12,
              color: issue
                  ? Colors.orange
                  : a.online
                  ? const Color(0xff17bd55)
                  : Colors.grey,
            ),
            const SizedBox(width: 5),
            Text(
              issue
                  ? 'Needs attention'
                  : a.task.isEmpty
                  ? a.status
                  : 'Syncing',
            ),
          ],
        ),
        if (battery != null)
          Row(
            mainAxisSize: MainAxisSize.min,
            children: [
              Icon(
                a.info['charging'] == true
                    ? CupertinoIcons.battery_charging
                    : CupertinoIcons.battery_100,
                size: 21,
              ),
              Text(' $battery%'),
            ],
          ),
        Text(
          a.device?['synced'] == null
              ? 'Not synced'
              : 'Synced ${when(a.device?["synced"]).toLowerCase()}',
          style: TextStyle(color: context.muted),
        ),
      ],
    );
  }
}

class DevicePage extends StatelessWidget {
  const DevicePage({super.key});
  @override
  Widget build(BuildContext context) {
    final a = context.app;
    return SheetPage(a.paired ? 'Device' : 'Set up your puck', [
      Panel(
        Column(
          children: [
            Puck(celebrate: a.online),
            Text(
              a.paired
                  ? a.name
                  : a.scanning || a.busy
                  ? a.status
                  : 'Wake your puck',
              style: headline,
              textAlign: TextAlign.center,
            ),
            small,
            if (a.paired)
              const DeviceLine()
            else
              Detail(
                a.busy
                    ? 'Approve this phone on the puck to finish pairing.'
                    : 'Keep it nearby and turn on Bluetooth. Allow access when Klippy asks.',
                center: true,
              ),
            small,
          ],
        ),
      ),
      if (a.issue != null)
        Notice(
          a.issue!,
          retry: a.busy ? null : () => a.paired ? a.connect() : a.scan(),
        ),
      gap,
      if (!a.paired) ...[
        ActionButton(
          a.scanning ? 'Looking for your puck' : 'Find my puck',
          a.scanning || a.busy ? null : a.scan,
        ),
        if (a.nearby.isNotEmpty) ...[
          const Section('Nearby'),
          Group([
            for (final d in a.nearby)
              Entry(
                d.name,
                icon: CupertinoIcons.bluetooth,
                subtitle:
                    'ID ending in ${d.id.substring(d.id.length > 5 ? d.id.length - 5 : 0)}',
                tap: a.busy ? null : () => a.connect(d),
              ),
          ]),
        ],
        if (!a.busy && !a.scanning)
          TextButton(
            onPressed: () => Navigator.pop(context),
            child: const Text('Set up later'),
          ),
      ] else ...[
        if (a.task.isNotEmpty) ...[
          Text(a.task),
          small,
          LinearProgressIndicator(value: a.progress),
          gap,
        ],
        ActionButton(
          a.online ? 'Sync now' : 'Reconnect',
          a.busy
              ? null
              : a.online
              ? a.sync
              : a.connect,
        ),
        const Section('About this puck'),
        Group([
          Entry(
            'Name',
            subtitle: a.name,
            tap: () async {
              final value = await prompt(context, 'Puck name', initial: a.name);
              if (value != null && context.mounted) {
                await context.run(() => a.rename(value));
              }
            },
          ),
          Entry('Firmware', subtitle: a.info['firmware'] ?? 'Unknown'),
          Entry(
            'Available features',
            subtitle: (a.info['features'] as List).join(', '),
          ),
          Entry('Last sync', subtitle: when(a.device?['synced'])),
          Entry(
            'Forget puck',
            danger: true,
            tap: () async {
              if (await confirm(
                    context,
                    'Forget ${a.name}?',
                    'Saved games, links and the phone outbox stay here. Partial transfers will be discarded. Unsent copies stay on the puck. ${a.online ? "This releases ownership." : "Reset ownership on the puck before pairing again."}',
                    'Forget',
                    destructive: true,
                  ) &&
                  context.mounted) {
                await context.run(a.forget);
              }
            },
          ),
        ]),
      ],
      gap,
      Group([
        Entry(
          'Bluetooth permissions',
          icon: CupertinoIcons.bluetooth,
          tap: openAppSettings,
        ),
        Entry(
          'Pairing help',
          icon: CupertinoIcons.question_circle,
          tap: () => context.push(const HelpPage()),
        ),
      ]),
    ]);
  }
}

class SettingsPage extends StatelessWidget {
  const SettingsPage({super.key});
  @override
  Widget build(BuildContext context) {
    final a = context.app;
    return SheetPage('Settings', [
      Group([
        Entry(
          'My puck',
          subtitle: a.status,
          icon: CupertinoIcons.dot_radiowaves_left_right,
          tap: () => context.push(const DevicePage()),
        ),
        Entry(
          'Voice and notifications',
          icon: CupertinoIcons.bell,
          tap: () => context.push(const VoicePage()),
        ),
        Entry(
          'Phone permissions',
          icon: CupertinoIcons.lock,
          tap: openAppSettings,
        ),
      ]),
      const Section('Appearance'),
      Group([
        for (final mode in ThemeMode.values)
          Entry(
            switch (mode) {
              ThemeMode.system => 'Match phone',
              ThemeMode.dark => 'Dark',
              ThemeMode.light => 'Light',
            },
            tap: () => context.run(() => a.preference('theme', mode.name)),
            end: a.theme == mode
                ? Icon(CupertinoIcons.checkmark, color: context.tint)
                : const SizedBox.shrink(),
          ),
      ]),
      const Section('Support'),
      Group([
        Entry(
          'Help and privacy',
          icon: CupertinoIcons.question_circle,
          tap: () => context.push(const HelpPage()),
        ),
        Entry(
          'Share diagnostics',
          subtitle: 'Excludes names, links, credentials and recordings.',
          icon: CupertinoIcons.share,
          tap: () {
            final box = context.findRenderObject() as RenderBox;
            context.run(
              () => SharePlus.instance.share(
                ShareParams(
                  text: a.diagnostics,
                  sharePositionOrigin:
                      box.localToGlobal(Offset.zero) & box.size,
                ),
              ),
            );
          },
        ),
      ]),
    ]);
  }
}

class HelpPage extends StatelessWidget {
  const HelpPage({super.key});
  @override
  Widget build(BuildContext context) => SheetPage('Help and privacy', [
    const Group([
      Entry(
        'Can’t find your puck?',
        subtitle:
            'Wake it and move closer. Check Bluetooth and nearby device permissions. Older Android phones also need location enabled.',
      ),
      Entry(
        'Missing a game or link?',
        subtitle:
            'Open Klippy, wake the puck and tap Sync now. Free storage if needed. Transfers resume when both are connected.',
      ),
      Entry(
        'Changing phones?',
        subtitle:
            'Sync first. Forget the puck while connected, then pair on the new phone. Games and presets stay on the original phone. If you lost it, reset pairing on the puck. Erase private data before transferring ownership.',
      ),
      Entry(
        'Firmware and resets',
        subtitle:
            'Install compatible firmware over USB. After a reset, forget the old pairing here and in Bluetooth settings, then pair again.',
      ),
      Entry(
        'What stays private?',
        subtitle:
            'Games and presets stay local. Spotify receives playback requests. When you use Voice, Firebase stores your account, contacts and private clips. Notes expire after 30 days. Delivered copies stay on the receiving puck.',
      ),
      Entry(
        'When Klippy is closed',
        subtitle:
            'Keep the app open for live controls and transfers. Open it again to catch up on missed updates.',
      ),
    ]),
    gap,
    ActionButton('Open phone settings', openAppSettings),
  ]);
}
