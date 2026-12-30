import 'dart:async';
import "dart:typed_data" show BytesBuilder;
import 'dart:convert';
import 'dart:io';
import 'package:crypto/crypto.dart';
import 'package:cryptography/cryptography.dart' show SecretKey;
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:klippy/core/link.dart';
import 'package:klippy/core/music.dart';
import 'package:klippy/main.dart';
import 'package:klippy/ui/kit.dart';
import 'package:klippy/ui/remote.dart';
import 'package:sqflite_common_ffi/sqflite_ffi.dart';

class FakeLink extends Link {
  int saved = 0, reads = 0;
  bool fail = true;
  final commands = <String>[];
  final game = utf8.encode(
    jsonEncode({
      'kind': 'oh_hell',
      'completed': 1000,
      'players': [
        {'id': 1, 'score': 12, 'name': 'Alex'},
      ],
      'hands': [
        {
          'entries': [
            {
              'player_id': 1,
              'points_earned': 12,
              'values': [2, 2],
            },
          ],
        },
      ],
    }),
  );
  Json get spec => {
    'id': 'first',
    'size': game.length,
    'sha': sha256.convert(game).toString(),
  };
  @override
  Future<void> connect(String id) async {}
  @override
  Future<void> close() async {}
  @override
  Future<List<Nearby>> scan() async => [(id: '123456', name: 'My puck')];
  @override
  Future<Json> call(String op, [Json args = const {}]) async {
    commands.add(op);
    if (op == 'read') {
      reads++;
      final offset = args['offset'];
      if (offset > 0 && fail) throw const Problem('Interrupted');
      return {
        'offset': offset,
        'data': base64Encode(
          offset == 0 ? game.sublist(0, 20) : game.sublist(offset),
        ),
      };
    }
    if (op == 'saved') saved++;
    if (op == 'result' && fail) throw const Problem('Lost result');
    if (op == 'hello') {
      return {
        'protocol': 1,
        'confirmed': true,
        'features': ['games', 'nfc'],
      };
    }
    if (op == 'status') {
      return {
        'games': [spec],
      };
    }
    return {};
  }
}

class FakePlayer extends Music {
  int calls = 0;
  @override
  Future<Json> command(Json request) async {
    calls++;
    return {'ok': true};
  }
}

class ConnectedPlayer extends FakePlayer {
  Completer<Json>? pending;
  @override
  Future<Json> command(Json request) {
    if (pending == null) return super.command(request);
    calls++;
    return pending!.future;
  }

  int polls = 0;
  @override
  bool get connected => true;
  @override
  Future<void> poll() async {
    polls++;
  }
}

class DeviceLink extends FakeLink {
  String? deny;
  int version = 1;
  bool confirmed = true;
  bool disconnected = false;
  int previousRevision = 5;
  int newRevision = 0;
  final packet = BytesBuilder();

  @override
  Future<List<Nearby>> scan() {
    if (deny != null) throw Problem(deny!);
    return super.scan();
  }

  @override
  Future<Json> call(String op, [Json args = const {}]) async {
    commands.add(op);
    if (op == 'hello') {
      return {
        'protocol': version,
        'confirmed': confirmed,
        'features': ['nfc'],
      };
    }
    if (op == 'status') {
      if (disconnected) throw const Problem('Wake your puck.');
      return {
        'applied': previousRevision,
        'presetId': previousRevision == 0 ? null : 'previous',
        'tagError': 'write',
        'tag': {
          'verified': true,
          'data': 'https://original.example',
          'name': 'Original',
        },
      };
    }
    if (op == 'begin') return {'offset': 0};
    if (op == 'write') {
      packet.add(base64Decode(args['data']));
      return {'offset': packet.length};
    }
    if (op == 'commit') {
      final data = packet.takeBytes();
      newRevision = jsonDecode(utf8.decode(data))['revision'];
      return {'sha': sha256.convert(data).toString(), 'applied': newRevision};
    }
    return {};
  }
}

class NoDb extends Fake implements Database {}

class PresetStore extends Store {
  PresetStore(SecretKey key) : super(NoDb(), key);

  Json? savedPresets;

  @override
  Future<void> put(String k, Json value) async {
    if (k == 'nfc') savedPresets = value;
  }
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  sqfliteFfiInit();
  databaseFactory = databaseFactoryFfi;
  final key = SecretKey(List.generate(32, (i) => i));
  for (final (description, paired, applied, expectedWrite) in [
    ('skips an empty list after offline deletion', true, 0, 0),
    ('syncs deletion of a previously applied list', true, 5, 6),
    ('keeps existing presets when pairing after offline deletion', false, 5, 0),
  ]) {
    test(description, () async {
      final dir = await Directory.systemTemp.createTemp();
      addTearDown(() => dir.delete(recursive: true));
      final store = await Store.open(
        path: '${dir.path}/presets.db',
        testKey: key,
      );
      addTearDown(store.db.close);
      if (paired) {
        await store.put('device', {
          'id': '123456',
          'owner': 'test-owner',
          'info': {
            'features': ['nfc'],
            'applied': applied,
            'presetId': applied == 0 ? null : 'previous',
          },
        });
      }
      // An older app recorded a revision even after the last preset was deleted.
      await store.put('nfc', {'id': 'deleted', 'revision': 6, 'presets': []});
      final link = DeviceLink()..previousRevision = applied;
      final phone = Companion(store, link);
      addTearDown(phone.dispose);
      await phone.load(start: false);
      expect(phone.presetsPending, expectedWrite > 0);

      await phone.connect(paired ? null : (id: '123456', name: 'My puck'));

      expect(phone.online, isTrue);
      expect(phone.presetsPending, isFalse);
      expect(link.newRevision, expectedWrite);
      expect(phone.active?['name'], 'Original');
    });
  }
  test(
    'permission denial, rejected owner, incompatible firmware, reconnect and forget',
    () async {
      final dir = await Directory.systemTemp.createTemp();
      final store = await Store.open(
        path: '${dir.path}/pairing.db',
        testKey: key,
      );
      final link = DeviceLink();
      final phone = Companion(store, link);
      for (final issue in [
        'Allow Bluetooth in Settings.',
        'Turn on Bluetooth.',
      ]) {
        link.deny = issue;
        await phone.scan();
        expect(phone.issue, issue);
        expect(phone.scanning, isFalse);
      }
      link.deny = null;
      await phone.scan();
      final puck = phone.nearby.single;
      link.confirmed = false;
      await phone.connect(puck);
      expect(phone.paired, isFalse);
      expect(await store.read('device'), isNull);
      final pending = await store.read('pairing');
      link.confirmed = true;
      link.version = 2;
      await phone.connect(puck);
      expect(phone.issue, contains('Incompatible'));
      expect(phone.paired, isFalse);
      link.version = 1;
      await phone.saveLinks([
        {'id': 'home', 'name': 'Home', 'data': 'https://private.example'},
      ]);
      await phone.connect(puck);
      expect(phone.device!['owner'], pending!['owner']);
      expect(phone.online, isTrue);
      expect(link.newRevision, 6);
      expect(phone.active!['data'], 'https://original.example');
      expect(phone.issue, contains('Tag write failed'));
      expect(phone.diagnostics, isNot(contains('example')));
      expect(phone.diagnostics, isNot(contains(pending['owner'])));
      link.disconnected = true;
      await phone.sync();
      expect(phone.online, isFalse);
      expect(phone.paired, isTrue);
      await phone.rename('My puck');
      link.disconnected = false;
      await phone.connect();
      expect(link.commands, contains('rename'));
      await phone.forget();
      expect(link.commands.last, 'release');
      expect(await store.read('device'), isNull);
      expect(await store.read('nfc'), isNotNull);
      await store.db.close();
      await dir.delete(recursive: true);
    },
  );
  test('invalid links and malformed audio are rejected', () {
    expect(tagBytes('https://example.com'), 19);
    for (final link in [
      'https://',
      'http://example.com',
      'https://user@example.com',
      'https://a b',
    ]) {
      expect(() => tagBytes(link), throwsA(isA<Problem>()));
    }
    expect(() => validateWav(Uint8List(123)), throwsA(isA<Problem>()));
  });
  test('framing rejects mismatched protocol and oversized messages', () async {
    final messages = Stream.fromIterable(
      utf8.encode('{"v":1,"id":"τ"}\n{"v":1}\n'),
    ).transform(FrameDecoder());
    expect(await messages.length, 2);
    await expectLater(
      Stream.fromIterable(utf8.encode('{"v":2}\n')).transform(FrameDecoder()),
      emitsError(isA<Problem>()),
    );
    await expectLater(
      Stream.fromIterable(List.filled(16390, 42)).transform(FrameDecoder()),
      emitsError(isA<FormatException>()),
    );
  });
  test('playlist positions include unsupported and missing tracks', () {
    final page = musicPage({
      'offset': 20,
      'items': [
        null,
        {
          'item': {'type': 'episode'},
        },
        {
          'item': {'uri': 'spotify:track:1', 'type': 'track'},
        },
      ],
      'next': 'page',
    }, 'playlist');
    expect(page['items'][0]['available'], false);
    expect(page['items'][1]['available'], false);
    expect(page['items'][2]['position'], 22);
    expect(page['next'], 23);
  });
  test(
    'restart resumes a game, deduplicates a skip, preserves tag and offline edits',
    () async {
      final dir = await Directory.systemTemp.createTemp();
      final path = '${dir.path}/test.db';
      final link = FakeLink(), music = FakePlayer();
      final first = Companion(
        await Store.open(path: path, testKey: key),
        link,
        playback: music,
      );
      const command = {'command': 'next', 'id': 'one'};
      await expectLater(first.relay(command), throwsA(isA<Problem>()));
      await expectLater(first.saveGame(link.spec), throwsA(isA<Problem>()));
      expect(link.saved, 0);
      final tag = {
        'name': 'Old',
        'data': 'https://old.example',
        'verified': true,
      };
      first.info = {'tag': tag};
      await first.saveLinks([
        {'id': '1', 'name': 'New', 'data': 'https://private.example'},
      ]);
      expect(first.active, tag);
      await first.store.db.close();
      expect(
        latin1.decode(await File(path).readAsBytes()),
        isNot(contains('private.example')),
      );
      link.fail = false;
      final other = Companion(
        await Store.open(path: path, testKey: key),
        link,
        playback: music,
      );
      await other.load(start: false);
      await other.relay(command);
      expect(music.calls, 1);
      expect(other.links.single['name'], 'New');
      await other.saveGame(link.spec);
      await other.saveGame(link.spec);
      expect(link.reads, 3);
      expect(link.saved, 2);
      expect(other.games.length, 1);
      await other.store.db.close();
      final last = Companion(await Store.open(path: path, testKey: key), link);
      await last.load(start: false);
      expect(last.games.single['players'][0]['score'], 12);
      await last.store.db.close();
      await dir.delete(recursive: true);
    },
  );
  testWidgets(
    'Music locks controls, rolls back failure and keeps accepted pause',
    (tester) async {
      final music = ConnectedPlayer()
        ..pending = Completer<Json>()
        ..player = {
          'playing': true,
          'controls': ['pause', 'play', 'next'],
        };
      final app = Companion(Store(NoDb(), key), FakeLink(), playback: music);
      await tester.pumpWidget(
        Scope(
          model: app,
          child: const MaterialApp(home: MusicPage()),
        ),
      );
      await tester.tap(find.byTooltip('pause'));
      await tester.pump();
      expect(find.byIcon(CupertinoIcons.play_fill), findsOneWidget);
      await tester.tap(find.byTooltip('next'));
      await tester.tap(find.byTooltip('play'));
      expect(music.calls, 1);
      music.pending!.completeError(const Problem('Playback failed'));
      await tester.pumpAndSettle();
      expect(find.byTooltip('pause'), findsOneWidget);
      music.pending = Completer<Json>();
      await tester.tap(find.byTooltip('pause'));
      music.pending!.complete({});
      await tester.pumpAndSettle();
      expect(music.calls, 2);
      expect(music.sending, isFalse);
      expect(find.byTooltip('play'), findsOneWidget);
    },
  );
  testWidgets('connected Music page refreshes from the header', (tester) async {
    final music = ConnectedPlayer()
      ..player = {
        'name': 'Song',
        'artist': 'Artist',
        'playing': true,
        'controls': ['pause'],
      };
    final app = Companion(Store(NoDb(), key), FakeLink(), playback: music);
    await tester.pumpWidget(
      Scope(
        model: app,
        child: const MaterialApp(home: MusicPage()),
      ),
    );
    expect(find.text('Browse playlists'), findsNothing);
    expect(find.text('Reconnect Spotify'), findsNothing);
    expect(find.text('Disconnect Spotify'), findsOneWidget);
    expect(find.text('Artist'), findsOneWidget);
    final refresh = find.descendant(
      of: find.byType(AppBar),
      matching: find.byTooltip('Refresh player'),
    );
    await tester.tap(refresh);
    expect(music.polls, 1);
    await tester.tap(find.byTooltip('pause'));
    expect(music.calls, 1);
  });

  void expectPageBackground(WidgetTester tester, Color expected) {
    final page = find.byType(Scaffold);
    final theme = Theme.of(tester.element(page));
    expect(
      tester.widget<Scaffold>(page).backgroundColor ??
          theme.scaffoldBackgroundColor,
      expected,
    );
  }

  testWidgets('Setup recovers from denied Bluetooth and shows nearby pucks', (
    tester,
  ) async {
    tester.view.devicePixelRatio = 1;
    tester.view.physicalSize = const Size(320, 600);
    tester.platformDispatcher.textScaleFactorTestValue = 1.6;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);
    addTearDown(tester.platformDispatcher.clearTextScaleFactorTestValue);
    final link = DeviceLink()..deny = 'Turn on Bluetooth.';
    await tester.pumpWidget(Klippy(Companion(PresetStore(key), link)));
    Future<void> tap(String text) async {
      final target = find.text(text);
      await tester.ensureVisible(target);
      await tester.pumpAndSettle();
      await tester.tap(target);
      await tester.pumpAndSettle();
    }

    await tap('Pair your puck');
    expect(find.text('Wake your puck'), findsOneWidget);
    await tap('Find my puck');
    expect(find.text('Turn on Bluetooth.'), findsOneWidget);
    link.deny = null;
    await tap('Find my puck');
    expect(find.text('Turn on Bluetooth.'), findsNothing);
    expect(find.text('Choose your puck'), findsOneWidget);
    expect(find.text('ID ending in 23456'), findsOneWidget);
    await tap('Scan again');
    expect(find.text('Set up later'), findsNothing);
    await tester.pageBack();
    await tester.pumpAndSettle();
    expect(find.text('Pair your puck'), findsOneWidget);
  });

  testWidgets('Settings changes appearance and opens support at large text', (
    tester,
  ) async {
    tester.view.devicePixelRatio = 1;
    tester.view.physicalSize = const Size(390, 844);
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);
    final app = Companion(PresetStore(key), FakeLink());
    await tester.pumpWidget(Klippy(app));
    await tester.tap(find.byTooltip('Settings'));
    await tester.pumpAndSettle();
    expect(find.text('Not paired'), findsOneWidget);
    for (final mode in ThemeMode.values) {
      await tester.tap(
        find.text(switch (mode) {
          ThemeMode.system => 'Match phone',
          ThemeMode.light => 'Light',
          ThemeMode.dark => 'Dark',
        }),
      );
      await tester.pumpAndSettle();
      expect(app.theme, mode);
      if (mode != ThemeMode.system) {
        expectPageBackground(
          tester,
          mode == ThemeMode.dark ? Colors.black : Colors.white,
        );
      }
      expect(find.byIcon(CupertinoIcons.checkmark), findsOneWidget);
    }
    tester.view.physicalSize = const Size(320, 600);
    tester.platformDispatcher.textScaleFactorTestValue = 1.8;
    addTearDown(tester.platformDispatcher.clearTextScaleFactorTestValue);
    await tester.pumpAndSettle();
    await tester.scrollUntilVisible(
      find.text('Help and privacy').hitTestable(),
      200,
    );
    await tester.pumpAndSettle();
    await tester.tap(find.text('Help and privacy'));
    await tester.pumpAndSettle();
    expect(find.text('Can’t find your puck?'), findsOneWidget);
  });

  for (final theme in ['light', 'dark']) {
    testWidgets('$theme home and routes have touch haptics, no bottom tabs', (
      tester,
    ) async {
      tester.view.devicePixelRatio = 1;
      tester.view.physicalSize = const Size(390, 844);
      addTearDown(tester.view.resetPhysicalSize);
      addTearDown(tester.view.resetDevicePixelRatio);
      int touches = 0;
      tester.binding.defaultBinaryMessenger.setMockMethodCallHandler(
        SystemChannels.platform,
        (call) async {
          if (call.method == 'HapticFeedback.vibrate') touches++;
          return null;
        },
      );
      final a = Companion(Store(NoDb(), key), FakeLink())
        ..prefs = {'theme': theme};
      await tester.pumpWidget(Klippy(a));
      await tester.pumpAndSettle();
      expect(find.byType(NavigationBar), findsNothing);

      final background = theme == 'dark' ? Colors.black : Colors.white;
      expectPageBackground(tester, background);
      final games = tester.getTopLeft(find.text('Games'));
      final nfc = tester.getTopLeft(find.text('NFC'));
      final music = tester.getTopLeft(find.text('Music'));
      final voice = tester.getTopLeft(find.text('Voice'));
      expect(nfc.dx, greaterThan(games.dx));
      expect(nfc.dy, games.dy);
      expect(music.dx, games.dx);
      expect(music.dy, greaterThan(games.dy));
      expect(voice, Offset(nfc.dx, music.dy));
      expect(find.text('Voice').hitTestable(), findsOneWidget);

      for (final entry in {
        'Pair your puck': 'Find my puck',
        'Games': 'Your first game',
        'NFC': 'Saved Presets',
        'Music': 'Connect Spotify',
        'Voice': 'Voice notes',
      }.entries) {
        await tester.ensureVisible(find.text(entry.key));
        final before = touches;
        await tester.tap(find.text(entry.key));
        await tester.pumpAndSettle();
        expect(touches, before + 1);
        expectPageBackground(tester, background);
        expect(find.text(entry.value), findsOneWidget);
        if (entry.key == 'NFC') {
          final create = tester.widget<FloatingActionButton>(
            find.widgetWithIcon(FloatingActionButton, Icons.add_rounded),
          );
          final icon = create.foregroundColor!.computeLuminance();
          final fill = create.backgroundColor!.computeLuminance();
          final lighter = icon > fill ? icon : fill;
          final darker = icon > fill ? fill : icon;
          expect((lighter + .05) / (darker + .05), greaterThanOrEqualTo(6));
        }
        Navigator.pop(tester.element(find.text(entry.value)));
        await tester.pumpAndSettle();
      }
      tester.view.physicalSize = const Size(320, 600);
      tester.platformDispatcher.textScaleFactorTestValue = 1.8;
      addTearDown(tester.platformDispatcher.clearTextScaleFactorTestValue);
      await tester.pumpAndSettle();
      expect(tester.takeException(), isNull);
    });
  }

  testWidgets(
    'preset menu opens a prefilled edit sheet after reordering',
    (tester) async {
      final app = Companion(PresetStore(key), FakeLink())
        ..nfc = {
          'presets': [
            {'id': 'first', 'name': 'First', 'data': 'https://first.example'},
            {
              'id': 'second',
              'name': 'Second',
              'data': 'https://second.example',
            },
          ],
        };
      await tester.pumpWidget(Klippy(app));
      await tester.ensureVisible(find.text('NFC'));
      await tester.tap(find.text('NFC'));
      await tester.pumpAndSettle();

      final manage = find.byTooltip('Manage First');
      await tester.tap(manage);
      await tester.pumpAndSettle();
      expect(find.text('Move up'), findsNothing);
      await tester.tap(find.text('Move down'));
      await tester.pumpAndSettle();
      expect(app.links.map((preset) => preset['id']), ['second', 'first']);

      await tester.tap(manage);
      await tester.pumpAndSettle();
      expect(find.text('Move up'), findsOneWidget);
      expect(find.text('Move down'), findsNothing);
      await tester.tap(find.text('Edit'));
      await tester.pumpAndSettle();
      expect(find.text('Edit preset'), findsOneWidget);
      expect(find.byType(BottomSheet), findsOneWidget);
      expect(find.text('Saved Presets'), findsOneWidget);
      expect(
        find.widgetWithText(TextFormField, 'https://first.example'),
        findsOneWidget,
      );
      await tester.enterText(
        find.widgetWithText(TextFormField, 'First'),
        'Updated preset',
      );
      await tester.pumpAndSettle();
      await tester.tap(find.text('Save preset'));
      await tester.pumpAndSettle();
      expect(find.byType(BottomSheet), findsNothing);
      expect(app.links.map((preset) => preset['id']), ['second', 'first']);
      expect(app.links.last['name'], 'Updated preset');

      await tester.tap(find.text('Updated preset'));
      await tester.pumpAndSettle();
      expect(find.byType(BottomSheet), findsOneWidget);
      expect(find.text('Edit preset'), findsOneWidget);
    },
    variant: TargetPlatformVariant.only(TargetPlatform.macOS),
  );

  testWidgets(
    'create preset opens a dismissible sheet and saves in place',
    (tester) async {
      tester.view.devicePixelRatio = 1;
      tester.view.physicalSize = const Size(390, 844);
      tester.view.padding = const FakeViewPadding(bottom: 34);
      tester.view.viewPadding = const FakeViewPadding(bottom: 34);
      tester.view.viewPadding = const FakeViewPadding(bottom: 34);
      addTearDown(tester.view.resetDevicePixelRatio);
      addTearDown(tester.view.resetPhysicalSize);
      addTearDown(tester.view.resetPadding);
      addTearDown(tester.view.resetViewPadding);
      addTearDown(tester.view.resetViewPadding);

      final store = PresetStore(key);
      final app = Companion(store, FakeLink())..info = {'tagBytes': 40};
      await tester.pumpWidget(Klippy(app));
      await tester.ensureVisible(find.text('NFC'));
      await tester.tap(find.text('NFC'));
      await tester.pumpAndSettle();

      final empty = find.text('No presets yet');
      final waiting = find.text('Saved on this phone. Waiting to sync.');
      final create = find.byTooltip('Create preset');
      expect(empty, findsOneWidget);
      expect(tester.getCenter(empty).dx, 195);
      expect(tester.getCenter(empty).dy, inInclusiveRange(337, 507));
      final button = tester.getRect(create);
      expect(button.center.dx, greaterThan(292));
      expect(button.center.dy, greaterThan(633));
      expect(button.bottom, lessThanOrEqualTo(810));
      await tester.tap(create);
      await tester.pumpAndSettle();
      expect(find.byType(BottomSheet), findsOneWidget);
      expect(find.text('Saved Presets'), findsOneWidget);
      await tester.tapAt(const Offset(20, 100));
      await tester.pumpAndSettle();
      expect(find.byType(BottomSheet), findsNothing);
      expect(store.savedPresets, isNull);

      await tester.tap(create);
      await tester.pumpAndSettle();
      final save = find.widgetWithText(FilledButton, 'Save preset');
      expect(tester.widget<FilledButton>(save).onPressed, isNull);
      expect(find.textContaining('Enter a full'), findsNothing);
      final fields = find.byType(TextFormField);
      await tester.enterText(fields.first, 'Portfolio');
      await tester.enterText(fields.last, 'example.com');
      await tester.pumpAndSettle();
      expect(tester.widget<FilledButton>(save).onPressed, isNull);
      expect(find.textContaining('Enter a full'), findsNothing);
      expect(find.text('Good length'), findsNothing);
      expect(find.text('Too long'), findsNothing);
      await tester.enterText(
        fields.last,
        'https://portfolio.example/this-link-is-too-long-for-the-puck',
      );
      await tester.pumpAndSettle();
      expect(find.text('Too long'), findsOneWidget);
      expect(tester.widget<FilledButton>(save).onPressed, isNull);
      await tester.enterText(fields.last, 'https://portfolio.example');
      await tester.pumpAndSettle();
      expect(find.text('Good length'), findsOneWidget);
      expect(find.text('Too long'), findsNothing);
      expect(find.textContaining('bytes'), findsNothing);
      await tester.tap(save);
      await tester.pumpAndSettle();
      expect(find.byType(BottomSheet), findsNothing);
      expect(empty, findsNothing);
      expect(find.text('Portfolio'), findsOneWidget);
      expect(find.text('https://portfolio.example'), findsOneWidget);
      expect(waiting, findsOneWidget);
      expect(create.hitTestable(), findsOneWidget);
      expect(
        rows(store.savedPresets?['presets']).single['data'],
        'https://portfolio.example',
      );

      await tester.tap(find.byTooltip('Manage Portfolio'));
      await tester.pumpAndSettle();
      await tester.tap(find.text('Delete'));
      await tester.pumpAndSettle();
      await tester.tap(find.text('Delete'));
      await tester.pumpAndSettle();
      expect(empty, findsOneWidget);
      expect(waiting, findsNothing);
      expect(create.hitTestable(), findsOneWidget);
    },
    variant: TargetPlatformVariant.only(TargetPlatform.macOS),
  );

  testWidgets(
    'mobile preset editing and deletion use native dialogs',
    (tester) async {
      final messenger = tester.binding.defaultBinaryMessenger;
      MethodCall? showCall, confirmCall;
      var confirmed = false;
      messenger.setMockMethodCallHandler(
        const MethodChannel('com.kazoom.klippy/preset_sheet'),
        (call) async {
          showCall = call;
          return true;
        },
      );
      messenger.setMockMethodCallHandler(
        const MethodChannel('com.kazoom.klippy/dialogs'),
        (call) async {
          confirmCall = call;
          return confirmed;
        },
      );
      final app = Companion(PresetStore(key), FakeLink())
        ..prefs = {'theme': 'dark'}
        ..nfc = {
          'presets': [
            {
              'id': 'portfolio',
              'name': 'Portfolio',
              'data': 'https://portfolio.example',
            },
          ],
        };
      await tester.pumpWidget(Klippy(app));
      await tester.ensureVisible(find.text('NFC'));
      await tester.tap(find.text('NFC'));
      await tester.pumpAndSettle();

      await tester.tap(find.text('Portfolio'));
      await tester.pumpAndSettle();
      expect(showCall?.method, 'show');
      expect(showCall?.arguments, {
        'title': 'Edit preset',
        'name': 'Portfolio',
        'url': 'https://portfolio.example',
        'dark': true,
      });
      expect(find.byType(BottomSheet), findsNothing);

      Future<void> deletePreset() async {
        await tester.tap(find.byTooltip('Manage Portfolio'));
        await tester.pumpAndSettle();
        await tester.tap(find.text('Delete'));
        await tester.pumpAndSettle();
      }

      await deletePreset();
      expect(confirmCall?.method, 'confirm');
      expect(
        confirmCall?.arguments,
        containsPair('title', 'Delete Portfolio?'),
      );
      expect(confirmCall?.arguments, containsPair('destructive', true));
      expect(find.byType(AlertDialog), findsNothing);
      expect(app.links, hasLength(1));

      confirmed = true;
      await deletePreset();
      expect(app.links, isEmpty);
    },
    variant: TargetPlatformVariant({
      TargetPlatform.iOS,
      TargetPlatform.android,
    }),
  );

  testWidgets(
    'mobile prompts preserve password whitespace',
    (tester) async {
      MethodCall? promptCall;
      tester.binding.defaultBinaryMessenger.setMockMethodCallHandler(
        const MethodChannel('com.kazoom.klippy/dialogs'),
        (call) async {
          promptCall = call;
          return ' value ';
        },
      );
      String? answer;
      await tester.pumpWidget(
        MaterialApp(
          home: Builder(
            builder: (context) => Column(
              children: [
                TextButton(
                  onPressed: () async => answer = await prompt(
                    context,
                    'Name',
                    initial: 'Old name',
                  ),
                  child: const Text('Name'),
                ),
                TextButton(
                  onPressed: () async =>
                      answer = await prompt(context, 'Password', secret: true),
                  child: const Text('Password'),
                ),
              ],
            ),
          ),
        ),
      );

      await tester.tap(find.text('Name'));
      await tester.pumpAndSettle();
      expect(promptCall?.method, 'prompt');
      expect(promptCall?.arguments, containsPair('initial', 'Old name'));
      expect(answer, 'value');

      await tester.tap(find.text('Password'));
      await tester.pumpAndSettle();
      expect(promptCall?.arguments, containsPair('secret', true));
      expect(answer, ' value ');
      expect(find.byType(AlertDialog), findsNothing);
    },
    variant: TargetPlatformVariant({
      TargetPlatform.iOS,
      TargetPlatform.android,
    }),
  );
}
