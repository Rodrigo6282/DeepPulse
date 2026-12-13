import 'dart:async';

import 'dp_link.dart';

/// A simulated DeepPulse, so the app can be explored without a board.
/// Behaves like firmware 0.4.x: same commands, same state JSON.
class DemoLink implements DpLink {
  DemoLink() {
    _state = {
      'ok': true,
      'fw': '0.4.2',
      'hw': 'revA',
      'ap_ssid': 'DeepPulse-DEMO',
      'portal': false,
      'ble': 'Este teléfono',
      'bonds': 1,
      'charger': 'CHARGING',
      'time': _now(),
      'quiet_now': false,
      'brightness': 80,
      'sound': true,
      'volume': 70,
      'vibrate': true,
      'vib': 60,
      'out_j2': 'buzzer',
      'out_tp4': 'none',
      'quiet_en': true,
      'quiet_start': 22,
      'quiet_end': 7,
      'tz': DateTime.now().timeZoneOffset.inMinutes,
      'ap_open': false,
      'wifi': {'en': true, 'ssid': 'Casa', 'pass_set': true, 'state': 'connected', 'ip': '192.168.1.23', 'rssi': -58},
      'slack': {'en': true, 'token_set': true, 'state': 'connected', 'error': ''},
      'auto_update': true,
      'ota': {'state': 'available', 'current': '0.4.2', 'latest': '0.4.3', 'progress': 0, 'error': ''},
      'rules': [
        _rule('call', 'ff0000', 3, 300, 300, 3),
        _rule('whatsapp', '00ff00', 2, 100, 120, 1),
        _rule('slack', 'c800ff', 1, 1000, 100, 1),
        _rule('discord', '3c3cff', 3, 60, 80, 1),
        _rule('messenger', '00a0ff', 2, 250, 150, 1),
        _rule('other', 'ffb000', 1, 300, 100, 1, en: false),
      ],
    };
  }

  late final Map<String, dynamic> _state;
  final _conn = StreamController<bool>.broadcast();
  Timer? _ota;

  static Map<String, dynamic> _rule(String k, String c, int b, int on, int gap, int rep, {bool en = true}) =>
      {'key': k, 'en': en, 'color': c, 'beeps': b, 'on': on, 'gap': gap, 'rep': rep};

  static String _now() {
    final n = DateTime.now();
    return '${n.hour.toString().padLeft(2, '0')}:${n.minute.toString().padLeft(2, '0')}';
  }

  @override
  String get name => 'DeepPulse (demo)';
  @override
  String get id => '00:00:00:00:00:00';
  @override
  String get info => 'DeepPulse fw 0.4.2 proto 2 hw revA · modo demostración';
  @override
  bool get isDemo => true;
  @override
  Stream<bool> get connection => _conn.stream;

  Future<void> _lag() => Future.delayed(const Duration(milliseconds: 180));

  @override
  Future<Map<String, dynamic>> state() async {
    await _lag();
    _state['time'] = _now();
    return _copy(_state);
  }

  static Map<String, dynamic> _copy(Map<String, dynamic> m) => {
        for (final e in m.entries)
          e.key: e.value is Map
              ? _copy((e.value as Map).cast<String, dynamic>())
              : e.value is List
                  ? [for (final x in e.value as List) x is Map ? _copy(x.cast<String, dynamic>()) : x]
                  : e.value,
      };

  @override
  Future<void> set(Map<String, Object?> values) async {
    await _lag();
    final rules = (_state['rules'] as List).cast<Map<String, dynamic>>();
    for (final e in values.entries) {
      final k = e.key;
      final v = e.value;
      final rule = rules.where((r) => k.startsWith('${r['key']}_')).firstOrNull;
      if (rule != null) {
        final f = k.substring((rule['key'] as String).length + 1);
        rule[f] = f == 'en' ? (v == 1 || v == true) : f == 'color' ? '$v' : int.parse('$v');
        continue;
      }
      switch (k) {
        case 'wifi_ssid':
          _state['wifi'] = {
            'en': (_state['wifi'] as Map)['en'],
            'ssid': '$v',
            'pass_set': values['wifi_pass'] != null && '${values['wifi_pass']}'.isNotEmpty,
            'state': '$v'.isEmpty ? 'off' : 'connected',
            'ip': '$v'.isEmpty ? '' : '192.168.1.23',
            'rssi': '$v'.isEmpty ? 0 : -60,
          };
        case 'wifi_pass':
          break;
        case 'wifi_en':
          final on = v == 1 || v == true;
          final w = _state['wifi'] as Map;
          final has = (w['ssid'] as String).isNotEmpty;
          w['en'] = on;
          w['state'] = on && has ? 'connected' : 'off';
          w['ip'] = on && has ? '192.168.1.23' : '';
          w['rssi'] = on && has ? -58 : 0;
          final sl = _state['slack'] as Map;
          sl['state'] = on && sl['en'] == true && sl['token_set'] == true ? 'connected' : 'off';
        case 'slack_token':
          (_state['slack'] as Map)['token_set'] = '$v'.isNotEmpty;
        case 'slack_en':
          final on = v == 1 || v == true;
          final sl = _state['slack'] as Map;
          sl['en'] = on;
          sl['state'] = on && sl['token_set'] == true ? 'connected' : 'off';
        case 'sound' || 'vibrate' || 'quiet_en' || 'auto_update' || 'ap_open':
          _state[k] = v == 1 || v == true;
        case 'out_j2' || 'out_tp4':
          _state[k] = '$v';
        case 'ap_pass':
          break;
        default:
          if (_state.containsKey(k)) _state[k] = int.tryParse('$v') ?? v;
      }
    }
  }

  @override
  Future<Map<String, dynamic>> command(String cmd, [Map<String, Object?> args = const {}]) async {
    await _lag();
    final ota = _state['ota'] as Map<String, dynamic>;
    switch (cmd) {
      case 'get':
        return state();
      case 'set':
        await set(args);
      case 'scan':
        await Future.delayed(const Duration(milliseconds: 1200));
        return {
          'ok': true,
          'networks': [
            {'ssid': 'Casa', 'rssi': -52, 'open': false},
            {'ssid': 'Casa_Invitados', 'rssi': -64, 'open': true},
            {'ssid': 'Oficina', 'rssi': -71, 'open': false},
            {'ssid': 'Vecino 2.4G', 'rssi': -84, 'open': false},
          ],
        };
      case 'ota_check':
        ota['state'] = 'available';
      case 'ota_install':
        _ota?.cancel();
        ota['state'] = 'downloading';
        ota['progress'] = 0;
        _ota = Timer.periodic(const Duration(milliseconds: 400), (t) {
          final p = (ota['progress'] as int) + 5;
          if (p >= 100) {
            t.cancel();
            ota
              ..['state'] = 'up_to_date'
              ..['current'] = ota['latest']
              ..['progress'] = 0;
            _state['fw'] = ota['latest'];
          } else {
            ota['progress'] = p;
          }
        });
      default:
        break; // test, time, forget, reboot: nothing to simulate
    }
    return {'ok': true};
  }

  @override
  Future<void> syncTime() async => _lag();

  @override
  Future<void> disconnect() async {
    _ota?.cancel();
    await _conn.close();
  }
}
