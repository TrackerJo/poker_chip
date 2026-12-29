import 'dart:convert';
import 'dart:io';
import 'dart:typed_data';
import 'package:crypto/crypto.dart';
import 'package:cryptography/cryptography.dart' show SecretKey;
import 'package:flutter_test/flutter_test.dart';
import 'package:klippy/core/link.dart';
import 'package:klippy/core/mail.dart';
import 'package:klippy/core/store.dart';
import 'package:sqflite_common_ffi/sqflite_ffi.dart';

class VoiceLink extends Fake implements Link {
  int reads = 0, saved = 0;
  final clip = Uint8List(46);
  VoiceLink() {
    final data = ByteData.sublistView(clip);
    int offset = 0;
    for (final field in [
      0x46464952,
      38,
      0x45564157,
      0x20746d66,
      16,
      0x10001,
      16000,
      32000,
      0x100002,
      0x61746164,
      2,
    ]) {
      data.setUint32(offset, field, Endian.little);
      offset += 4;
    }
  }
  Json get spec => {
    'id': 'recording-000001',
    'to': ['friend'],
    'account': 'owner',
    'sha': sha256.convert(clip).toString(),
    'size': clip.length,
  };
  @override
  Future<Json> call(String op, [Json args = const {}]) async {
    if (op == 'read') {
      reads++;
      return {'offset': 0, 'data': base64Encode(clip)};
    }
    if (op == 'saved') {
      saved++;
      if (saved == 1) throw const Problem('Lost acknowledgment');
      return {};
    }
    fail('Unexpected operation $op');
  }
}

void main() {
  TestWidgetsFlutterBinding.ensureInitialized();
  sqfliteFfiInit();
  databaseFactory = databaseFactoryFfi;
  test(
    'A lost acknowledgment may only remove an identical queued recording',
    () async {
      final dir = await Directory.systemTemp.createTemp();
      addTearDown(() => dir.delete(recursive: true));
      final key = SecretKey(List.generate(32, (i) => i));
      final db = await Store.open(path: '${dir.path}/voice.db', testKey: key);
      addTearDown(db.db.close);
      final mail = Mail(db)
        ..uid = 'owner'
        ..contacts = [
          {'id': 'friend', 'state': 'accepted'},
          {'id': 'other', 'state': 'accepted'},
        ];
      final puck = VoiceLink();
      final transfer = Transfers(puck, db, (_) {});
      await expectLater(
        mail.accept(puck.spec, transfer),
        throwsA(isA<Problem>()),
      );
      expect(mail.outbox, hasLength(1));
      expect(await db.list('account/owner/send/'), hasLength(1));
      for (final change in [
        {'account': 'other'},
        {'sha': 'different'},
        {
          'to': ['other'],
        },
      ]) {
        await expectLater(
          mail.accept({...puck.spec, ...change}, transfer),
          throwsA(isA<Problem>()),
        );
      }
      expect(puck.saved, 1);
      await mail.accept(puck.spec, transfer);
      expect(puck.saved, 2);
      expect(puck.reads, 1);
      expect(await db.list('account/owner/partial/'), isEmpty);
      expect(mail.outbox, hasLength(1));
      await mail.delete(mail.outbox.single);
      expect(await db.list('account/owner/send/'), isEmpty);
      mail.outbox = List.generate(50, (i) => {'id': 'item-$i'});
      await expectLater(
        mail.accept(puck.spec, transfer),
        throwsA(isA<Problem>()),
      );
      expect(puck.saved, 2);
    },
  );
}
