import 'kit.dart';
import '../core/music.dart';

class MusicPage extends StatelessWidget {
  const MusicPage({super.key});
  @override
  Widget build(BuildContext context) {
    final m = context.app.music;
    final player = m.displayedPlayer;
    bool has(String cmd) => player?['controls'].contains(cmd) ?? false;
    Future<void> send(String cmd, [dynamic value]) async {
      await context.run(() => m.sendControl(cmd, value));
    }

    Widget control(String cmd, IconData icon) => IconButton(
      tooltip: cmd,
      iconSize: 34,
      onPressed: !m.sending && has(cmd) ? () => send(cmd) : null,
      icon: Icon(icon),
    );
    final playback = player?['playing'] == true ? 'pause' : 'play';
    final refresh = m.connected
        ? IconButton(
            tooltip: 'Refresh player',
            color: context.tint,
            onPressed: m.sending ? null : m.poll,
            icon: const Icon(CupertinoIcons.refresh),
          )
        : null;
    return SheetPage('Music', [
      Panel(
        feature: Feature.music,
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
                  ? 'Start playing in Spotify, then tap refresh.'
                  : [player['artist'], player['device']]
                        .whereType<String>()
                        .where((value) => value.isNotEmpty)
                        .join(' · '),
              center: true,
            ),
            if (player != null) ...[
              gap,
              Wrap(
                alignment: WrapAlignment.center,
                spacing: 18,
                crossAxisAlignment: WrapCrossAlignment.center,
                children: [
                  control('previous', CupertinoIcons.backward_end_fill),
                  IconButton.filled(
                    tooltip: playback,
                    iconSize: 30,
                    padding: const EdgeInsets.all(15),
                    onPressed: !m.sending && has(playback)
                        ? () => send(playback)
                        : null,
                    icon: Icon(
                      playback == 'pause'
                          ? CupertinoIcons.pause_fill
                          : CupertinoIcons.play_fill,
                    ),
                  ),
                  control('next', CupertinoIcons.forward_end_fill),
                ],
              ),
              Wrap(
                alignment: WrapAlignment.center,
                children: [
                  if (has('shuffle'))
                    TextButton.icon(
                      onPressed: m.sending
                          ? null
                          : () => send('shuffle', !player['shuffle']),
                      icon: const Icon(CupertinoIcons.shuffle),
                      label: Text(
                        player['shuffle'] ? 'Shuffle on' : 'Shuffle off',
                      ),
                    ),
                  if (has('repeat'))
                    TextButton.icon(
                      onPressed: m.sending
                          ? null
                          : () => send('repeat', switch (player['repeat']) {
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
                      onPressed: m.sending
                          ? null
                          : () => send(
                              'volume',
                              (player['volume'] - 5).clamp(0, 100),
                            ),
                      icon: const Icon(CupertinoIcons.volume_down),
                    ),
                    Text('Volume ${player["volume"]}%'),
                    IconButton(
                      tooltip: 'Raise volume',
                      onPressed: m.sending
                          ? null
                          : () => send(
                              'volume',
                              (player['volume'] + 5).clamp(0, 100),
                            ),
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
      ] else
        Center(
          child: TextButton(
            style: TextButton.styleFrom(
              foregroundColor: Theme.of(context).colorScheme.error,
            ),
            onPressed: m.sending ? null : () => context.run(m.disconnect),
            child: const Text('Disconnect Spotify'),
          ),
        ),
    ], action: refresh);
  }
}
