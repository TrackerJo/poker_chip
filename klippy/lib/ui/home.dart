import 'package:flutter/cupertino.dart'
    show
        CupertinoActivityIndicator,
        CupertinoColors,
        CupertinoDynamicColor,
        CupertinoListSection,
        CupertinoListTile,
        CupertinoListTileChevron,
        CupertinoNavigationBar,
        CupertinoTheme;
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
    final type = CupertinoTheme.of(context).textTheme;
    final background = Theme.of(context).scaffoldBackgroundColor;
    final blue = CupertinoColors.activeBlue.resolveFrom(context);
    final largeText = MediaQuery.textScalerOf(context).scale(17) > 21;
    return Scaffold(
      body: SafeArea(
        child: Center(
          child: ConstrainedBox(
            constraints: const BoxConstraints(maxWidth: 560),
            child: LayoutBuilder(
              builder: (context, box) {
                final imageHeight = (box.maxHeight * .27).clamp(120.0, 220.0);
                final columns = largeText ? 1 : 2;
                Widget tile(Feature f) => _FeatureTile(f, captions[f.index]);
                return ListView(
                  padding: const EdgeInsets.fromLTRB(20, 8, 20, 24),
                  children: [
                    Row(
                      children: [
                        Expanded(
                          child: Text(
                            'Klippy',
                            style: type.navLargeTitleTextStyle,
                          ),
                        ),
                        IconButton(
                          tooltip: 'Settings',
                          icon: const Icon(CupertinoIcons.gear_alt, size: 26),
                          color: blue,
                          onPressed: () => context.push(const SettingsPage()),
                        ),
                      ],
                    ),
                    gap,
                    Semantics(
                      button: true,
                      label: a.paired ? 'Manage puck' : 'Start pairing',
                      child: Material(
                        color: background,
                        shape: RoundedSuperellipseBorder(
                          borderRadius: BorderRadius.circular(24),
                        ),
                        clipBehavior: Clip.antiAlias,
                        child: InkWell(
                          onTap: () => context.push(const DevicePage()),
                          child: Padding(
                            padding: const EdgeInsets.fromLTRB(16, 0, 16, 4),
                            child: Column(
                              children: [
                                Puck(
                                  height: imageHeight,
                                  celebrate: a.online || newGames,
                                ),
                                small,
                                Text(
                                  a.paired ? a.name : 'Pair your puck',
                                  textAlign: TextAlign.center,
                                  style: type.textStyle.copyWith(
                                    fontSize: 24,
                                    fontWeight: FontWeight.w700,
                                  ),
                                ),
                                gap,
                                if (a.paired)
                                  const DeviceLine()
                                else
                                  DecoratedBox(
                                    decoration: ShapeDecoration(
                                      color: blue,
                                      shape: const StadiumBorder(),
                                    ),
                                    child: Padding(
                                      padding: const EdgeInsets.symmetric(
                                        horizontal: 26,
                                        vertical: 10,
                                      ),
                                      child: Text(
                                        'Get started',
                                        textAlign: TextAlign.center,
                                        style: type.textStyle.copyWith(
                                          color: Colors.white,
                                          fontWeight: FontWeight.w600,
                                        ),
                                      ),
                                    ),
                                  ),
                              ],
                            ),
                          ),
                        ),
                      ),
                    ),
                    const SizedBox(height: 24),
                    for (
                      var i = 0;
                      i < Feature.values.length;
                      i += columns
                    ) ...[
                      if (i > 0) const SizedBox(height: 12),
                      IntrinsicHeight(
                        child: Row(
                          crossAxisAlignment: CrossAxisAlignment.stretch,
                          children: [
                            Expanded(child: tile(Feature.values[i])),
                            if (columns == 2) ...[
                              const SizedBox(width: 12),
                              Expanded(child: tile(Feature.values[i + 1])),
                            ],
                          ],
                        ),
                      ),
                    ],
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

class _FeatureTile extends StatelessWidget {
  const _FeatureTile(this.feature, this.caption);
  final Feature feature;
  final String caption;

  @override
  Widget build(BuildContext context) {
    final available = context.app.supports(feature.name);
    final enabled =
        available || feature == Feature.games || feature == Feature.nfc;
    final page = switch (feature) {
      Feature.games => const GamesPage(),
      Feature.nfc => const LinksPage(),
      Feature.music => const MusicPage(),
      Feature.voice => const VoicePage(),
    };
    final text = CupertinoTheme.of(context).textTheme.textStyle;
    final secondary = CupertinoColors.secondaryLabel.resolveFrom(context);
    return Semantics(
      button: true,
      enabled: enabled,
      child: Material(
        color: feature.fill(context),
        shape: RoundedSuperellipseBorder(
          borderRadius: BorderRadius.circular(24),
        ),
        clipBehavior: Clip.antiAlias,
        child: InkWell(
          onTap: enabled ? () => context.push(page) : null,
          child: Padding(
            padding: const EdgeInsets.all(18),
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                Icon(
                  feature.symbol,
                  size: 38,
                  color: enabled
                      ? feature.color.resolveFrom(context)
                      : secondary,
                ),
                const SizedBox(height: 20),
                Text(
                  feature.label,
                  style: text.copyWith(
                    fontSize: 20,
                    fontWeight: FontWeight.w600,
                    color: enabled ? text.color : secondary,
                  ),
                ),
                const SizedBox(height: 3),
                Text(
                  available ? caption : 'Unavailable on puck',
                  style: text.copyWith(fontSize: 15, color: secondary),
                ),
              ],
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

class _SetupPage extends StatelessWidget {
  const _SetupPage();

  @override
  Widget build(BuildContext context) {
    final a = context.app;
    final working = a.scanning || a.busy;
    final found = a.nearby.isNotEmpty;
    final blue = CupertinoColors.activeBlue.resolveFrom(context);
    final type = CupertinoTheme.of(context).textTheme;
    final title = working
        ? a.status
        : found
        ? 'Choose your puck'
        : 'Wake your puck';
    final instructions = a.busy
        ? 'Approve this phone on your puck when prompted.'
        : a.scanning
        ? 'Keep your puck awake and close to your phone.'
        : found
        ? 'Tap your puck below, then confirm on its screen.'
        : 'Bring your puck close to your phone and turn on Bluetooth. Allow access when Klippy asks.';

    Widget link(String label, IconData icon, VoidCallback tap) =>
        CupertinoListTile(
          padding: const EdgeInsets.symmetric(horizontal: 8, vertical: 10),
          leadingSize: 34,
          leadingToTitle: 12,
          leading: DecoratedBox(
            decoration: BoxDecoration(
              color: blue.withValues(alpha: context.dark ? .2 : .10),
              shape: BoxShape.circle,
            ),
            child: Center(child: Icon(icon, color: blue, size: 21)),
          ),
          title: Text(label, maxLines: 4),
          trailing: const CupertinoListTileChevron(),
          onTap: tap,
        );

    return Scaffold(
      appBar: CupertinoNavigationBar(
        middle: const Text('Set up your puck'),
        backgroundColor: Theme.of(context).scaffoldBackgroundColor,
        border: null,
      ),
      body: SafeArea(
        top: false,
        child: Center(
          child: ConstrainedBox(
            constraints: const BoxConstraints(maxWidth: 520),
            child: CustomScrollView(
              slivers: [
                SliverPadding(
                  padding: const EdgeInsets.fromLTRB(24, 12, 24, 12),
                  sliver: SliverFillRemaining(
                    hasScrollBody: false,
                    child: Column(
                      crossAxisAlignment: CrossAxisAlignment.stretch,
                      children: [
                        const Spacer(),
                        Puck(
                          height:
                              (MediaQuery.sizeOf(context).shortestSide * .55)
                                  .clamp(144.0, 230.0),
                        ),
                        const SizedBox(height: 20),
                        Semantics(
                          header: true,
                          liveRegion: true,
                          child: Text(
                            title,
                            textAlign: TextAlign.center,
                            style: type.navLargeTitleTextStyle.copyWith(
                              fontSize: 29,
                            ),
                          ),
                        ),
                        const SizedBox(height: 10),
                        Text(
                          instructions,
                          textAlign: TextAlign.center,
                          style: type.textStyle.copyWith(
                            color: context.muted,
                            height: 1.3,
                          ),
                        ),
                        if (a.issue != null) Notice(a.issue!),
                        if (working) ...[
                          const SizedBox(height: 24),
                          const CupertinoActivityIndicator(radius: 13),
                        ] else if (found) ...[
                          const SizedBox(height: 20),
                          Group([
                            for (final d in a.nearby)
                              Entry(
                                d.name,
                                icon: CupertinoIcons.bluetooth,
                                subtitle:
                                    'ID ending in ${d.id.substring(d.id.length > 5 ? d.id.length - 5 : 0)}',
                                tap: () => context.run(() => a.connect(d)),
                              ),
                          ]),
                        ],
                        const SizedBox(height: 28),
                        link(
                          'Bluetooth permissions',
                          CupertinoIcons.bluetooth,
                          openAppSettings,
                        ),
                        const Divider(
                          height: 1,
                          indent: 54,
                          endIndent: 8,
                          thickness: .4,
                        ),
                        link(
                          'Pairing help',
                          CupertinoIcons.question_circle,
                          () => context.push(const HelpPage()),
                        ),
                        const Spacer(flex: 2),
                        if (!working) ...[
                          const SizedBox(height: 24),
                          FilledButton(
                            style: FilledButton.styleFrom(
                              backgroundColor: found
                                  ? blue.withValues(alpha: .10)
                                  : blue,
                              foregroundColor: found
                                  ? context.tint
                                  : Colors.white,
                              shape: const StadiumBorder(),
                              textStyle: type.textStyle.copyWith(
                                fontWeight: FontWeight.w600,
                              ),
                            ),
                            onPressed: () => context.run(a.scan),
                            child: Text(found ? 'Scan again' : 'Find my puck'),
                          ),
                        ],
                      ],
                    ),
                  ),
                ),
              ],
            ),
          ),
        ),
      ),
    );
  }
}

class DevicePage extends StatelessWidget {
  const DevicePage({super.key});
  @override
  Widget build(BuildContext context) {
    final a = context.app;
    if (!a.paired) return const _SetupPage();
    return SheetPage('Device', [
      Panel(
        Column(
          children: [
            Puck(celebrate: a.online),
            Text(a.name, style: headline, textAlign: TextAlign.center),
            small,
            const DeviceLine(),
            small,
          ],
        ),
      ),
      if (a.issue != null) Notice(a.issue!, retry: a.busy ? null : a.connect),
      gap,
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
    final background = Theme.of(context).scaffoldBackgroundColor;
    final group = BoxDecoration(
      color: Theme.of(context).colorScheme.surfaceContainerLow,
      borderRadius: BorderRadius.circular(18),
    );
    final blue = CupertinoColors.activeBlue.resolveFrom(context);
    final caption = CupertinoTheme.of(context).textTheme.textStyle.copyWith(
      color: CupertinoColors.secondaryLabel.resolveFrom(context),
      fontSize: 13,
      letterSpacing: -.08,
    );

    Widget heading(String label) => Padding(
      padding: const EdgeInsets.fromLTRB(16, 28, 16, 7),
      child: Semantics(header: true, child: Text(label, style: caption)),
    );

    Widget row(
      String title,
      IconData icon,
      CupertinoDynamicColor color,
      VoidCallback onTap, {
      String? status,
      bool disclosure = true,
    }) {
      final stacked =
          MediaQuery.sizeOf(context).width < 360 ||
          MediaQuery.textScalerOf(context).scale(17) > 20 ||
          (status?.length ?? 0) > 13;
      final detail = status == null
          ? null
          : Text(status, maxLines: 4, style: stacked ? caption : null);
      return CupertinoListTile(
        padding: const EdgeInsets.symmetric(horizontal: 16, vertical: 9),
        leadingSize: 30,
        leadingToTitle: 12,
        leading: DecoratedBox(
          decoration: ShapeDecoration(
            color: color.resolveFrom(context),
            shape: RoundedSuperellipseBorder(
              borderRadius: BorderRadius.circular(7),
            ),
          ),
          child: Center(child: Icon(icon, size: 19, color: Colors.white)),
        ),
        title: Text(title, maxLines: 6),
        subtitle: stacked ? detail : null,
        additionalInfo: stacked ? null : detail,
        trailing: disclosure ? const CupertinoListTileChevron() : null,
        onTap: onTap,
      );
    }

    return Scaffold(
      appBar: CupertinoNavigationBar(
        middle: const Text('Settings'),
        previousPageTitle: 'Klippy',
        backgroundColor: background,
        border: null,
      ),
      body: SafeArea(
        top: false,
        child: Center(
          child: ConstrainedBox(
            constraints: const BoxConstraints(maxWidth: 560),
            child: ListView(
              padding: const EdgeInsets.fromLTRB(20, 20, 20, 32),
              children: [
                CupertinoListSection.insetGrouped(
                  backgroundColor: background,
                  decoration: group,
                  margin: EdgeInsets.zero,
                  dividerMargin: 16,
                  additionalDividerMargin: 42,
                  children: [
                    row(
                      'My puck',
                      CupertinoIcons.dot_radiowaves_left_right,
                      CupertinoColors.systemBlue,
                      () => context.push(const DevicePage()),
                      status: a.status,
                    ),
                    row(
                      'Voice and notifications',
                      CupertinoIcons.bell_fill,
                      CupertinoColors.systemRed,
                      () => context.push(const VoicePage()),
                    ),
                    row(
                      'Phone permissions',
                      CupertinoIcons.lock_fill,
                      CupertinoColors.systemGrey,
                      openAppSettings,
                    ),
                  ],
                ),
                heading('APPEARANCE'),
                CupertinoListSection.insetGrouped(
                  backgroundColor: background,
                  decoration: group,
                  margin: EdgeInsets.zero,
                  dividerMargin: 16,
                  additionalDividerMargin: 0,
                  children: [
                    for (final mode in ThemeMode.values)
                      Semantics(
                        selected: a.theme == mode,
                        inMutuallyExclusiveGroup: true,
                        child: CupertinoListTile(
                          padding: const EdgeInsets.symmetric(
                            horizontal: 16,
                            vertical: 10,
                          ),
                          title: Text(switch (mode) {
                            ThemeMode.system => 'Match phone',
                            ThemeMode.dark => 'Dark',
                            ThemeMode.light => 'Light',
                          }, maxLines: 4),
                          onTap: () => context.run(
                            () => a.preference('theme', mode.name),
                          ),
                          trailing: a.theme == mode
                              ? Icon(
                                  CupertinoIcons.checkmark,
                                  color: blue,
                                  size: 21,
                                )
                              : null,
                        ),
                      ),
                  ],
                ),
                heading('SUPPORT'),
                CupertinoListSection.insetGrouped(
                  backgroundColor: background,
                  decoration: group,
                  margin: EdgeInsets.zero,
                  dividerMargin: 16,
                  additionalDividerMargin: 42,
                  children: [
                    row(
                      'Help and privacy',
                      CupertinoIcons.question_circle_fill,
                      CupertinoColors.systemIndigo,
                      () => context.push(const HelpPage()),
                    ),
                    Builder(
                      builder: (anchor) => row(
                        'Share diagnostics',
                        CupertinoIcons.share,
                        CupertinoColors.systemBlue,
                        () {
                          final box = anchor.findRenderObject() as RenderBox;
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
                        disclosure: false,
                      ),
                    ),
                  ],
                ),
                Padding(
                  padding: const EdgeInsets.fromLTRB(16, 7, 16, 0),
                  child: Text(
                    'Diagnostics exclude names, links, credentials and recordings.',
                    style: caption,
                  ),
                ),
              ],
            ),
          ),
        ),
      ),
    );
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
