import 'dart:async';
import 'dart:convert';
import 'dart:io';
import 'package:cryptography/cryptography.dart' show SecretKey;
import 'package:flutter_secure_storage/flutter_secure_storage.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:http/http.dart' as http;
import 'package:http/testing.dart';
import 'package:klippy/core/companion.dart';
import 'package:klippy/core/loopback.dart';
import 'package:klippy/core/store.dart';
import 'package:sqflite_common_ffi/sqflite_ffi.dart';

class DropResult extends Loopback {
  DropResult({required super.port});
  String? skip;
  bool dropped = false;
  int pendingCount = 0;
  @override
  Future<Json> call(String op, [Json args = const {}]) async {
    if (op == 'pending') pendingCount++;
    if (op == 'result' && args['id'] == skip && !dropped) {
      dropped = true;
      await close();
      onDrop?.call();
      throw const Problem('Lost the result after playback');
    }
    final message = await super.call(op, args);
    if (op == 'status') {
      for (final command in rows(message['commands'])) {
        if (command['command'] == 'next') skip = command['id'];
      }
    }
    return message;
  }
}

final root = Directory.current.parent.path;
Future<int> startAdapter(Directory temp) async {
  final process = await Process.start('python3', [
    '$root/tools/klippy_puck.py',
    '--port',
    '0',
    '--approve',
  ], workingDirectory: temp.path);
  addTearDown(() async {
    process.kill();
    await process.exitCode;
  });
  final first = await process.stdout
      .transform(utf8.decoder)
      .transform(const LineSplitter())
      .first
      .timeout(const Duration(seconds: 5));

  return int.parse(first.split(' ').last);
}

class DropSave extends Loopback {
  DropSave({required super.port});
  String? dropped;
  final reads = <String>[];
  @override
  Future<Json> call(String op, [Json args = const {}]) async {
    if (op == 'saved' && dropped == null) {
      dropped = args['id'];
      await close();
      onDrop?.call();
      throw const Problem('Lost the save acknowledgment');
    }
    final result = await super.call(op, args);
    if (op == 'read' && args['offset'] == 0) reads.add(args['id']);
    return result;
  }
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  sqfliteFfiInit();
  databaseFactory = databaseFactoryFfi;
  test(
    'Offline C archives and verified NFC survive interrupted sync and restart',
    () async {
      final temp = await Directory.systemTemp.createTemp('klippy-offline-');
      addTearDown(() => temp.delete(recursive: true));
      final key = SecretKey(List.generate(32, (i) => i));
      Future<void> puck(String action, {bool reject = false}) async {
        final result = await Process.run(
          '$root/build/companion_test',
          [action],
          environment: {
            'KLIPPY_TEST_DIR': temp.path,
            if (reject) 'KLIPPY_FAIL_WRITE': '1',
          },
        );
        expect(result.exitCode, 0, reason: result.stderr.toString());
      }

      await puck('archive');
      final archive = Directory('${temp.path}/finished-games');
      final originals = {
        for (final file in archive.listSync().whereType<File>())
          file.uri.pathSegments.last.split('.').first:
              jsonDecode(await file.readAsString())['game'] as Json,
      };
      expect(
        originals.values.map((g) => g['kind']),
        unorderedEquals(gameNames.keys),
      );
      final link = DropSave(port: await startAdapter(temp));
      addTearDown(link.close);
      Future<Companion> open() async {
        final phone = Companion(
          await Store.open(path: '${temp.path}/phone.db', testKey: key),
          link,
        );
        await phone.load(start: false);
        return phone;
      }

      var phone = await open();
      const home = {
        'id': 'home',
        'name': 'Home',
        'data': 'https://example.com',
      };
      await phone.saveLinks([home]);
      await phone.connect((await link.scan()).single);
      expect(link.dropped, isNotNull, reason: phone.issue);
      expect(phone.games.single['id'], link.dropped);
      expect(archive.listSync(), hasLength(5));
      await phone.store.db.close();
      phone = await open();
      expect(phone.games.single['id'], link.dropped);
      expect(phone.links.single, home);
      await phone.connect();
      expect(phone.issue, isNull);
      expect(phone.applied, phone.revision);
      expect(phone.active, isNull);
      expect(link.reads, unorderedEquals(originals.keys));
      expect(archive.listSync(), isEmpty);
      await puck('write');
      await phone.sync();
      expect(phone.active?['data'], home['data']);
      final full = 'https://example.com/'.padRight(2043, 'a');
      expect(tagBytes(full), phone.limit);
      await expectLater(
        phone.saveLinks([
          {...home, 'data': '${full}a'},
        ]),
        throwsA(isA<Problem>()),
      );
      Future<void> edit(List<Json> links) async {
        await phone.saveLinks(links);
        for (var i = 0; phone.busy && i < 500; i++) {
          await Future<void>.delayed(const Duration(milliseconds: 10));
        }
        expect(phone.applied, phone.revision, reason: phone.issue);
      }

      await edit([
        {'id': 'new', 'name': 'New', 'data': full},
        home,
      ]);
      expect(phone.active?['data'], home['data']);
      await puck('write', reject: true);
      await phone.sync();
      expect(phone.issue, contains('write failed'));
      expect(phone.active?['data'], home['data']);
      await puck('write');
      await phone.sync();
      expect(phone.issue, isNull);
      expect(phone.active?['data'], full);
      await edit([]);
      await link.close();
      await phone.store.db.close();
      phone = await open();
      expect(phone.active?['data'], full);
      expect(phone.links, isEmpty);
      expect(phone.games.map((g) => g['id']), unorderedEquals(originals.keys));
      for (final game in phone.games) {
        final original = originals[game['id']]!;
        expect(game, containsPair('players', original['players']));
        expect(game['hands'], original['hands']);
        expect(game['completed'], original['completed']);
        if (['oh_hell', 'pinochle'].contains(game['kind'])) {
          expect(game['hands'], hasLength(32));
        }
      }
      final file = File('${temp.path}/nfc-tag.json');
      final tag = jsonDecode(await file.readAsString()) as Json;
      expect(tag['ndef'], hasLength(4096));
      await file.writeAsString(jsonEncode({...tag, 'ndef': '00'}));
      await phone.connect();
      expect(phone.issue, contains('could not be verified'));
      expect(phone.active, isNull);
      await phone.store.db.close();
    },
  );
  test(
    'C puck → local peripheral → Flutter → simulated Spotify survives lost skip result',
    () async {
      final temp = await Directory.systemTemp.createTemp('klippy-relay-');
      addTearDown(() => temp.delete(recursive: true));
      final key = SecretKey(List.generate(32, (i) => i));
      final path = '${temp.path}/phone.db';
      final link = DropResult(port: await startAdapter(temp));
      addTearDown(link.close);
      FlutterSecureStorage.setMockInitialValues({
        'spotify': jsonEncode({
          'access': 'fixture',
          'refresh': 'fixture',
          'expires': now() + 3600000,
        }),
      });
      Future<Companion> start() async {
        final phone = Companion(
          await Store.open(path: path, testKey: key),
          link,
        );
        await phone.load(start: false);
        await phone.music.restore();
        await phone.music.poll();
        await phone.connect(phone.paired ? null : (await link.scan()).single);
        expect(phone.online, isTrue, reason: phone.issue);
        return phone;
      }

      var title = 'Initial';
      final actions = <String>[];
      final api = MockClient((request) async {
        http.Response reply(Json data) => http.Response(jsonEncode(data), 200);
        final uri = request.url;
        expect(uri.host, 'api.spotify.com');
        switch (uri.path) {
          case '/v1/me/player':
            return reply({
              'device': {'name': 'Test player'},
              'item': {'name': title},
              'is_playing': true,
            });
          case '/v1/me/playlists':
            return reply({
              'offset': 0,
              'items': [
                {'name': 'Fixture', 'uri': 'spotify:playlist:fixture'},
              ],
            });
          case '/v1/playlists/fixture/items':
            expect(uri.queryParameters['offset'], '10');
            return reply({
              'offset': 10,
              'next': 'page',
              'items': [
                null,
                {
                  'item': {
                    'name': 'Selected',
                    'type': 'track',
                    'uri': 'spotify:track:x',
                  },
                },
              ],
            });
          case '/v1/me/player/play':
            expect(jsonDecode(request.body)['offset']['position'], 11);
            actions.add('select');
            title = 'Selected';
            return http.Response('', 204);
          case '/v1/me/player/next':
            actions.add('skip');
            title = 'Skipped once';
            return http.Response('', 204);
          default:
            fail('Unexpected call to ${uri.path}');
        }
      });
      await http.runWithClient(() async {
        var phone = await start();
        final puck = await Process.start(
          '$root/build/klippy_remote_test',
          [],
          workingDirectory: temp.path,
          environment: {'KLIPPY_PUCK': '1'},
        );
        addTearDown(() => puck.kill());
        int? exit;
        final errors = puck.stderr.transform(utf8.decoder).join();
        unawaited(
          puck.exitCode.then((code) {
            exit = code;
          }),
        );
        for (int i = 0; i < 500 && exit == null; i++) {
          await phone.sync();
          if (!phone.online) {
            expect(link.dropped, isTrue);
            await phone.store.db.close();
            phone = await start();
          }
          await Future<void>.delayed(const Duration(milliseconds: 40));
        }
        await phone.store.db.close();
        if (exit == null) fail('C puck did not receive its result');
        expect(exit, 0, reason: await errors);
        expect(link.dropped, isTrue);
        expect(link.pendingCount, 4);
        expect(actions, ['select', 'skip']);
      }, () => api);
    },
  );
}
