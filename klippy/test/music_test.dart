import 'dart:convert';

import 'package:flutter_secure_storage/flutter_secure_storage.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:http/http.dart' as http;
import 'package:http/testing.dart';
import 'package:klippy/core/music.dart';
import 'package:klippy/core/store.dart';

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  late Music music;
  setUp(() async {
    FlutterSecureStorage.setMockInitialValues({
      'spotify': jsonEncode({
        'access': 'fixture',
        'refresh': 'fixture',
        'expires': now() + 3600000,
      }),
    });
    music = Music();
    await music.restore();
  });

  test(
    'Spotify browse and control follow the selected player and original positions',
    () async {
      var name = 'First';
      var paused = false;
      final actions = <String>[];
      final api = MockClient((request) async {
        expect(request.url.host, 'api.spotify.com');
        expect(request.headers['authorization'], 'Bearer fixture');
        final path = request.url.path;
        if (path == '/v1/me/player') {
          return http.Response(
            jsonEncode({
              'item': {'name': name, 'duration_ms': 120000},
              'device': {
                'name': 'Desk',
                'volume_percent': 25,
                'supports_volume': false,
              },
              'is_playing': !paused,
              'actions': {
                'disallows': {'skipping_prev': true},
              },
            }),
            200,
          );
        }
        if (path == '/v1/playlists/abc/items') {
          expect(request.url.queryParameters['offset'], '10');
          return http.Response(
            jsonEncode({
              'items': [
                null,
                {
                  'item': {
                    'name': 'Second',
                    'type': 'track',
                    'uri': 'spotify:track:b',
                  },
                },
              ],
              'offset': 10,
            }),
            200,
          );
        }
        actions.add(path);
        if (path == '/v1/me/player/play') {
          expect(request.method, 'PUT');
          expect(jsonDecode(request.body), {
            'context_uri': 'spotify:playlist:abc',
            'offset': {'position': 11},
          });
          name = 'Second';
        } else if (path == '/v1/me/player/pause') {
          paused = true;
          return http.Response('OK', 200);
        } else {
          fail('Unexpected playback request');
        }
        return http.Response('', 204);
      });
      await http.runWithClient(() async {
        await music.poll();
        expect(music.player!['name'], 'First');
        expect(music.player!['controls'], isNot(contains('previous')));
        expect(music.player!['controls'], isNot(contains('volume')));
        await expectLater(
          music.command({'command': 'volume', 'value': 20}),
          throwsA(isA<Problem>()),
        );
        final page = await music.browse(
          playlist: 'spotify:playlist:abc',
          offset: 10,
        );
        await music.command({
          'command': 'track',
          'playlist': 'spotify:playlist:abc',
          'position': page['items'][1]['position'],
        });
        expect(music.player!['name'], 'Second');
        await music.command({'command': 'pause'});
        expect(music.player!['playing'], isFalse);
        name = 'Changed outside Klippy';
        await music.poll();
        expect(music.player!['name'], name);
        expect(actions, ['/v1/me/player/play', '/v1/me/player/pause']);
        await music.disconnect();
        expect(music.player, isNull);
        expect(await Music.vault.read(key: 'spotify'), isNull);
      }, () => api);
    },
  );

  test(
    'Spotify handles no device, restricted access, network loss and backoff',
    () async {
      var requests = 0;
      final api = MockClient((request) async {
        switch (++requests) {
          case 1:
            return http.Response('', 204);
          case 2:
            return http.Response('', 404);
          case 3:
            return http.Response('', 403);
          case 4:
            throw http.ClientException('offline');
          default:
            return http.Response('', 429, headers: {'retry-after': '30'});
        }
      });
      await http.runWithClient(() async {
        await music.poll();
        expect(music.player, isNull);
        await expectLater(
          music.command({'command': 'next'}),
          throwsA(isA<Problem>()),
        );
        for (final clue in ['start playing', 'Premium', 'internet', 'busy']) {
          await music.poll();
          expect(music.error, contains(clue));
        }
        await music.poll();
        await expectLater(music.browse(), throwsA(isA<Problem>()));
        expect(requests, 5);
      }, () => api);
    },
  );
}
