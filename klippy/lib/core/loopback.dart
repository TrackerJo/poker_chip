import 'dart:async';
import 'dart:convert';
import 'dart:io';
import 'package:flutter/foundation.dart';
import 'link.dart';
import 'store.dart';

/// Explicit debug-only fixture for devices without a Bluetooth radio.
class Loopback extends Link {
  Loopback({this.port = 8754});
  final int port;
  Socket? socket;
  final pending = <String, Completer<Json>>{};
  void _failPending() {
    for (final c in pending.values) {
      if (!c.isCompleted) {
        c.completeError(
          const Problem('Puck disconnected. Reconnect to resume.'),
        );
      }
    }
    pending.clear();
  }

  @override
  Future<List<Nearby>> scan() async => [
    (id: 'local-simulator', name: 'My puck'),
  ];
  @override
  Future<void> connect(String id) async {
    if (!kDebugMode) throw const Problem('Requires a debug build.');
    await close();
    final s = socket = await Socket.connect(
      Platform.isAndroid ? '10.0.2.2' : '127.0.0.1',
      port,
      timeout: const Duration(seconds: 4),
    );
    s
        .expand<int>((v) => v)
        .transform(FrameDecoder())
        .listen(
          (message) {
            final c = pending.remove(message['seq']);
            if (message['error'] != null) {
              c?.completeError(Problem(message['error']));
            } else {
              c?.complete(message);
            }
          },
          onError: (_) => s.destroy(),
          onDone: () {
            if (s == socket) {
              socket = null;
              _failPending();
              onDrop?.call();
            }
          },
        );
  }

  @override
  Future<Json> call(String op, [Json args = const {}]) async {
    final active = socket;
    if (active == null) throw const Problem('Reconnect your puck.');
    final id = newId();
    active.add(
      utf8.encode('${jsonEncode({...args, "v": 1, "op": op, "seq": id})}\n'),
    );
    final c = pending[id] = Completer<Json>();
    try {
      return await c.future.timeout(Duration(seconds: op == 'hello' ? 60 : 18));
    } finally {
      pending.remove(id);
    }
  }

  @override
  Future<void> close() async {
    socket?.destroy();
    socket = null;
    _failPending();
  }
}
