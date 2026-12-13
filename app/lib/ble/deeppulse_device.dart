import 'dart:async';
import 'dart:convert';

import 'package:flutter_blue_plus/flutter_blue_plus.dart';

import 'dp_link.dart';

/// UUIDs of the DeepPulse GATT service (docs/ble_protocol.md).
class DpUuids {
  static String _u(String x) => 'd5e000$x-5d1c-4b6e-9f2a-3c7d8e0b1a42';
  static final service = Guid(_u('01'));
  static final notify = Guid(_u('02'));
  static final info = Guid(_u('03'));
  static final control = Guid(_u('04'));
  static final response = Guid(_u('05'));
}

class DpException implements Exception {
  DpException(this.message);
  final String message;
  @override
  String toString() => message;
}

/// One connected DeepPulse. Commands go to the Control characteristic as
/// "<cmd> <form args>" and the JSON answer comes back on Response, split into
/// notifications and terminated with '\n' (docs/config_api.md).
class DeepPulseDevice implements DpLink {
  DeepPulseDevice(this.device);

  final BluetoothDevice device;
  BluetoothCharacteristic? _control;
  BluetoothCharacteristic? _response;
  StreamSubscription<List<int>>? _respSub;
  final _buffer = <int>[];
  Completer<Map<String, dynamic>>? _pending;
  Future<void> _queue = Future.value();
  @override
  String info = '';

  @override
  bool get isDemo => false;

  @override
  Stream<bool> get connection =>
      device.connectionState.map((s) => s == BluetoothConnectionState.connected);

  @override
  String get name => device.platformName.isEmpty ? 'DeepPulse' : device.platformName;
  @override
  String get id => device.remoteId.str;

  Future<void> connect() async {
    await device.connect(timeout: const Duration(seconds: 15), autoConnect: false);
    try {
      await device.requestMtu(247);
    } catch (_) {
      // iOS negotiates the MTU by itself.
    }
    final services = await device.discoverServices();
    final svc = services.where((s) => s.uuid == DpUuids.service).firstOrNull;
    if (svc == null) {
      throw DpException('Este dispositivo no es un DeepPulse');
    }
    for (final c in svc.characteristics) {
      if (c.uuid == DpUuids.control) _control = c;
      if (c.uuid == DpUuids.response) _response = c;
      if (c.uuid == DpUuids.info) {
        info = utf8.decode(await c.read(), allowMalformed: true);
      }
    }
    if (_control == null || _response == null) {
      throw DpException('El firmware del DeepPulse es antiguo: actualízalo a 0.4.0 o superior');
    }
    // Subscribing triggers pairing on first use (the characteristics need an encrypted link).
    _respSub = _response!.onValueReceived.listen(_onChunk);
    device.cancelWhenDisconnected(_respSub!);
    await _response!.setNotifyValue(true);
  }

  @override
  Future<void> disconnect() async {
    await _respSub?.cancel();
    await device.disconnect();
  }

  void _onChunk(List<int> data) {
    _buffer.addAll(data);
    final end = _buffer.indexOf(0x0a);
    if (end < 0) return;
    final text = utf8.decode(_buffer.sublist(0, end), allowMalformed: true);
    _buffer.removeRange(0, end + 1);
    final p = _pending;
    _pending = null;
    if (p == null || p.isCompleted) return;
    try {
      p.complete(jsonDecode(text) as Map<String, dynamic>);
    } catch (e) {
      p.completeError(DpException('Respuesta no válida'));
    }
  }

  static String encodeArgs(Map<String, Object?> args) => args.entries
      .where((e) => e.value != null)
      .map((e) => '${Uri.encodeQueryComponent(e.key)}=${Uri.encodeQueryComponent('${e.value}')}')
      .join('&');

  /// Sends one command. Commands are serialized: the device handles one at a time.
  @override
  Future<Map<String, dynamic>> command(String cmd, [Map<String, Object?> args = const {}]) {
    final run = _queue.then((_) => _send(cmd, encodeArgs(args)));
    _queue = run.then((_) {}, onError: (_) {});
    return run;
  }

  Future<Map<String, dynamic>> _send(String cmd, String args) async {
    final req = args.isEmpty ? cmd : '$cmd $args';
    final bytes = utf8.encode(req);
    if (bytes.length > 512) {
      throw DpException('Petición demasiado larga');
    }
    _buffer.clear();
    final completer = Completer<Map<String, dynamic>>();
    _pending = completer;
    for (var attempt = 0;; attempt++) {
      try {
        // Long writes (prepared writes) are handled by the BLE stack when needed.
        await _control!.write(bytes, withoutResponse: false, allowLongWrite: bytes.length > 240);
        break;
      } catch (e) {
        if (attempt >= 3) rethrow; // "busy": the device is still answering a previous request
        await Future.delayed(const Duration(milliseconds: 300));
      }
    }
    final res = await completer.future.timeout(const Duration(seconds: 15),
        onTimeout: () => throw DpException('El DeepPulse no responde'));
    if (res['ok'] != true) {
      throw DpException('${res['error'] ?? 'error'}');
    }
    return res;
  }

  @override
  Future<Map<String, dynamic>> state() => command('get');

  /// "set" with automatic splitting when the request would exceed 512 bytes.
  @override
  Future<void> set(Map<String, Object?> values) async {
    var batch = <String, Object?>{};
    for (final e in values.entries) {
      final next = {...batch, e.key: e.value};
      if (utf8.encode('set ${encodeArgs(next)}').length > 500 && batch.isNotEmpty) {
        await command('set', batch);
        batch = {e.key: e.value};
      } else {
        batch = next;
      }
    }
    if (batch.isNotEmpty) await command('set', batch);
  }

  @override
  Future<void> syncTime() {
    final now = DateTime.now();
    return command('time', {
      'epoch': now.millisecondsSinceEpoch ~/ 1000,
      'tz': now.timeZoneOffset.inMinutes,
    });
  }
}
