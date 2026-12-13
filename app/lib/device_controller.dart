import 'dart:async';

import 'package:flutter/foundation.dart';

import 'ble/dp_link.dart';

/// Holds the board state and talks to it. Changes are applied to the local
/// copy first, so switches and sliders react at once, then sent to the board
/// and confirmed by the next poll.
class DeviceController extends ChangeNotifier {
  DeviceController(this.link, {required this.onMessage});

  final DpLink link;
  final void Function(String message) onMessage;

  Map<String, dynamic>? state;
  bool busy = false;
  Timer? _poll;
  bool _disposed = false;

  void start() {
    refresh();
    _poll = Timer.periodic(const Duration(seconds: 3), (_) => refresh(quiet: true));
  }

  @override
  void dispose() {
    _disposed = true;
    _poll?.cancel();
    super.dispose();
  }

  void _notify() {
    if (!_disposed) notifyListeners();
  }

  Future<void> refresh({bool quiet = false}) async {
    if (busy) return;
    try {
      final st = await link.state();
      if (busy) return; // a change started meanwhile: keep its optimistic copy
      state = st;
      _notify();
    } catch (e) {
      if (!quiet) onMessage('$e');
    }
  }

  /// Runs [action] against the board, then refreshes the state.
  Future<bool> run(Future<void> Function() action, {String? ok}) async {
    busy = true;
    _notify();
    var success = false;
    try {
      await action();
      success = true;
      if (ok != null) onMessage(ok);
    } catch (e) {
      onMessage('No se pudo: $e');
    } finally {
      busy = false;
      await refresh(quiet: true);
    }
    return success;
  }

  Future<bool> set(Map<String, Object?> values, {String? ok}) {
    _applyLocal(values);
    return run(() => link.set(values), ok: ok);
  }

  Future<bool> command(String cmd, {Map<String, Object?> args = const {}, String? ok}) =>
      run(() => link.command(cmd, args), ok: ok);

  void _applyLocal(Map<String, Object?> values) {
    final s = state;
    if (s == null) return;
    final rules = (s['rules'] as List).cast<Map<String, dynamic>>();
    for (final e in values.entries) {
      final rule = rules.where((r) => e.key.startsWith('${r['key']}_')).firstOrNull;
      if (rule != null) {
        final f = e.key.substring((rule['key'] as String).length + 1);
        rule[f] = f == 'en' ? e.value == 1 : f == 'color' ? '${e.value}' : e.value;
      } else if (e.key == 'slack_en') {
        (s['slack'] as Map)['en'] = e.value == 1;
      } else if (e.key == 'wifi_en') {
        (s['wifi'] as Map)['en'] = e.value == 1;
      } else if (s.containsKey(e.key)) {
        final old = s[e.key];
        s[e.key] = old is bool ? e.value == 1 : e.value;
      }
    }
    _notify();
  }

  // ------------------------------------------------------------------ getters
  Map<String, dynamic> get s => state!;
  Map<String, dynamic> get wifi => (s['wifi'] as Map).cast<String, dynamic>();
  Map<String, dynamic> get slack => (s['slack'] as Map).cast<String, dynamic>();
  Map<String, dynamic> get ota => (s['ota'] as Map).cast<String, dynamic>();
  List<Map<String, dynamic>> get rules => (s['rules'] as List).cast<Map<String, dynamic>>();
  bool flag(String k) => s[k] == true;
  int intOf(String k) => (s[k] as num).toInt();
}
