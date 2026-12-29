import 'dart:async';
import 'dart:convert';

import 'package:flutter_appauth/flutter_appauth.dart';
import 'package:flutter_secure_storage/flutter_secure_storage.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:http/http.dart' as http;
import 'package:http/testing.dart';
import 'package:klippy/core/music.dart';
import 'package:klippy/core/store.dart';

class Provider extends FlutterAppAuth {
  int calls = 0;
  bool revoked = false;
  final authorization = Completer<AuthorizationTokenResponse>();

  @override
  Future<AuthorizationTokenResponse> authorizeAndExchangeCode(
    AuthorizationTokenRequest request,
  ) => authorization.future;

  @override
  Future<TokenResponse> token(TokenRequest request) async {
    calls++;
    expect(request.refreshToken, 'test-refresh');
    if (revoked) {
      throw FlutterAppAuthPlatformException(
        code: 'refresh_failed',
        platformErrorDetails: FlutterAppAuthPlatformErrorDetails(
          error: FlutterAppAuthOAuthError.invalidGrant,
        ),
      );
    }
    return TokenResponse(
      'new-access',
      null,
      DateTime.now().add(const Duration(hours: 1)),
      null,
      'Bearer',
      null,
      null,
    );
  }
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  late Music music;
  late Provider provider;
  http.Response playing(String name) => http.Response(
    jsonEncode({
      'device': {'name': 'Kitchen'},
      'is_playing': true,
      'item': {'name': name},
    }),
    200,
  );

  setUp(() async {
    FlutterSecureStorage.setMockInitialValues({
      'spotify': jsonEncode({
        'refresh': 'test-refresh',
        'access': 'old-access',
        'expires': now() + 3600000,
      }),
    });
    provider = Provider();
    music = Music(auth: provider);
    await music.restore();
  });

  testWidgets('stalled Spotify sign-in times out and ignores a late result', (
    tester,
  ) async {
    music = Music(auth: provider);
    final attempt = expectLater(
      music.connect(),
      throwsA(
        isA<Problem>().having(
          (e) => e.message,
          'message',
          contains('timed out'),
        ),
      ),
    );
    await tester.pump(const Duration(minutes: 2));
    await attempt;

    provider.authorization.complete(
      AuthorizationTokenResponse(
        'late-access',
        'late-refresh',
        null,
        null,
        'Bearer',
        null,
        null,
        null,
      ),
    );
    await tester.pump();
    expect(music.connected, isFalse);
  });

  test(
    '401 refreshes once, preserves refresh token, clears a revoked session',
    () async {
      int requests = 0;
      await http.runWithClient(
        () async {
          await music.poll();
          expect(music.player?['name'], 'Current');
          final saved = jsonDecode((await Music.vault.read(key: 'spotify'))!);
          expect(saved['refresh'], 'test-refresh');
          expect(provider.calls, 1);
          provider.revoked = true;
          await music.poll();
          expect(music.connected, isFalse);
          expect(music.error, contains('expired'));
          expect(music.player, isNull);
          expect(await Music.vault.read(key: 'spotify'), isNull);
          await music.poll();
          expect(requests, 3);
        },
        () => MockClient((request) async {
          requests++;
          if (requests != 2) return http.Response('', 401);
          expect(request.headers['authorization'], 'Bearer new-access');
          return playing('Current');
        }),
      );
    },
  );

  test('a player read started before skip cannot confirm the skip', () async {
    int reads = 0, skips = 0;
    final oldRead = Completer<http.Response>();
    final sent = Completer<void>();
    await http.runWithClient(
      () async {
        await music.poll();
        final pending = music.poll();
        final next = music.command({'command': 'next'});
        await sent.future;
        await Future<void>.delayed(const Duration(milliseconds: 550));
        oldRead.complete(playing('Before skip'));
        await pending;
        final result = await next;
        expect(result['player']['name'], 'After skip');
        expect(skips, 1);
        await music.poll();
        expect(music.error, contains('internet'));
        expect(music.player, isNull);
      },
      () => MockClient((request) async {
        if (request.method == 'POST') {
          skips++;
          sent.complete();
          return http.Response('', 204);
        }
        return switch (++reads) {
          1 => playing('Initial'),
          2 => await oldRead.future,
          3 => playing('After skip'),
          _ => throw http.ClientException('offline'),
        };
      }),
    );
  });
}
