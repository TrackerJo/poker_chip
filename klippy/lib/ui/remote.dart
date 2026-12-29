import 'kit.dart';
import '../core/music.dart';

class MusicPage extends StatelessWidget {
  const MusicPage({super.key});
  @override
  Widget build(BuildContext context) {
    final m = context.app.music;
    final player = m.player;
    bool has(String cmd) => player?['controls'].contains(cmd) ?? false;
    Future<void> send(String cmd, [dynamic value]) async {
      await context.run(() => m.command({'command': cmd, 'value': value}));
    }

    Widget control(String cmd, IconData icon) => IconButton(
      tooltip: cmd,
      iconSize: 34,
      onPressed: has(cmd) ? () => send(cmd) : null,
      icon: Icon(icon),
    );
    return SheetPage('Music', [
      Panel(
        Column(
          children: [
            const BadgeIcon(Feature.music),
            gap,
            Text(
              player?['name'] ?? 'Spotify',
              style: headline,
              textAlign: TextAlign.center,
            ),
            small,
            Detail(
              !m.connected
                  ? 'Connect Spotify to control playback from your puck. Music stays on your selected Spotify device.'
                  : player == null
                  ? 'Open Spotify and start playing on a device.'
                  : '${player["artist"]} · ${player["device"]}',
              center: true,
            ),
            if (player != null) ...[
              gap,
              Wrap(
                alignment: WrapAlignment.center,
                spacing: 18,
                children: [
                  control('previous', CupertinoIcons.backward_end_fill),
                  if (player['playing'])
                    control('pause', CupertinoIcons.pause_fill)
                  else
                    control('play', CupertinoIcons.play_fill),
                  control('next', CupertinoIcons.forward_end_fill),
                ],
              ),
              Wrap(
                alignment: WrapAlignment.center,
                children: [
                  if (has('shuffle'))
                    TextButton.icon(
                      onPressed: () => send('shuffle', !player['shuffle']),
                      icon: const Icon(CupertinoIcons.shuffle),
                      label: Text(
                        player['shuffle'] ? 'Shuffle on' : 'Shuffle off',
                      ),
                    ),
                  if (has('repeat'))
                    TextButton.icon(
                      onPressed: () =>
                          send('repeat', switch (player['repeat']) {
                            'off' => 'context',
                            'context' => 'track',
                            _ => 'off',
                          }),
                      icon: const Icon(CupertinoIcons.repeat),
                      label: Text('Repeat ${player["repeat"]}'),
                    ),
                ],
              ),
              if (has('volume'))
                Wrap(
                  crossAxisAlignment: WrapCrossAlignment.center,
                  children: [
                    IconButton(
                      tooltip: 'Lower volume',
                      onPressed: () =>
                          send('volume', (player['volume'] - 5).clamp(0, 100)),
                      icon: const Icon(CupertinoIcons.volume_down),
                    ),
                    Text('Volume ${player["volume"]}%'),
                    IconButton(
                      tooltip: 'Raise volume',
                      onPressed: () =>
                          send('volume', (player['volume'] + 5).clamp(0, 100)),
                      icon: const Icon(CupertinoIcons.volume_up),
                    ),
                  ],
                ),
            ],
          ],
        ),
      ),
      if (m.error != null) Notice(m.error!, retry: m.poll),
      gap,
      if (!m.connected) ...[
        if (Music.client.isEmpty)
          const Notice('Spotify setup is missing from this build.'),
        ActionButton(
          'Connect Spotify',
          Music.client.isEmpty ? null : m.connect,
        ),
      ] else ...[
        ActionButton(
          'Browse playlists',
          () async => context.push(BrowserPage(m)),
        ),
        gap,
        Group([
          Entry('Refresh player', icon: CupertinoIcons.refresh, tap: m.poll),
          Entry('Reconnect Spotify', tap: () => context.run(m.connect)),
          Entry(
            'Disconnect Spotify',
            danger: true,
            tap: () => context.run(m.disconnect),
          ),
        ]),
      ],
    ]);
  }
}

class BrowserPage extends StatefulWidget {
  const BrowserPage(this.music, {this.playlist, super.key});
  final Music music;
  final Json? playlist;
  @override
  State<BrowserPage> createState() => _BrowserPageState();
}

class _BrowserPageState extends State<BrowserPage> {
  final items = <Json>[];
  int? offset = 0;
  String? error;
  bool pending = false;
  @override
  void initState() {
    super.initState();
    fetch();
  }

  Future<void> fetch() async {
    if (pending || offset == null) return;
    setState(() {
      pending = true;
      error = null;
    });
    try {
      final page = await widget.music.browse(
        playlist: widget.playlist?['uri'],
        offset: offset!,
      );
      items.addAll(rows(page['items']));
      offset = page['next'];
    } catch (e) {
      error = failure(e);
    } finally {
      if (mounted) setState(() => pending = false);
    }
  }

  @override
  Widget build(BuildContext context) => SheetPage(
    widget.playlist?['name'] ?? 'Playlists',
    [
      if (!pending && error == null && items.isEmpty)
        const Detail('Nothing to play here yet.'),
      if (items.isNotEmpty)
        Group([
          for (final item in items)
            Entry(
              item['name'],
              subtitle: !item['available']
                  ? 'Unavailable'
                  : widget.playlist == null
                  ? null
                  : item['artist'],
              icon: widget.playlist == null
                  ? CupertinoIcons.music_note_list
                  : CupertinoIcons.music_note,
              tap: !item['available']
                  ? null
                  : () async {
                      if (widget.playlist == null) {
                        context.push(BrowserPage(widget.music, playlist: item));
                        return;
                      }
                      if (await context.run(
                            () => widget.music.command({
                              'command': 'track',
                              'playlist': widget.playlist!['uri'],
                              'position': item['position'],
                            }),
                          ) &&
                          context.mounted) {
                        context.toast('Sent to Spotify');
                      }
                    },
            ),
        ]),
      gap,
      if (error != null)
        Notice(error!, retry: fetch)
      else if (pending)
        const Center(child: CircularProgressIndicator.adaptive())
      else if (offset != null)
        ActionButton('Load more', fetch),
    ],
  );
}
