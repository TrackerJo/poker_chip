import 'dart:async';
import 'dart:convert';
import 'dart:io';
import 'package:crypto/crypto.dart';
import 'package:flutter/material.dart';
import 'package:sqflite/sqflite.dart';
import 'link.dart';
import 'mail.dart';
import 'music.dart';
import 'store.dart';

String failure(Object e) {
  if (e is Problem) return e.message;
  if (e is DatabaseException) {
    return 'Couldn’t save on this phone. Free some storage, then retry.';
  }
  if (e is SocketException) return 'Check your internet connection and retry.';
  if (e is TimeoutException) return 'Timed out. Wake the puck and try again.';
  return 'Couldn’t finish. Check your connection and try again.';
}

class Companion extends ChangeNotifier with WidgetsBindingObserver {
  Companion(this.store, this.link, {Music? playback})
    : mail = Mail(store),
      music = playback ?? Music() {
    transfer = Transfers(link, store, (value) {
      progress = value;
      notifyListeners();
    });
    link.onDrop = () {
      online = false;
      status = 'Out of range';
      notifyListeners();
    };
    link.onHint = () => unawaited(sync());
    mail.addListener(notifyListeners);
    music.addListener(notifyListeners);
  }
  final Store store;
  final Link link;
  final Mail mail;
  final Music music;
  late final Transfers transfer;
  Json? device;
  Json prefs = {}, nfc = {}, info = {};
  List<Json> games = [];
  List<Nearby> nearby = [];
  bool online = false, busy = false, scanning = false, foreground = true;
  String status = 'Not paired', task = '', _sentPlayer = '';
  String? issue;
  double? progress;
  int? received;
  Timer? _timer;
  bool get paired => device != null;
  String get name => device?['name'] ?? 'My puck';
  int get limit => info['tagBytes'] ?? 2048;
  int get revision => nfc['revision'] ?? 0;
  int get applied => info['applied'] ?? 0;
  List<Json> get links => rows(nfc['presets']);
  bool get presetsPending =>
      revision > 0 &&
      info['presetId'] != nfc['id'] &&
      (links.isNotEmpty || applied > 0);
  Json? get active => info['tag']?['verified'] == true ? info['tag'] : null;
  bool supports(String feature) =>
      !paired || (info['features'] as List? ?? []).contains(feature);
  ThemeMode get theme => ThemeMode.values.byName(prefs['theme'] ?? 'system');
  Future<void> preference(String key, dynamic value) async {
    final next = {...prefs, key: value};
    await store.put('prefs', next);
    prefs = next;
    notifyListeners();
  }

  Future<void> load({bool start = true}) async {
    prefs = await store.read('prefs') ?? {};
    device = await store.read('device');
    info = device?['info'] ?? {};
    nfc = await store.read('nfc') ?? {};
    // Older versions queued an empty list even when there was no paired puck.
    if (!paired && revision > 0 && links.isEmpty) {
      await store.remove('nfc');
      nfc = {};
    }
    games = await store.list('game/');
    _sortGames();
    if (paired) status = 'Paired';
    if (!start) return;
    WidgetsBinding.instance.addObserver(this);
    await Future.wait([mail.init(), music.restore()]);
    _timer = Timer.periodic(const Duration(seconds: 3), (timer) {
      if (!foreground) return;
      if (timer.tick % 5 == 0) unawaited(mail.upload());
      if (music.connected) unawaited(music.poll());
      if (online) {
        unawaited(sync());
      } else if (paired && timer.tick % 5 == 0 && !scanning) {
        unawaited(connect());
      }
    });
    resume();
  }

  void resume() {
    unawaited(mail.refresh());
    unawaited(music.poll());
    if (paired) {
      if (online) {
        unawaited(sync());
      } else {
        unawaited(connect());
      }
    }
  }

  @override
  void didChangeAppLifecycleState(AppLifecycleState state) {
    foreground = state == AppLifecycleState.resumed;
    if (foreground) resume();
  }

  Future<void> scan() async {
    if (busy || scanning) return;
    scanning = true;
    issue = null;
    nearby = [];
    status = 'Looking for your puck';
    notifyListeners();
    try {
      nearby = await link.scan();
      if (nearby.isEmpty) {
        issue = 'No pucks found. Wake yours, bring it closer and try again.';
      }
    } catch (e) {
      issue = e is SocketException && !online
          ? 'Wake your puck and try reconnecting.'
          : failure(e);
    } finally {
      scanning = false;
      status = paired ? 'Paired' : 'Not paired';
      notifyListeners();
    }
  }

  Future<void> connect([Nearby? selected]) async {
    if (busy || scanning || (!paired && selected == null)) return;
    busy = true;
    online = false;
    issue = null;
    status = 'Connecting';
    notifyListeners();
    try {
      final id = selected?.id ?? device!['id'];
      final pending = await store.read('pairing');
      final owner =
          device?['owner'] ??
          (pending?['id'] == id ? pending!['owner'] : null) ??
          newId();
      if (!paired) await store.put('pairing', {'id': id, 'owner': owner});
      await link.connect(id);
      if (!paired) {
        status = 'Confirm on your puck';
        notifyListeners();
      }
      final hello = await link.call('hello', {
        'owner': owner,
        'pair': !paired,
        'time': now(),
      });
      if (hello['protocol'] != 1 || hello['features'] is! List) {
        throw const Problem(
          'Incompatible firmware. Update the puck using USB.',
        );
      }
      if (hello['confirmed'] != true) {
        throw const Problem(
          'Confirm ownership on the puck or reset its pairing first.',
        );
      }
      final next = {
        ...?device,
        'id': id,
        'owner': owner,
        'name': device?['name'] ?? selected?.name ?? 'My puck',
        'info': hello,
      };
      await store.put('device', next);
      device = next;
      info = hello;
      await store.remove('pairing');
      online = true;
      status = 'Connected';
      _sentPlayer = '';
      unawaited(mail.refresh());
    } catch (e) {
      await link.close();
      status = paired ? 'Out of range' : 'Needs attention';
      issue = e is SocketException && !online
          ? 'Wake your puck and try reconnecting.'
          : failure(e);
    } finally {
      busy = false;
      notifyListeners();
    }
    if (online) await sync();
  }

  Future<void> rename(String name) async {
    if (name.trim().isEmpty) throw const Problem('Give your puck a name.');
    final next = {...device!, 'name': name.trim(), 'rename': newId()};
    await store.put('device', next);
    device = next;
    notifyListeners();
    unawaited(sync());
  }

  Future<void> forget() async {
    if (busy) throw const Problem('Wait for sync to finish.');
    busy = true;
    try {
      if (online) await link.call('release');
      await link.close();
      await store.remove('device');
      await store.remove('pairing');
      await store.clear('puck/');
      device = null;
      info = {};
      online = false;
      status = 'Not paired';
      nearby = [];
      issue = null;
    } finally {
      busy = false;
      notifyListeners();
    }
  }

  Future<void> saveLinks(List<Json> list) async {
    if (list.length > (info['maxPresets'] ?? 10)) {
      throw const Problem('Your puck’s preset list is full.');
    }
    for (final p in list) {
      if ((p['name'] as String).trim().isEmpty ||
          utf8.encode(p['name']).length > 127) {
        throw const Problem('Choose a shorter, nonempty name.');
      }
      if (tagBytes(p['data']) > limit) {
        throw const Problem('This link is too long for your puck.');
      }
    }
    final Json next = !paired && list.isEmpty
        ? {}
        : {
            'revision': (applied > revision ? applied : revision) + 1,
            'id': newId(),
            'presets': list,
          };
    await store.put('nfc', next);
    nfc = next;
    notifyListeners();
    unawaited(sync());
  }

  void _sortGames() =>
      games.sort((a, b) => b['completed'].compareTo(a['completed']));
  Future<void> saveGame(Json spec) async {
    final id = spec['id'] as String;
    if (!RegExp(r'^[A-Za-z0-9_-]{1,128}$').hasMatch(id)) {
      throw const Problem('Invalid game ID.');
    }
    if (!games.any((g) => g['id'] == id)) {
      final data = await transfer.receive(spec, 'puck');
      final game = jsonDecode(utf8.decode(data)) as Json;
      validateGame(game);
      game['id'] = id;
      game['digest'] = spec['sha'];
      await store.put('game/$id', game);
      games.add(game);
      _sortGames();
      received = now();
      notifyListeners();
    }
    if (games.firstWhere((g) => g['id'] == id)['digest'] != spec['sha']) {
      throw const Problem('Conflicting game IDs. Both copies have been kept.');
    }
    await transfer.acknowledge(spec, 'puck');
  }

  Future<void> relay(Json command) async {
    final id = command['id'] as String;
    final key = 'puck/result/$id';
    Json? result = await store.read(key);
    if (result == null) {
      await link.call('pending', {'id': id});
      // Persist before the external side effect. An uncertain skip must never run twice.
      await store.put(key, {
        'error': 'Playback result unknown. Check Spotify.',
      });
      try {
        result = await music.command(command);
      } catch (e) {
        result = {'error': failure(e)};
      }
      await store.put(key, result);
    }
    await link.call('result', {'id': id, 'result': result});
  }

  Future<void> _step(String label, Future<void> Function() action) async {
    task = label;
    progress = null;
    notifyListeners();
    try {
      await action();
    } catch (e) {
      issue ??= failure(e);
    }
  }

  Future<void> sync() async {
    if (!online || busy) return;
    busy = true;
    issue = null;
    try {
      final state = await link.call('status');
      info = {...info, ...state}..remove('seq');
      if (state['tagError'] == 'write' && state['tag']?['verified'] != true) {
        info['tag'] = device?['info']?['tag'];
      }
      if (state['tagError'] == 'readback') {
        info['tag'] = null;
        issue = 'Tag could not be verified. Write a preset on your puck again.';
      } else if (state['tagError'] != null) {
        issue = 'Tag write failed. Select the preset on your puck to retry.';
      }
      if (device?['rename'] != null) {
        final id = device!['rename'];
        await link.call('rename', {'id': id, 'name': name});
        if (id == device?['rename']) device!.remove('rename');
      }
      if (supports('music')) {
        for (final command in rows(state['commands'])) {
          await _step('Spotify', () => relay(command));
        }
        final message = {
          'player': music.player,
          'error': music.connected ? music.error : 'Connect Spotify in Klippy.',
        };
        if (jsonEncode(message) != _sentPlayer) {
          await _step('Player', () async {
            await link.call('player', message);
            _sentPlayer = jsonEncode(message);
          });
        }
      }
      if (supports('nfc') && presetsPending) {
        await _step('NFC presets', () async {
          // A replacement phone may have a lower local revision. Publish its
          // list at a fresh revision without changing the last tag readback.
          if (applied >= revision) await saveLinks(links);
          final batch = nfc;
          if (links.any((p) => tagBytes(p['data']) > limit) ||
              links.length > (info['maxPresets'] ?? 10)) {
            throw const Problem('Edit your links to fit this puck.');
          }
          final result = await transfer.send(
            'presets',
            batch['id'],
            utf8.encode(jsonEncode(batch)),
          );
          if (result['applied'] != batch['revision']) {
            throw const Problem('Puck hasn’t applied the presets. Retry sync.');
          }
          info['applied'] = batch['revision'];
          info['presetId'] = batch['id'];
        });
      }
      if (supports('games')) {
        for (final game in rows(state['games'])) {
          await _step('Saving game', () => saveGame(game));
        }
      }
      if (supports('voice') && !mail.erasing && !mail.signingOut) {
        final friends = utf8.encode(
          jsonEncode({'account': mail.uid, 'friends': mail.friends}),
        );
        final id = sha256.convert(friends).toString();
        if (state['friendId'] != id) {
          await _step('Friends', () async {
            await transfer.send('friends', id, friends);
          });
        }
        // A changed friend snapshot can belong to a different account.
        // Process its recordings and played receipts only after a fresh poll.
        if (mail.uid != null && state['friendId'] == id) {
          for (final clip in rows(state['outbox'])) {
            await _step('Saving recording', () => mail.accept(clip, transfer));
          }
          for (final played in state['played'] ?? []) {
            await _step('Played receipt', () async {
              await mail.call('receipt', {'state': 'played', 'id': played});
              await link.call('received', {'id': played});
            });
          }
          if (mail.notes.any((n) => n['state'] == 'accepted')) {
            await _step('Delivering voice notes', () => mail.deliver(transfer));
          }
        }
      }
      if (!online) return;
      final next = {
        ...device!,
        'info': {...info}
          ..removeWhere(
            (k, _) => ['commands', 'outbox', 'played', 'games'].contains(k),
          ),
        if (issue == null) 'synced': now(),
      };
      await store.put('device', next);
      device = next;
    } catch (e) {
      issue = e is SocketException && !online
          ? 'Wake your puck and try reconnecting.'
          : failure(e);
      online = false;
      status = 'Out of range';
      await link.close();
    } finally {
      busy = false;
      task = '';
      progress = null;
      notifyListeners();
    }
  }

  String get diagnostics => jsonEncode({
    'protocol': 1,
    'os': Platform.operatingSystem,
    'paired': paired,
    'online': online,
    'attention': issue != null,
    'gameCount': games.length,
    'revision': revision,
    'applied': applied,
    'queueCount': mail.outbox.length,
    'lastSync': device?['synced'],
  });
  @override
  void dispose() {
    WidgetsBinding.instance.removeObserver(this);
    _timer?.cancel();
    link.onDrop = null;
    link.onHint = null;
    unawaited(link.close());
    mail.dispose();
    music.dispose();
    super.dispose();
  }
}
