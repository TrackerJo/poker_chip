import 'dart:async';
import 'dart:convert';
import 'dart:io';
import 'dart:math';
import 'dart:typed_data';

import 'package:crypto/crypto.dart';
import 'package:device_info_plus/device_info_plus.dart';
import 'package:flutter_blue_plus/flutter_blue_plus.dart';
import 'package:permission_handler/permission_handler.dart';

import 'store.dart';

typedef Nearby = ({String id, String name});

abstract class Link {
  void Function()? onDrop;
  void Function()? onHint;
  Future<List<Nearby>> scan();
  Future<void> connect(String id);
  Future<Json> call(String op, [Json args = const {}]);
  Future<void> close();
}

class BluetoothLink extends Link {
  static final service = Guid('574b0001-09af-4430-ad21-bd9c41ef639a');
  static final rx = Guid('574b0002-09af-4430-ad21-bd9c41ef639a');
  static final tx = Guid('574b0003-09af-4430-ad21-bd9c41ef639a');
  BluetoothDevice? _device;
  BluetoothCharacteristic? _write;
  StreamSubscription? _values, _connection;
  final _waiting = <String, Completer<Json>>{};
  Future<void> _writes = Future.value();

  Future<void> _ready() async {
    if (Platform.isAndroid) {
      final api = (await DeviceInfoPlugin().androidInfo).version.sdkInt;
      final permissions = api >= 31
          ? [Permission.bluetoothScan, Permission.bluetoothConnect]
          : [Permission.locationWhenInUse];
      if ((await permissions.request()).values.any((s) => !s.isGranted)) {
        throw const Problem(
          'Allow nearby devices in Settings. Older phones also need location access.',
        );
      }
    }
    final state = await FlutterBluePlus.adapterState
        .firstWhere((s) => s != BluetoothAdapterState.unknown)
        .timeout(
          const Duration(seconds: 8),
          onTimeout: () => BluetoothAdapterState.unavailable,
        );
    if (state == BluetoothAdapterState.unauthorized) {
      throw const Problem('Allow Bluetooth for Klippy in Settings.');
    }
    if (state != BluetoothAdapterState.on) {
      throw const Problem('Turn on Bluetooth, then try again.');
    }
  }

  @override
  Future<List<Nearby>> scan() async {
    await _ready();
    final found = <String, Nearby>{};
    final sub = FlutterBluePlus.onScanResults.listen((results) {
      for (final r in results) {
        final id = r.device.remoteId.str;
        found[id] = (
          id: id,
          name: r.advertisementData.advName.isEmpty
              ? 'Klippy puck'
              : r.advertisementData.advName,
        );
      }
    });
    try {
      await FlutterBluePlus.startScan(
        withServices: [service],
        timeout: const Duration(seconds: 6),
      );
      await FlutterBluePlus.isScanning.firstWhere((v) => !v);
      return found.values.toList();
    } finally {
      await sub.cancel();
      await FlutterBluePlus.stopScan();
    }
  }

  @override
  Future<void> connect(String id) async {
    await close();
    await _ready();
    final d = _device = BluetoothDevice.fromId(id);
    await d.connect(timeout: const Duration(seconds: 12), mtu: 247);
    _connection = d.connectionState
        .where((s) => s == BluetoothConnectionState.disconnected)
        .listen((_) {
          _fail();
          onDrop?.call();
        });
    final services = await d.discoverServices();
    final chars = services
        .where((s) => s.uuid == service)
        .expand((s) => s.characteristics);
    _write = chars.where((c) => c.uuid == rx).firstOrNull;
    final notify = chars.where((c) => c.uuid == tx).firstOrNull;
    if (notify == null || _write == null) {
      throw const Problem('This puck needs compatible firmware.');
    }
    _values = notify.onValueReceived
        .expand<int>((chunk) => chunk)
        .transform(FrameDecoder())
        .listen(
          (msg) {
            if (msg['hint'] == true) {
              onHint?.call();
              return;
            }
            final c = _waiting.remove(msg['seq']);
            if (c == null) return;
            if (msg['error'] != null) {
              c.completeError(Problem(msg['error'].toString()));
            } else {
              c.complete(msg);
            }
          },
          onError: (_) {
            _fail();
            onDrop?.call();
          },
        );
    await notify.setNotifyValue(true);
  }

  @override
  Future<Json> call(String op, [Json args = const {}]) async {
    final characteristic = _write;
    if (characteristic == null) throw const Problem('Reconnect your puck.');
    final id = newId();
    final bytes = utf8.encode(
      '${jsonEncode({...args, "op": op, "seq": id, "v": 1})}\n',
    );
    if (bytes.length > 16384) {
      throw const Problem('Message too large for the puck.');
    }
    final result = _waiting[id] = Completer<Json>();
    _writes = _writes
        .then((_) async {
          final size = min(244, max(20, characteristic.device.mtuNow - 3));
          for (var offset = 0; offset < bytes.length; offset += size) {
            if (!_waiting.containsKey(id)) return;
            await characteristic.write(
              bytes.sublist(offset, min(offset + size, bytes.length)),
              timeout: 8,
            );
          }
        })
        .catchError((Object error) {
          _waiting
              .remove(id)
              ?.completeError(
                const Problem('Bluetooth write failed. Reconnect to resume.'),
              );
        });
    try {
      return await result.future.timeout(
        Duration(seconds: op == 'hello' ? 60 : 18),
      );
    } finally {
      _waiting.remove(id);
    }
  }

  void _fail() {
    _write = null;
    for (final c in _waiting.values) {
      c.completeError(const Problem('Puck disconnected. Reconnect to resume.'));
    }
    _waiting.clear();
  }

  @override
  Future<void> close() async {
    await _connection?.cancel();
    await _values?.cancel();
    _fail();
    final old = _device;
    _device = null;
    await old?.disconnect();
  }
}

class FrameDecoder extends StreamTransformerBase<int, Json> {
  @override
  Stream<Json> bind(Stream<int> stream) async* {
    final buffer = <int>[];
    await for (final b in stream) {
      if (b == 10) {
        final message = jsonDecode(utf8.decode(buffer)) as Json;
        buffer.clear();
        if (message['v'] != 1) {
          throw const Problem('Incompatible puck firmware.');
        }
        yield message;
      } else {
        if (buffer.length >= 16384) throw const FormatException('Frame limit');
        buffer.add(b);
      }
    }
  }
}

class Transfers {
  Transfers(this.link, this.store, this.progress);
  final Link link;
  final Store store;
  final void Function(double value) progress;
  static const chunk = 3072;
  Future<Json> send(
    String kind,
    String id,
    Uint8List bytes, [
    Json metadata = const {},
  ]) async {
    if (bytes.length > maxAudio) throw const Problem('Too large for the puck.');
    final digest = sha256.convert(bytes).toString();
    final spec = {
      'id': id,
      'kind': kind,
      'size': bytes.length,
      'sha': digest,
      ...metadata,
    };
    final start = await link.call('begin', spec);
    var offset = start['offset'] as int;
    if (offset < 0 || offset > bytes.length) {
      throw const Problem('Invalid transfer offset.');
    }
    while (offset < bytes.length) {
      final end = min(offset + chunk, bytes.length);
      final response = await link.call('write', {
        'id': id,
        'offset': offset,
        'data': base64Encode(bytes.sublist(offset, end)),
      });
      if (response['offset'] != end) {
        throw const Problem('Incomplete transfer. Retry to resume.');
      }
      offset = end;
      progress(offset / bytes.length);
    }
    final result = await link.call('commit', spec);
    if (result['sha'] != digest) {
      throw const Problem('The puck could not verify this transfer.');
    }
    return result;
  }

  Future<Uint8List> receive(Json spec, String prefix) async {
    final id = spec['id'] as String;
    final size = spec['size'] as int;
    if (size <= 0 ||
        size > maxAudio ||
        !RegExp(r'^[a-zA-Z0-9_-]{1,128}$').hasMatch(id)) {
      throw const Problem('Invalid transfer. Check puck storage and firmware.');
    }
    final key = '$prefix/partial/$id/';
    final bytes = BytesBuilder();
    while (bytes.length < size) {
      final offset = bytes.length;
      final slot = '$key$offset';
      final cached = await store.read(slot);
      final part =
          cached ??
          await link.call('read', {'id': id, 'offset': offset, 'limit': chunk});
      final data = base64Decode(part['data']);
      if (data.isEmpty ||
          data.length > chunk ||
          data.length + offset > size ||
          part['offset'] != offset) {
        throw const Problem('Invalid transfer block. Retry sync.');
      }
      if (cached == null) await store.put(slot, part);
      bytes.add(data);
      progress(bytes.length / size);
    }
    final data = bytes.takeBytes();
    if (sha256.convert(data).toString() != spec['sha']) {
      await store.clear(key);
      throw const Problem('Verification failed. Retry to fetch a fresh copy.');
    }
    return data;
  }

  Future<void> acknowledge(Json spec, String prefix) async {
    await link.call('saved', {'id': spec['id'], 'sha': spec['sha']});
    await store.clear('$prefix/partial/${spec["id"]}/');
  }
}
