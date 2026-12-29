import 'dart:convert';
import 'package:cloud_firestore/cloud_firestore.dart';
import 'store.dart';

/// Both sides of an invitation change in one atomic write. Firestore rules
/// independently check the transition, the peer identity and the daily meter.
class Friends {
  Friends(this.uid);
  final String uid;
  FirebaseFirestore get db => FirebaseFirestore.instance;
  DocumentReference<Json> profile(String id) =>
      db.doc('users/$id/settings/profile');
  DocumentReference<Json> edge(String id, String peer) =>
      db.doc('users/$id/contacts/$peer');

  Future<void> erase() async {
    // Close the invitation path before enumerating contacts. The remaining
    // operations are safe to repeat after network loss.
    await profile(uid).delete();
    const server = GetOptions(source: Source.server);
    final contacts = await db.collection('users/$uid/contacts').get(server);
    for (final record in contacts.docs) {
      await db.runTransaction((transaction) async {
        final current = await transaction.get(record.reference);
        if (!current.exists) return;
        transaction.delete(record.reference);
        if (current.get('state') != 'blocked') {
          transaction.delete(edge(record.id, uid));
        }
      });
    }
    final meter = db.doc('users/$uid/limits/invites');
    if ((await meter.get(server)).data()?.containsKey('peer') == true) {
      await meter.update({'peer': FieldValue.delete()});
    }
  }

  Future<void> rename(String value) async {
    final name = value.trim();
    if (name.isEmpty ||
        utf8.encode(name).length > 63 ||
        RegExp(r'[\r\n\x00]').hasMatch(name)) {
      throw const Problem('Choose a shorter display name on one line.');
    }
    await profile(uid).set({'name': name});
  }

  Future<void> change(String op, String peer, String name) async {
    if (!RegExp(r'^[a-zA-Z0-9_-]{1,128}$').hasMatch(peer) || peer == uid) {
      throw const Problem('Check your friend code.');
    }
    if (name.isEmpty) throw const Problem('Choose a display name first.');
    final mine = edge(uid, peer), other = edge(peer, uid);
    try {
      await db.runTransaction((t) async {
        final old = (await t.get(mine)).data();
        if (op == 'remove') {
          t.delete(mine);
          if (old?['state'] != 'blocked') t.delete(other);
          return;
        }
        final friend = (await t.get(profile(peer))).data()?['name'];
        if (friend == null) {
          throw const Problem('Check the friend code and try again.');
        }
        Json record(String state) => {
          'id': peer,
          'name': friend,
          'state': state,
        };
        if (op == 'block') {
          t.update(mine, record('blocked'));
          t.delete(other);
          return;
        }
        if (op == 'invite') {
          if (old != null) {
            throw const Problem('This contact is already on your list.');
          }
          final meter = db.doc('users/$uid/limits/invites');
          final last = (await t.get(meter)).data();
          final day = now() ~/ 86400000;
          final count = last?['day'] == day ? last!['count'] + 1 : 1;
          if (count > 30) {
            throw const Problem('Daily invitation limit reached.');
          }
          t.set(meter, {
            'day': day,
            'count': count,
            'time': FieldValue.serverTimestamp(),
            'peer': peer,
          });
        } else if (op != 'accept' || old?['state'] != 'incoming') {
          throw const Problem('This invitation is no longer available.');
        }
        t.set(mine, record(op == 'invite' ? 'sent' : 'accepted'));
        t.set(other, {
          'id': uid,
          'name': name,
          'state': op == 'invite' ? 'incoming' : 'accepted',
        });
      });
    } on FirebaseException catch (e) {
      if (e.code == 'permission-denied') {
        throw const Problem(
          'This invitation isn’t available. Refresh your contacts.',
        );
      }
      throw const Problem('Check your internet connection and retry.');
    }
  }
}
