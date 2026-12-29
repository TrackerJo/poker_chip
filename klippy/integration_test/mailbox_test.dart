import 'package:flutter_test/flutter_test.dart';
import 'package:integration_test/integration_test.dart';
import 'package:klippy/core/companion.dart';
import 'package:klippy/core/loopback.dart';
import 'package:klippy/core/mail.dart';
import 'package:klippy/core/store.dart';

/// Interrupt one read and drop one commit response per puck. The next sync
/// must pick up the partial read and deliver the same recording just once.
class InterruptedLink extends Loopback {
  InterruptedLink(int port) : super(port: port);
  bool readLost = false, receiptLost = false;

  @override
  Future<Json> call(String op, [Json args = const {}]) async {
    final response = await super.call(op, args);
    if (op == 'read' && args['offset'] == 3072 && !readLost) {
      readLost = true;
      throw const Problem('Interrupted read');
    }
    if (op == 'commit' && args['kind'] == 'inbox' && !receiptLost) {
      receiptLost = true;
      throw const Problem('Lost commit');
    }
    return response;
  }
}

Future<void> waitFor(String step, bool Function() ready) async {
  for (var i = 0; i < 250; i++) {
    if (ready()) return;
    await Future<void>.delayed(const Duration(milliseconds: 100));
  }
  fail('Timed out at $step');
}

void main() {
  IntegrationTestWidgetsFlutterBinding.ensureInitialized();
  testWidgets(
    'native authentication and bidirectional voice over two pucks',
    (tester) async {
      expect(Mail.host, anyOf('127.0.0.1', '10.0.2.2'));
      final store = await Store.open();
      final a = Companion(store, InterruptedLink(18754));
      final b = Companion(store, InterruptedLink(18755));
      final password = newId();
      final first = '${newId()}@example.test',
          second = '${newId()}@example.test';
      await a.mail.init();
      expect(a.mail.ready, isTrue, reason: a.mail.problem);
      await a.mail.login(first, password, 'Robin');
      final robin = a.mail.uid!;
      await a.mail.logout();
      await b.mail.login(second, password, 'Casey');
      final casey = b.mail.uid!;
      await b.mail.changeFriend('invite', robin);
      await b.mail.logout();
      await a.mail.login(first, password, null);
      await waitFor(
        'invitation',
        () => a.mail.contacts.isNotEmpty && a.mail.name.isNotEmpty,
      );
      await a.mail.changeFriend('accept', casey);

      Future<void> pair(Companion phone) async {
        await waitFor('friend', () => phone.mail.friends.length == 1);
        await phone.connect((await phone.link.scan()).single);
        expect(phone.online, isTrue, reason: phone.issue);
        for (var i = 0; i < 4; i++) {
          await phone.sync();
          if (phone.mail.uploading) {
            await waitFor('upload', () => !phone.mail.uploading);
          }
        }
        expect(phone.issue, isNull);
        expect((phone.link as InterruptedLink).readLost, isTrue);
        expect(phone.mail.outbox, isEmpty, reason: phone.mail.problem);
        await waitFor(
          'publication',
          () => phone.mail.notes.any((n) => n['sender'] == phone.mail.uid),
        );
      }

      Future<void> verifyDelivery(Companion phone) async {
        await phone.mail.refresh();
        expect(phone.mail.notes, hasLength(2));
        for (var i = 0; i < 3; i++) {
          await phone.sync();
        }
        expect(phone.issue, isNull);
        expect((phone.link as InterruptedLink).receiptLost, isTrue);
        await waitFor(
          'played',
          () => phone.mail.notes.any((n) => n['state'] == 'played'),
        );
      }

      await pair(a);
      await a.mail.logout();
      expect(await store.list('account/$robin/'), isEmpty);
      await b.mail.login(second, password, null);
      await pair(b);
      await verifyDelivery(b);
      await b.mail.logout();
      await a.mail.login(first, password, null);
      await verifyDelivery(a);
      await a.mail.logout();
      await b.mail.login(second, password, null);
      await b.mail.refresh();
      expect(
        b.mail.notes.singleWhere(
          (n) => n['sender'] == casey,
        )['receipts'][robin],
        'played',
      );
      await b.mail.erase(password);
      expect(b.mail.uid, isNull);
      expect(await store.list('account/$casey/'), isEmpty);
      await a.mail.login(first, password, null);
      await a.mail.refresh();
      expect(a.mail.notes, hasLength(2));
      expect(a.mail.friends, isEmpty);
      await a.mail.erase(password);
      expect(a.mail.uid, isNull);
      await a.link.close();
      await b.link.close();
      await store.db.close();
    },
    timeout: const Timeout(Duration(minutes: 4)),
  );
}
