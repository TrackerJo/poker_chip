import 'dart:async';
import 'dart:convert';
import 'package:flutter/foundation.dart';
import 'package:flutter_appauth/flutter_appauth.dart';
import 'package:flutter_secure_storage/flutter_secure_storage.dart';
import 'package:http/http.dart' as http;
import 'store.dart';

String artist(Json? item) =>
    rows(item?['artists']).map((a) => a['name']).join(', ');

Json musicPage(Json response, String? playlist) {
  final raw = response['items'] as List;
  final offset = response['offset'] as int;
  final items = <Json>[];
  for (final (index, entry) in raw.indexed) {
    final Json? item = playlist == null
        ? entry
        : entry?['item'] ?? entry?['track'];
    final available =
        item != null &&
        item['uri'] is String &&
        (playlist == null ||
            (item['type'] == 'track' &&
                item['is_local'] != true &&
                entry['is_local'] != true &&
                item['is_playable'] != false &&
                item['restrictions'] == null));
    items.add({
      'name': item?['name'] ?? 'Unavailable',
      'uri': item?['uri'],
      'artist': artist(item),
      'position': offset + index,
      'available': available,
    });
  }
  return {
    'items': items,
    'next': response['next'] == null || raw.isEmpty
        ? null
        : offset + raw.length,
  };
}

class Music extends ChangeNotifier {
  Music({this.auth = const FlutterAppAuth()});
  final FlutterAppAuth auth;
  static const client = String.fromEnvironment(
    'SPOTIFY_CLIENT_ID',
    defaultValue: 'afe42010f94442ba94acf7db79718c1d',
  );
  static const redirect = 'com.kazoom.klippy://spotify';
  static const config = AuthorizationServiceConfiguration(
    authorizationEndpoint: 'https://accounts.spotify.com/authorize',
    tokenEndpoint: 'https://accounts.spotify.com/api/token',
  );
  static const vault = FlutterSecureStorage();
  static const scopes = [
    'playlist-read-private',
    'playlist-read-collaborative',
    'user-read-playback-state',
    'user-modify-playback-state',
  ];
  Json? _token;
  Future<void>? _refresh;
  int _backoff = 0, _session = 0;
  bool get connected => _token != null;
  Future<void>? _polling;
  Json? player;
  String? error;
  Future<void> restore() async {
    final raw = await vault.read(key: 'spotify');
    if (raw != null) _token = jsonDecode(raw);
    notifyListeners();
  }

  Future<void> _save(TokenResponse result, int session) async {
    if (session != _session) return;
    final data = {
      'access': result.accessToken,
      'refresh': result.refreshToken ?? _token?['refresh'],
      'expires':
          result.accessTokenExpirationDateTime?.millisecondsSinceEpoch ??
          now() + 3500000,
    };
    if (data['access'] == null || data['refresh'] == null) {
      throw const Problem('Reconnect Spotify to allow playback.');
    }
    await vault.write(key: 'spotify', value: jsonEncode(data));
    if (session == _session) _token = data;
  }

  Future<void> connect() async {
    if (client.isEmpty) {
      throw const Problem(
        'Spotify isn’t configured in this build. Add a Spotify client ID.',
      );
    }
    final session = ++_session;
    try {
      final result = await auth
          .authorizeAndExchangeCode(
            AuthorizationTokenRequest(
              client,
              redirect,
              scopes: scopes,
              serviceConfiguration: config,
              additionalParameters: {'show_dialog': 'true'},
            ),
          )
          .timeout(const Duration(minutes: 2));
      await _save(result, session);
    } on TimeoutException {
      throw const Problem('Spotify sign-in timed out. Try connecting again.');
    } catch (_) {
      throw const Problem(
        'Spotify authorization didn’t finish. Try connecting again.',
      );
    }
    if (session != _session) return;
    player = null;
    error = null;
    notifyListeners();
    await _polling;
    await poll();
  }

  Future<void> disconnect() async {
    _session++;
    _token = null;
    player = null;
    error = null;
    notifyListeners();
    await vault.delete(key: 'spotify');
  }

  Future<Never> _expired() async {
    await disconnect();
    error = 'Spotify access expired. Reconnect your account.';
    notifyListeners();
    throw Problem(error!);
  }

  Future<void> _renew() async {
    final session = _session;
    try {
      await _save(
        await auth.token(
          TokenRequest(
            client,
            redirect,
            serviceConfiguration: config,
            refreshToken: _token?['refresh'],
          ),
        ),
        session,
      );
    } catch (e) {
      if (session == _session &&
          e is FlutterAppAuthPlatformException &&
          e.platformErrorDetails.error ==
              FlutterAppAuthOAuthError.invalidGrant) {
        await _expired();
      }
      throw const Problem(
        'Check your internet connection or reconnect Spotify.',
      );
    }
  }

  Future<Json?> _request(
    String path, {
    String method = 'GET',
    Json? body,
    bool retry = true,
  }) async {
    if (!connected) throw const Problem('Connect Spotify on your phone.');
    final session = _session;
    void checkSession() {
      if (_session != session || !connected) {
        throw const Problem('Your Spotify session changed. Try again.');
      }
    }

    if (now() < _backoff) {
      throw Problem(
        'Spotify is busy. Retry in ${((_backoff - now()) / 1000).ceil()} seconds.',
      );
    }
    if (now() + 30000 >= _token!['expires']) {
      await (_refresh ??= _renew().whenComplete(() => _refresh = null));
    }
    checkSession();
    final access = _token!['access'];
    final req = http.Request(
      method,
      Uri.parse('https://api.spotify.com/v1/$path'),
    );
    req.headers['Authorization'] = 'Bearer $access';
    if (body != null) {
      req.headers['Content-Type'] = 'application/json';
      req.body = jsonEncode(body);
    }
    late http.Response res;
    try {
      res = await req
          .send()
          .then(http.Response.fromStream)
          .timeout(const Duration(seconds: 10));
    } catch (_) {
      throw const Problem('Check your internet connection, then retry.');
    }
    checkSession();
    switch (res.statusCode) {
      case 401:
        if (retry && connected) {
          if (access == _token!['access']) _token!['expires'] = 0;
          return _request(path, method: method, body: body, retry: false);
        }
        return _expired();
      case 403:
        throw const Problem(
          'Check Spotify Premium, playlist access and player permissions.',
        );
      case 404:
        throw const Problem(
          'Open Spotify and start playing on a device first.',
        );
      case 429:
        _backoff =
            now() +
            1000 * (int.tryParse(res.headers['retry-after'] ?? '') ?? 30);
        throw const Problem(
          'Spotify is busy. Wait a moment before trying again.',
        );
    }
    if (res.statusCode < 200 || res.statusCode >= 300) {
      throw const Problem('Spotify could not complete that request.');
    }
    // Playback writes need only the success status, regardless of body format.
    if (method != 'GET') return null;
    return res.bodyBytes.isEmpty
        ? null
        : jsonDecode(utf8.decode(res.bodyBytes)) as Json;
  }

  Future<Json> browse({String? playlist, int offset = 0}) async {
    if (playlist != null &&
        !RegExp(r'^spotify:playlist:[A-Za-z0-9]+$').hasMatch(playlist)) {
      throw const Problem('Choose a valid playlist.');
    }
    final path = playlist == null
        ? 'me/playlists'
        : 'playlists/${playlist.split(":").last}/items';
    return musicPage(
      (await _request('$path?limit=10&offset=$offset'))!,
      playlist,
    );
  }

  Future<void> poll() =>
      _polling ??= _readPlayer().whenComplete(() => _polling = null);

  Future<void> _readPlayer() async {
    if (!connected || _backoff > now()) return;
    final session = _session;
    try {
      final state = await _request('me/player');
      if (session != _session) return;
      final item = state?['item'] as Json?;
      final device = state?['device'];
      final disallowed = state?['actions']?['disallows'] ?? {};
      final enabled = device != null && device['is_restricted'] != true;
      player = state == null
          ? null
          : {
              'name': item?['name'] ?? 'Spotify',
              'artist': artist(item),
              'album': item?['album']?['name'],
              'duration': (item?['duration_ms'] ?? 0) / 1000,
              'elapsed': (state['progress_ms'] ?? 0) / 1000,
              'device': device?['name'],
              'playing': state['is_playing'] == true,
              'shuffle': state['shuffle_state'],
              'repeat': state['repeat_state'],
              'volume': device?['volume_percent'],
              'controls': [
                if (enabled) ...[
                  if (disallowed['skipping_prev'] != true) 'previous',
                  if (disallowed['pausing'] != true) 'pause',
                  if (disallowed['resuming'] != true) 'play',
                  if (disallowed['skipping_next'] != true) 'next',
                  if (state['shuffle_state'] != null &&
                      disallowed['toggling_shuffle'] != true)
                    'shuffle',
                  if (state['repeat_state'] != null &&
                      disallowed['toggling_repeat_context'] != true &&
                      disallowed['toggling_repeat_track'] != true)
                    'repeat',
                  if (device['supports_volume'] == true &&
                      device['volume_percent'] != null)
                    'volume',
                ],
              ],
            };
      error = null;
    } catch (e) {
      if (session == _session) {
        player = null;
        error = e is Problem
            ? e.message
            : 'Unable to read Spotify playback. Retry.';
      }
    } finally {
      notifyListeners();
    }
  }

  Json? _pending;
  bool get sending => _pending != null;
  Json? get displayedPlayer =>
      player == null || !sending ? player : {...player!, ..._pending!};

  Future<void> sendControl(String cmd, [dynamic value]) async {
    if (sending) return;
    final session = _session;
    _pending = switch (cmd) {
      'play' || 'pause' => {'playing': cmd == 'play'},
      'shuffle' || 'repeat' || 'volume' => {cmd: value},
      _ => {},
    };
    notifyListeners();
    try {
      await command({'command': cmd, 'value': value});
      // Spotify's first state read can lag behind an accepted command.
      if (session == _session) player = displayedPlayer;
    } finally {
      _pending = null;
      notifyListeners();
    }
  }

  Future<Json> command(Json request) async {
    final cmd = request['command'];
    if (cmd == 'browse') {
      return browse(
        playlist: request['playlist'],
        offset: request['offset'] ?? 0,
      );
    }
    if (cmd == 'state') {
      await poll();
      return {'player': player, 'error': error};
    }
    var method = 'PUT';
    Json? body;
    String path;
    final value = request['value'];
    if (cmd == 'track' &&
        RegExp(
          r'^spotify:playlist:[A-Za-z0-9]+$',
        ).hasMatch(request['playlist'] ?? '') &&
        request['position'] is int &&
        request['position'] >= 0) {
      path = 'play';
      body = {
        'context_uri': request['playlist'],
        'offset': {'position': request['position']},
      };
    } else {
      if (player == null) {
        throw const Problem('Start playing in Spotify first.');
      }
      if (!player!['controls'].contains(cmd)) {
        throw const Problem('This control isn’t available on this player.');
      }
      switch (cmd) {
        case 'next':
        case 'previous':
          method = 'POST';
          path = cmd;
        case 'pause':
        case 'play':
          path = cmd;
        case 'volume' when value is int && value >= 0 && value <= 100:
          path = 'volume?volume_percent=$value';
        case 'shuffle' when value is bool:
          path = 'shuffle?state=$value';
        case 'repeat' when ['off', 'context', 'track'].contains(value):
          path = 'repeat?state=$value';
        default:
          throw const Problem('Unsupported playback request.');
      }
    }
    await _request('me/player/$path', method: method, body: body);
    await Future<void>.delayed(const Duration(milliseconds: 450));
    // A poll that started before this command cannot confirm its result.
    await _polling;
    await poll();
    return {'player': player, 'error': error};
  }
}
