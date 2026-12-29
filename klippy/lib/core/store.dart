import 'dart:convert';
import 'dart:typed_data';

import 'package:cryptography/cryptography.dart';
import 'package:flutter_secure_storage/flutter_secure_storage.dart';
import 'package:sqflite/sqflite.dart';
import 'package:uuid/uuid.dart';

typedef Json = Map<String, dynamic>;
List<Json> rows(dynamic data) => (data as List? ?? []).cast<Json>();
String newId() => const Uuid().v4();
int now() => DateTime.now().millisecondsSinceEpoch;

class Problem implements Exception {
  const Problem(this.message);
  final String message;
  @override
  String toString() => message;
}

const gameNames = {
  'point_counter': 'Score Counter',
  'euchre': 'Euchre',
  'oh_hell': 'Oh Hell',
  'pinochle': 'Pinochle',
  'cribbage': 'Cribbage',
};

void validateGame(Json g) {
  final players = rows(g['players']);
  final ids = players.map((p) => p['id']).toSet();
  if (!gameNames.containsKey(g['kind']) ||
      g['completed'] is! int ||
      g['completed'] < 0 ||
      g['completed'] > 8640000000000000 ||
      players.isEmpty ||
      players.length > 8 ||
      ids.length != players.length ||
      players.any(
        (p) => p['name'] is! String || p['id'] is! int || p['score'] is! int,
      ) ||
      rows(g['hands']).any(
        (h) => rows(h['entries']).any(
          (e) =>
              e['player_id'] is! int ||
              e['points_earned'] is! int ||
              e['values'] is! List,
        ),
      )) {
    throw const Problem('Incomplete game. The original is still on your puck.');
  }
}

// NFC Forum URI RTD, 0x04 HTTPS prefix. Include NDEF TLV and terminator.
int tagBytes(String url) {
  final uri = Uri.tryParse(url);
  if (uri == null ||
      !url.startsWith('https://') ||
      uri.host.isEmpty ||
      uri.userInfo.isNotEmpty ||
      RegExp(r'[\s\\\x00-\x1f]').hasMatch(url)) {
    throw const Problem(
      'Enter a full https:// link without spaces or credentials.',
    );
  }
  final payload = utf8.encode(uri.toString().substring(8)).length + 1;
  final record = payload + (payload <= 255 ? 4 : 7);
  return record + (record < 255 ? 3 : 5);
}

const maxAudio = 320044;
void validateWav(Uint8List b) {
  final d = ByteData.sublistView(b);
  int u(int i) => d.getUint32(i, Endian.little);
  if (b.length <= 44 ||
      b.length > maxAudio ||
      b.length.isOdd ||
      u(0) != 0x46464952 ||
      u(4) != b.length - 8 ||
      u(8) != 0x45564157 ||
      u(12) != 0x20746d66 ||
      u(16) != 16 ||
      u(20) != 0x00010001 ||
      u(24) != 16000 ||
      u(28) != 32000 ||
      u(32) != 0x00100002 ||
      u(36) != 0x61746164 ||
      u(40) != b.length - 44) {
    throw const Problem('Use a mono 16 kHz PCM recording up to 10 seconds.');
  }
}

// Secrets stay in Keychain / Android Keystore. SQLite never sees cleartext content.
class Store {
  Store(this.db, this.key);
  final Database db;
  final SecretKey key;
  static final cipher = AesGcm.with256bits();
  static Future<Store> open({String? path, SecretKey? testKey}) async {
    const vault = FlutterSecureStorage();
    final db = await openDatabase(
      path ?? '${await getDatabasesPath()}/klippy.db',
      version: 1,
      onCreate: (db, _) => db.execute(
        'CREATE TABLE records (k TEXT PRIMARY KEY, v BLOB NOT NULL)',
      ),
    );
    if (testKey != null) return Store(db, testKey);
    final saved = await vault.read(key: 'local-v1');
    if (saved != null) return Store(db, SecretKey(base64Decode(saved)));
    if ((await db.query('records', limit: 1)).isNotEmpty) {
      throw const Problem('Unlock this phone to restore your saved data.');
    }
    final key = await cipher.newSecretKey();
    await vault.write(
      key: 'local-v1',
      value: base64Encode(await key.extractBytes()),
    );
    return Store(db, key);
  }

  Future<Uint8List> _encode(String k, Json v) async => (await cipher.encrypt(
    utf8.encode(jsonEncode(v)),
    secretKey: key,
    aad: utf8.encode(k),
  )).concatenation();
  Future<Json> _decode(Map<String, Object?> row) async =>
      jsonDecode(
            utf8.decode(
              await cipher.decrypt(
                SecretBox.fromConcatenation(
                  row['v'] as Uint8List,
                  nonceLength: 12,
                  macLength: 16,
                ),
                secretKey: key,
                aad: utf8.encode(row['k'] as String),
              ),
            ),
          )
          as Json;
  Future<Json?> read(String k) async {
    final r = await db.query('records', where: 'k = ?', whereArgs: [k]);
    return r.isEmpty ? null : await _decode(r.first);
  }

  Future<List<Json>> list(String prefix) async => Future.wait(
    (await db.query(
      'records',
      where: 'substr(k,1,?) = ?',
      whereArgs: [prefix.length, prefix],
    )).map(_decode),
  );
  Future<void> put(String k, Json value) async {
    await db.insert('records', {
      'k': k,
      'v': await _encode(k, value),
    }, conflictAlgorithm: ConflictAlgorithm.replace);
  }

  Future<void> clear(String prefix) async {
    await db.delete(
      'records',
      where: 'substr(k,1,?) = ?',
      whereArgs: [prefix.length, prefix],
    );
  }

  Future<void> remove(String key) async {
    await db.delete('records', where: 'k = ?', whereArgs: [key]);
  }
}
