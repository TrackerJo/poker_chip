import 'dart:async';
import 'dart:convert';
import 'dart:io';
import 'package:cloud_firestore/cloud_firestore.dart';
import 'package:cloud_functions/cloud_functions.dart';
import 'package:crypto/crypto.dart';
import 'package:firebase_auth/firebase_auth.dart';
import 'package:firebase_core/firebase_core.dart';
import 'package:firebase_messaging/firebase_messaging.dart';
import 'package:flutter/foundation.dart';
import 'link.dart';
import 'friends.dart';
import 'store.dart';

class Mail extends ChangeNotifier {
  Mail(this.store);
  final Store store;
  static const host = String.fromEnvironment('EMULATOR_HOST');
  static const project = String.fromEnvironment(
    'FIREBASE_PROJECT_ID',
    defaultValue: 'kazoom-klippy',
  );
  static const enabled = project != '' || (kDebugMode && host != '');
  static const deliveryEnabled =
      (kDebugMode && host != '') || bool.fromEnvironment('MAILBOX_DEPLOYED');
  bool ready = false, notifications = false, uploading = false, erasing = false;
  bool signingOut = false;
  Future<void> _cacheWrites = Future.value();
  String? uid, problem;
  String name = '';
  List<Json> contacts = [], notes = [], outbox = [];
  final List<StreamSubscription> _subs = [];
  String get prefix => 'account/$uid';
  List<Json> get friends =>
      contacts.where((c) => c['state'] == 'accepted').toList()
        ..sort((a, b) => a['id'].compareTo(b['id']));
  String label(String id) =>
      contacts.where((c) => c['id'] == id).firstOrNull?['name'] ??
      'Former friend';
  List<Json> get timeline => [
    ...outbox.where((q) => !notes.any((n) => n['id'] == q['id'])),
    ...notes.where((n) => n['expires'] > now()),
  ]..sort((a, b) => b['created'].compareTo(a['created']));

  Future<void> init() async {
    if (!enabled) return;
    final emulator = kDebugMode && host.isNotEmpty;
    try {
      await Firebase.initializeApp(
        options: FirebaseOptions(
          projectId: emulator ? 'demo-klippy' : project,
          // The native Installations SDK validates the key format even
          // when all app services point at the demo project.
          apiKey: emulator
              ? 'A-local-klippy-emulator0000000000000000'
              : Platform.isIOS
              ? 'AIzaSyCXJEws5mjRb9YVApIAe3J9fceVCIKHmvA'
              : 'AIzaSyDQZLj9bX2EA6b40aKYcg4ECYURTGLIGcQ',
          appId: emulator
              ? "1:1234567890:${Platform.isIOS ? 'ios' : 'android'}:abcdef1234567890"
              : Platform.isIOS
              ? '1:640761973510:ios:b1ba43ab08c26cf2c2ac87'
              : '1:640761973510:android:16cbe24030e2d024c2ac87',
          messagingSenderId: emulator ? '1234567890' : '640761973510',
          iosBundleId: Platform.isIOS ? 'com.kazoom.klippy' : null,
        ),
      );
      FirebaseFirestore.instance.settings = const Settings(
        persistenceEnabled: false,
      );
      if (emulator) {
        await FirebaseAuth.instance.useAuthEmulator(host, 9201);
        FirebaseFunctions.instance.useFunctionsEmulator(host, 5201);
        FirebaseFirestore.instance.useFirestoreEmulator(host, 8201);
      }
      ready = true;
      await _start();
    } catch (_) {
      problem = 'Mailbox unavailable. Check the Firebase configuration.';
    }
    notifyListeners();
  }

  Future<Json> call(String op, [Json args = const {}]) async {
    if (uid == null) throw const Problem('Sign in to your mailbox first.');
    if (!deliveryEnabled) {
      throw const Problem('Voice delivery is not enabled on this server yet.');
    }
    try {
      final result = await FirebaseFunctions.instance
          .httpsCallable(
            'mailbox',
            options: HttpsCallableOptions(timeout: const Duration(seconds: 18)),
          )
          .call({'op': op, ...args});
      return Map<String, dynamic>.from(result.data);
    } on FirebaseFunctionsException catch (e) {
      if ([
        'permission-denied',
        'invalid-argument',
        'resource-exhausted',
        'already-exists',
      ].contains(e.code)) {
        throw Problem(e.message ?? 'Check your friend list and try again.');
      }
      throw const SocketException('Mailbox offline');
    }
  }

  Future<void> login(String email, String password, String? display) async {
    try {
      final auth = FirebaseAuth.instance;
      if (display != null) {
        await auth.createUserWithEmailAndPassword(
          email: email,
          password: password,
        );
      } else {
        await auth.signInWithEmailAndPassword(email: email, password: password);
      }
      await _start();
      if (display != null) await rename(display);
    } on FirebaseAuthException catch (e) {
      throw Problem(e.message ?? 'Sign-in failed. Check your details.');
    }
  }

  Future<void> resetPassword(String email) async {
    if (email.trim().isEmpty) throw const Problem('Enter your email first.');
    try {
      await FirebaseAuth.instance.sendPasswordResetEmail(email: email.trim());
    } on FirebaseAuthException catch (e) {
      if (e.code != 'user-not-found') {
        throw const Problem('Check your email and connection, then try again.');
      }
    }
  }

  Future<void> _start() async {
    uid = FirebaseAuth.instance.currentUser?.uid;
    final account = uid;
    if (account == null) return;
    final cache = await store.read('$prefix/cache') ?? {};
    contacts = rows(cache['contacts']);
    notes = rows(cache['notes']);
    notifications = cache['notifications'] == true;
    name = cache['name'] ?? '';
    outbox = await store.list('$prefix/send/');
    final user = FirebaseFirestore.instance.collection('users').doc(account);
    for (final type in ['contacts', 'mail', 'settings']) {
      _subs.add(
        user
            .collection(type)
            .snapshots(includeMetadataChanges: true)
            .listen(
              (event) {
                if (account != uid || event.metadata.isFromCache) return;
                final data = event.docs.map((e) => e.data()).toList();
                switch (type) {
                  case 'contacts':
                    contacts = data;
                  case 'mail':
                    notes = data;
                  case 'settings':
                    name = data.firstOrNull?['name'] ?? '';
                }
                _cache();
              },
              onError: (_) {
                problem =
                    'Mailbox sync failed. Check your internet and sign-in.';
                notifyListeners();
              },
            ),
      );
    }
    if (host.isEmpty) {
      _subs.add(
        FirebaseMessaging.onMessage.listen((_) {
          refresh();
        }),
      );
      _subs.add(
        FirebaseMessaging.onMessageOpenedApp.listen((_) {
          refresh();
        }),
      );
      _subs.add(
        FirebaseMessaging.instance.onTokenRefresh.listen((token) async {
          if (notifications && uid == account) {
            try {
              await call('token', {'token': token});
            } catch (_) {
              problem = 'Re-enable notifications to refresh access.';
              notifyListeners();
            }
          }
        }),
      );
    }
    notifyListeners();
    unawaited(upload());
  }

  Future<void> _cache() async {
    notifyListeners();
    if (uid == null || signingOut) return;
    final key = '$prefix/cache';
    final snapshot = {
      'contacts': contacts,
      'notes': notes,
      'name': name,
      'notifications': notifications,
    };
    // Keep snapshots in listener order. Logout drains any encryption work
    // before deleting this account's records.
    _cacheWrites = _cacheWrites
        .then((_) => store.put(key, snapshot))
        .catchError((Object _) {
          problem = 'Free some phone storage to cache your mailbox.';
          notifyListeners();
        });
    await _cacheWrites;
  }

  Future<void> refresh() async {
    final account = uid;
    if (account == null) return;
    unawaited(upload());
    try {
      final data = await FirebaseFirestore.instance
          .collection('users')
          .doc(account)
          .collection('mail')
          .get(const GetOptions(source: Source.server))
          .timeout(const Duration(seconds: 10));
      if (account != uid) return;
      notes = data.docs.map((d) => d.data()).toList();
      problem = null;
      await _cache();
    } catch (_) {
      if (account == uid) {
        problem = 'Offline. Showing saved notes.';
        notifyListeners();
      }
    }
  }

  Future<void> setNotifications(bool on) async {
    if (!deliveryEnabled) {
      throw const Problem('Voice delivery is not enabled on this server yet.');
    }
    if (host.isNotEmpty) {
      throw const Problem('Push requires a configured physical device.');
    }
    var token = '';
    if (on) {
      final result = await FirebaseMessaging.instance.requestPermission();
      if (result.authorizationStatus == AuthorizationStatus.denied) {
        throw const Problem('Allow notifications in phone Settings.');
      }
      await FirebaseMessaging.instance.setAutoInitEnabled(true);
      try {
        token = await FirebaseMessaging.instance.getToken() ?? '';
      } catch (_) {
        await FirebaseMessaging.instance.setAutoInitEnabled(false);
        throw const Problem('Push is unavailable. Try again later.');
      }
      if (token.isEmpty) {
        throw const Problem('Push is unavailable. Try again later.');
      }
    }
    await call('token', {'token': token});
    notifications = on;
    await _cache();
    if (!on) {
      await FirebaseMessaging.instance.setAutoInitEnabled(false);
      await FirebaseMessaging.instance.deleteToken();
    }
  }

  Future<void> changeFriend(String op, String peer) async {
    if ((op == 'accept' || op == 'invite') &&
        contacts
                .where((c) => ['accepted', 'sent'].contains(c['state']))
                .length >=
            64) {
      throw const Problem(
        'Your friend list is full. Remove an invitation or friend first.',
      );
    }
    await Friends(uid!).change(op, peer, name);
  }

  Future<void> rename(String value) async {
    await Friends(uid!).rename(value);
    name = value.trim();
    await _cache();
  }

  Future<void> logout() async {
    if (uploading) {
      throw const Problem('Wait for the current upload to finish.');
    }
    if (signingOut) return;
    signingOut = true;
    notifyListeners();
    try {
      if (notifications && deliveryEnabled) await setNotifications(false);
      final old = prefix;
      for (final sub in _subs) {
        await sub.cancel();
      }
      _subs.clear();
      uid = null;
      await _cacheWrites;
      await store.clear('$old/');
      await FirebaseAuth.instance.signOut();
      name = '';
      contacts = [];
      notes = [];
      outbox = [];
      problem = null;
      notifications = false;
    } finally {
      signingOut = false;
      notifyListeners();
    }
  }

  Future<void> erase(String password) async {
    final user = FirebaseAuth.instance.currentUser;
    if (user == null || user.uid != uid || uploading || erasing || signingOut) {
      throw const Problem('Wait for sync to finish and try again.');
    }
    erasing = true;
    notifyListeners();
    try {
      await user.reauthenticateWithCredential(
        EmailAuthProvider.credential(email: user.email!, password: password),
      );
      if (notifications) await setNotifications(false);
      await Friends(user.uid).erase();
      if (deliveryEnabled) {
        final mailbox = await FirebaseFirestore.instance
            .collection('users/${user.uid}/mail')
            .get(const GetOptions(source: Source.server));
        for (final item in mailbox.docs) {
          await call('delete', {'id': item.id});
        }
      }
      await user.delete();
      await logout();
    } on FirebaseAuthException catch (e) {
      throw Problem(e.message ?? 'Check your password and try again.');
    } catch (_) {
      throw const Problem(
        'Deletion incomplete. Check your connection and retry.',
      );
    } finally {
      erasing = false;
      notifyListeners();
    }
  }

  Future<void> accept(Json spec, Transfers transfer) async {
    final account = uid;
    if (account == null || spec['account'] != account) {
      throw const Problem('Sign in with the puck’s mailbox account.');
    }
    final id = spec['id'] as String;
    if (!RegExp(r'^[A-Za-z0-9_-]{16,128}$').hasMatch(id)) {
      throw const Problem('Invalid voice note ID.');
    }
    final to = (spec['to'] as List).cast<String>();
    if (to.isEmpty ||
        to.length > 64 ||
        to.toSet().length != to.length ||
        to.any((target) => !friends.any((c) => c['id'] == target))) {
      throw const Problem('Check the recipients on your puck.');
    }
    final existing =
        await store.read('$prefix/send/$id') ??
        notes.where((n) => n['id'] == id).firstOrNull;
    if (existing != null) {
      // A retry must identify the same recording and destinations. A matching
      // ID alone is insufficient to retire the only copy on the puck.
      final digest =
          existing['sha'] ??
          (existing['audio'] is String
              ? sha256.convert(base64Decode(existing['audio'])).toString()
              : null);
      if (existing['sender'] != account ||
          digest != spec['sha'] ||
          !listEquals((existing['to'] as List?)?.cast<String>(), to)) {
        throw const Problem('Conflicting voice note. The puck kept its copy.');
      }
    } else {
      if (outbox.length >= 50) {
        throw const Problem('Outbox full. Send or delete queued notes.');
      }
      final data = await transfer.receive(spec, prefix);
      validateWav(data);
      if (uid != account) return;
      final record = {
        'id': id,
        'to': to,
        'audio': base64Encode(data),
        'sha': spec['sha'],
        'state': 'queued',
        'sender': uid,
        'created': now(),
        'seconds': ((data.length - 44) / 32000).ceil(),
      };
      await store.put('$prefix/send/$id', record);
      outbox.add(record);
      notifyListeners();
    }
    await transfer.acknowledge(spec, prefix);
    unawaited(upload());
  }

  Future<void> upload({bool retry = false}) async {
    if (!deliveryEnabled ||
        uid == null ||
        uploading ||
        erasing ||
        signingOut ||
        outbox.isEmpty) {
      return;
    }
    uploading = true;
    notifyListeners();
    try {
      for (final q in [...outbox]) {
        if (q['state'] == 'failed' && !retry) continue;
        final key = '$prefix/send/${q["id"]}';
        try {
          await call('send', {
            'id': q['id'],
            'audio': q['audio'],
            'to': q['to'],
          });
          await store.remove(key);
          outbox.remove(q);
          problem = null;
        } on Problem catch (e) {
          q['state'] = 'failed';
          q['reason'] = e.message;
          await store.put(key, q);
        } catch (_) {
          problem = 'Waiting for internet. Your recording is saved.';
          break;
        }
      }
    } catch (_) {
      problem = 'Check phone storage and retry.';
    } finally {
      uploading = false;
      notifyListeners();
    }
  }

  Future<void> delete(Json note) async {
    if (uploading) {
      throw const Problem('Wait for the current upload to finish.');
    }
    if (outbox.contains(note)) {
      await store.remove('$prefix/send/${note["id"]}');
      outbox.remove(note);
      notifyListeners();
    } else {
      await call('delete', {'id': note['id']});
    }
  }

  Future<void> deliver(Transfers transfer) async {
    final account = uid;
    if (account == null) return;
    for (final n
        in notes
            .where(
              (n) =>
                  n['sender'] != account &&
                  n['state'] == 'accepted' &&
                  n['expires'] > now() &&
                  friends.any((c) => c['id'] == n['sender']),
            )
            .toList()
          ..sort((a, b) => a['created'].compareTo(b['created']))) {
      final id = n['id'];
      final clip = await call('clip', {'id': id});
      if (uid != account) return;
      final audio = base64Decode(clip['audio']);
      validateWav(audio);
      if (sha256.convert(audio).toString() != n['sha']) {
        throw const Problem('Couldn’t verify recording. Retry delivery.');
      }
      await transfer.send('inbox', id, audio, {
        'sender': n['sender'],
        'account': account,
        'created': n['created'],
      });
      await call('receipt', {'id': id, 'state': 'delivered'});
      n['state'] = 'delivered';
    }
  }

  @override
  void dispose() {
    for (final sub in _subs) {
      sub.cancel();
    }
    super.dispose();
  }
}
