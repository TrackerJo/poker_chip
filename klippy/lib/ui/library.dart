import 'package:flutter/services.dart';
import 'package:intl/intl.dart';
import 'kit.dart';
import 'preset_menu.dart';

List<Json> standings(Json game) =>
    [...rows(game['players'])]
      ..sort((a, b) => b['score'].compareTo(a['score']));
String result(Json game) {
  final scores = standings(game);
  final first = scores.first;
  final tie = scores.where((p) => p['score'] == first['score']).length > 1;
  return tie
      ? 'Tied at ${first["score"]}'
      : '${first["name"]} won with ${first["score"]}';
}

String date(Json g) => DateFormat.yMMMd().add_jm().format(
  DateTime.fromMillisecondsSinceEpoch(g['completed']),
);

class GamesPage extends StatelessWidget {
  const GamesPage({super.key});
  @override
  Widget build(BuildContext context) {
    final a = context.app;
    return SheetPage('Games', [
      if (a.games.isEmpty)
        const Panel(
          feature: Feature.games,
          Column(
            children: [
              BadgeIcon(Feature.games),
              gap,
              Text('Your first game', style: headline),
              small,
              Detail(
                'Finish a game on your puck. The next time you connect, the results will appear here.',
                center: true,
              ),
            ],
          ),
        )
      else ...[
        const Detail('Saved on this phone'),
        gap,
        Group([
          for (final game in a.games)
            Entry(
              gameNames[game['kind']]!,
              lead: const BadgeIcon(Feature.games, size: 40),
              subtitle: '${date(game)}\n${result(game)}',
              tap: () => context.push(GamePage(game)),
            ),
        ]),
      ],
      if (a.online) ...[
        gap,
        ActionButton('Sync games', a.busy ? null : a.sync, secondary: true),
      ],
      if (a.issue != null) Notice(a.issue!),
    ]);
  }
}

class GamePage extends StatelessWidget {
  const GamePage(this.game, {super.key});
  final Json game;
  @override
  Widget build(BuildContext context) {
    final players = standings(game);
    final names = {for (final p in players) p['id']: p['name']};
    final fields = switch (game['kind']) {
      'oh_hell' => ['Bid', 'Tricks'],
      'pinochle' => ['Bid', 'Points', 'Winner'],
      _ => ['Score'],
    };
    return SheetPage(gameNames[game['kind']]!, [
      Panel(
        feature: Feature.games,
        Column(
          children: [
            const BadgeIcon(Feature.games),
            gap,
            Text(result(game), textAlign: TextAlign.center, style: headline),
            small,
            Detail(date(game)),
          ],
        ),
      ),
      const Section('Final standings'),
      Group([
        for (final p in players)
          Entry(
            p['name'],
            lead: CircleAvatar(
              radius: 17,
              child: Text(
                '${1 + players.indexWhere((other) => other["score"] == p["score"])}',
              ),
            ),
            end: Text('${p["score"]}', style: headline),
          ),
      ]),
      if (rows(game['hands']).isNotEmpty)
        for (final (index, hand) in rows(game['hands']).indexed) ...[
          Section('Hand ${index + 1}'),
          Group([
            for (final e in rows(hand['entries']))
              Entry(
                names[e['player_id']] ?? 'Player ${e["player_id"]}',
                subtitle: [
                  for (final (i, v) in (e['values'] as List).indexed)
                    '${i < fields.length ? fields[i] : "Field"} $v',
                ].join('  ·  '),
                end: Text(
                  '${e["points_earned"]} pts',
                  style: const TextStyle(fontWeight: FontWeight.bold),
                ),
              ),
          ]),
        ],
    ]);
  }
}

class _PresetTile extends StatelessWidget {
  const _PresetTile({
    required super.key,
    required this.name,
    required this.url,
    required this.verified,
    required this.onEdit,
    required this.menu,
  });

  final String name, url;
  final bool verified;
  final VoidCallback onEdit;
  final PresetMenu menu;

  @override
  Widget build(BuildContext context) {
    final blue = Feature.nfc.color.resolveFrom(context);
    return Panel(
      Padding(
        padding: const EdgeInsets.fromLTRB(16, 16, 8, 16),
        child: Row(
          children: [
            DecoratedBox(
              decoration: BoxDecoration(color: blue, shape: BoxShape.circle),
              child: SizedBox.square(
                dimension: 44,
                child: Icon(
                  verified
                      ? CupertinoIcons.checkmark_seal_fill
                      : CupertinoIcons.link,
                  size: 24,
                  color: Colors.white,
                  semanticLabel: verified ? 'Verified on tag' : null,
                ),
              ),
            ),
            const SizedBox(width: 14),
            Expanded(
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: [
                  Text(
                    name,
                    style: const TextStyle(
                      fontSize: 18,
                      fontWeight: FontWeight.w600,
                      letterSpacing: -.3,
                    ),
                  ),
                  const SizedBox(height: 3),
                  Text(
                    url,
                    style: TextStyle(
                      fontSize: 14,
                      color: context.muted,
                      letterSpacing: 0,
                    ),
                  ),
                ],
              ),
            ),
            const SizedBox(width: 6),
            menu,
          ],
        ),
      ),
      feature: Feature.nfc,
      padding: 0,
      tap: onEdit,
    );
  }
}

class LinksPage extends StatefulWidget {
  const LinksPage({super.key});

  @override
  State<LinksPage> createState() => _LinksPageState();
}

class _LinksPageState extends State<LinksPage> {
  bool _presetSheetOpen = false;

  Future<void> _openPreset({Json? preset}) async {
    if (_presetSheetOpen) return;
    setState(() => _presetSheetOpen = true);
    await context.run(() => _showPreset(context, preset: preset));
    if (mounted) setState(() => _presetSheetOpen = false);
  }

  @override
  Widget build(BuildContext context) {
    final a = context.app;
    final theme = Theme.of(context);
    final links = a.links;
    final active = a.active;
    final pending = a.presetsPending;
    Future<void> move(String id, int shift) async {
      final next = [...a.links];
      final index = next.indexWhere((preset) => preset['id'] == id);
      final target = index + shift;
      if (index < 0 || target < 0 || target >= next.length) return;
      final item = next.removeAt(index);
      next.insert(target, item);
      await context.run(() => a.saveLinks(next));
    }

    final content = <Widget>[
      for (final (i, p) in links.indexed) ...[
        if (i > 0) const SizedBox(height: 12),
        _PresetTile(
          key: ValueKey(p['id']),
          name: p['name'],
          url: p['data'],
          verified: p['id'] == active?['id'] && p['data'] == active?['data'],
          onEdit: () => _openPreset(preset: p),
          menu: PresetMenu(
            label: 'Manage ${p["name"]}',
            canMoveUp: i > 0,
            canMoveDown: i < links.length - 1,
            onSelected: (action) async {
              switch (action) {
                case PresetAction.edit:
                  await _openPreset(preset: p);
                case PresetAction.moveUp:
                  await move(p['id'], -1);
                case PresetAction.moveDown:
                  await move(p['id'], 1);
                case PresetAction.delete:
                  if (await confirm(
                        context,
                        'Delete ${p["name"]}?',
                        'The saved preset will be removed. A link already on the tag stays there until another write.',
                        'Delete',
                        destructive: true,
                      ) &&
                      context.mounted) {
                    await context.run(
                      () => a.saveLinks([...a.links]..remove(p)),
                    );
                  }
              }
            },
          ),
        ),
      ],
      if (active != null) ...[
        if (links.isNotEmpty) gap,
        Panel(
          feature: Feature.nfc,
          Column(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Detail(a.online ? 'On the tag' : 'Last verified tag'),
              small,
              Text(
                active['name'],
                style: Theme.of(context).textTheme.titleMedium,
              ),
              SelectableText(active['data']),
            ],
          ),
        ),
      ],
      if (pending) ...[
        if (links.isNotEmpty || active != null) gap,
        Padding(
          padding: const EdgeInsets.symmetric(horizontal: 6),
          child: Row(
            children: [
              Icon(CupertinoIcons.clock, size: 16, color: context.muted),
              const SizedBox(width: 7),
              Expanded(
                child: Text(
                  'Saved on this phone. Waiting to sync.',
                  style: TextStyle(
                    fontSize: 13,
                    color: context.muted,
                    letterSpacing: 0,
                  ),
                ),
              ),
            ],
          ),
        ),
      ],
      if (a.issue != null) Notice(a.issue!),
      if (a.paired && (pending || a.issue != null)) ...[
        gap,
        ActionButton(
          'Retry sync',
          a.busy
              ? null
              : a.online
              ? a.sync
              : a.connect,
          secondary: true,
        ),
      ],
    ];

    return Scaffold(
      appBar: AppBar(title: const Text('Saved Presets'), centerTitle: true),
      floatingActionButton: FloatingActionButton(
        tooltip: 'Create preset',
        backgroundColor: context.dark
            ? theme.colorScheme.primary
            : context.tint,
        foregroundColor: context.dark ? const Color(0xff08233c) : Colors.white,
        onPressed: _presetSheetOpen ? null : _openPreset,
        child: const Icon(Icons.add_rounded, size: 30),
      ),
      body: SafeArea(
        top: false,
        child: Center(
          child: ConstrainedBox(
            constraints: const BoxConstraints(maxWidth: 620),
            child: CustomScrollView(
              slivers: [
                if (content.isNotEmpty)
                  SliverPadding(
                    padding: EdgeInsets.fromLTRB(
                      20,
                      14,
                      20,
                      links.isEmpty ? 0 : 88,
                    ),
                    sliver: SliverList.list(children: content),
                  ),
                if (links.isEmpty)
                  SliverFillRemaining(
                    hasScrollBody: false,
                    child: Padding(
                      padding: const EdgeInsets.fromLTRB(18, 14, 18, 88),
                      child: Center(
                        child: Column(
                          mainAxisSize: MainAxisSize.min,
                          children: [
                            const BadgeIcon(Feature.nfc),
                            gap,
                            const Text(
                              'No presets yet',
                              style: headline,
                              textAlign: TextAlign.center,
                            ),
                            small,
                            const Detail(
                              'Tap the + button to create a preset.',
                              center: true,
                            ),
                          ],
                        ),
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

const _presetSheet = MethodChannel('com.kazoom.klippy/preset_sheet');

Future<void> _showPreset(BuildContext context, {Json? preset}) async {
  final title = preset == null ? 'New preset' : 'Edit preset';
  if (usesNativeDialogs(context)) {
    final app = context.app;
    _presetSheet.setMethodCallHandler((call) async {
      final name = call.arguments['name'] as String;
      final url = call.arguments['url'] as String;
      final draft = _checkPreset(app, name, url);
      switch (call.method) {
        case 'validate':
          return {'ready': draft.ready, 'detail': draft.detail};
        case 'save':
          if (!draft.ready) return 'Enter a name and an HTTPS link that fits.';
          try {
            await _savePreset(app, name, url, preset: preset);
            return null;
          } catch (e) {
            return failure(e);
          }
        default:
          throw MissingPluginException();
      }
    });
    try {
      await _presetSheet.invokeMethod<bool>('show', {
        'dark': context.dark,
        'title': title,
        if (preset != null) ...{'name': preset['name'], 'url': preset['data']},
      });
    } finally {
      _presetSheet.setMethodCallHandler(null);
    }
    return;
  }
  await showModalBottomSheet<void>(
    context: context,
    isScrollControlled: true,
    useSafeArea: true,
    showDragHandle: true,
    backgroundColor: Theme.of(context).scaffoldBackgroundColor,
    builder: (_) => _PresetForm(title: title, preset: preset),
  );
}

({bool ready, String? detail}) _checkPreset(
  Companion app,
  String name,
  String url,
) {
  int? size;
  try {
    size = tagBytes(url.trim());
  } on Problem catch (_) {}
  final fits = size != null && size <= app.limit;
  return (
    ready: fits && name.trim().isNotEmpty && name.characters.length <= 48,
    detail: size == null ? null : (fits ? 'Good length' : 'Too long'),
  );
}

Future<void> _savePreset(
  Companion app,
  String name,
  String url, {
  Json? preset,
}) async {
  final next = [...app.links];
  final item = {
    'id': preset?['id'] ?? newId(),
    'name': name.trim(),
    'data': Uri.parse(url.trim()).toString(),
  };
  if (preset == null) {
    next.add(item);
  } else {
    final index = next.indexWhere((p) => p['id'] == item['id']);
    if (index < 0) throw const Problem('This preset was deleted.');
    next[index] = item;
  }
  await app.saveLinks(next);
}

class _PresetForm extends StatefulWidget {
  const _PresetForm({required this.title, required this.preset});
  final String title;
  final Json? preset;
  @override
  State<_PresetForm> createState() => _PresetFormState();
}

class _PresetFormState extends State<_PresetForm> {
  late String name = widget.preset?['name'] ?? '',
      url = widget.preset?['data'] ?? 'https://';
  @override
  Widget build(BuildContext context) {
    final a = context.app;
    final draft = _checkPreset(a, name, url);
    final fields = [
      TextFormField(
        initialValue: name,
        textCapitalization: TextCapitalization.sentences,
        maxLength: 48,
        decoration: const InputDecoration(
          labelText: 'Name',
          hintText: 'Portfolio',
        ),
        onChanged: (v) => setState(() => name = v),
      ),
      small,
      TextFormField(
        initialValue: url,
        keyboardType: TextInputType.url,
        autocorrect: false,
        enableSuggestions: false,
        maxLines: 3,
        minLines: 1,
        decoration: const InputDecoration(labelText: 'Link'),
        onChanged: (v) => setState(() => url = v),
      ),
      if (draft.detail case final detail?) ...[gap, Detail(detail)],
      gap,
      ActionButton(
        'Save preset',
        !draft.ready
            ? null
            : () async {
                await _savePreset(a, name, url, preset: widget.preset);
                if (context.mounted &&
                    ModalRoute.of(context)?.isCurrent == true) {
                  Navigator.pop(context);
                }
              },
      ),
    ];
    return Padding(
      padding: EdgeInsets.only(bottom: MediaQuery.viewInsetsOf(context).bottom),
      child: SafeArea(
        top: false,
        child: ListView(
          shrinkWrap: true,
          padding: const EdgeInsets.fromLTRB(18, 0, 18, 18),
          children: [
            Text(widget.title, style: headline),
            gap,
            ...fields,
          ],
        ),
      ),
    );
  }
}
