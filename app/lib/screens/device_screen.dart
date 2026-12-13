import 'dart:async';

import 'package:flutter/material.dart';
import 'package:flutter_blue_plus/flutter_blue_plus.dart';
import 'package:flutter_colorpicker/flutter_colorpicker.dart';

import '../ble/deeppulse_device.dart';
import '../platform/android_forwarder.dart';

const _ruleNames = {
  'call': ('Llamadas', Icons.call),
  'whatsapp': ('WhatsApp', Icons.chat),
  'slack': ('Slack', Icons.tag),
  'discord': ('Discord', Icons.sports_esports),
  'messenger': ('Messenger', Icons.message),
  'other': ('Otras apps', Icons.apps),
};

class DeviceScreen extends StatefulWidget {
  const DeviceScreen({super.key, required this.device});
  final DeepPulseDevice device;

  @override
  State<DeviceScreen> createState() => _DeviceScreenState();
}

class _DeviceScreenState extends State<DeviceScreen> {
  Map<String, dynamic>? s;
  int _tab = 0;
  Timer? _poll;
  StreamSubscription<BluetoothConnectionState>? _connSub;
  bool _busy = false;

  DeepPulseDevice get dev => widget.device;

  @override
  void initState() {
    super.initState();
    _refresh();
    _poll = Timer.periodic(const Duration(seconds: 4), (_) => _refresh(quiet: true));
    _connSub = dev.device.connectionState.listen((st) {
      if (st == BluetoothConnectionState.disconnected && mounted) {
        _snack('Se perdió la conexión con el DeepPulse');
        Navigator.of(context).pop();
      }
    });
  }

  @override
  void dispose() {
    _poll?.cancel();
    _connSub?.cancel();
    dev.disconnect();
    super.dispose();
  }

  Future<void> _refresh({bool quiet = false}) async {
    if (_busy) return;
    try {
      final st = await dev.state();
      if (mounted) setState(() => s = st);
    } catch (e) {
      if (!quiet) _snack('$e');
    }
  }

  void _snack(String m) =>
      ScaffoldMessenger.of(context).showSnackBar(SnackBar(content: Text(m), duration: const Duration(seconds: 2)));

  Future<void> run(Future<void> Function() f, [String? ok]) async {
    setState(() => _busy = true);
    try {
      await f();
      if (ok != null) _snack(ok);
    } catch (e) {
      _snack('$e');
    } finally {
      _busy = false;
      await _refresh(quiet: true);
    }
  }

  Future<void> set(Map<String, Object?> v, [String ok = 'Guardado']) => run(() => dev.set(v), ok);

  @override
  Widget build(BuildContext context) {
    final pages = s == null
        ? [const Center(child: CircularProgressIndicator())]
        : [_status(), _apps(), _alerts(), _network(), _more()];
    return Scaffold(
      appBar: AppBar(
        title: Text(dev.name),
        actions: [IconButton(onPressed: _refresh, icon: const Icon(Icons.refresh))],
      ),
      body: pages[s == null ? 0 : _tab],
      bottomNavigationBar: NavigationBar(
        selectedIndex: _tab,
        onDestinationSelected: (i) => setState(() => _tab = i),
        destinations: const [
          NavigationDestination(icon: Icon(Icons.dashboard_outlined), label: 'Estado'),
          NavigationDestination(icon: Icon(Icons.palette_outlined), label: 'Apps'),
          NavigationDestination(icon: Icon(Icons.vibration), label: 'Aviso'),
          NavigationDestination(icon: Icon(Icons.wifi), label: 'Red'),
          NavigationDestination(icon: Icon(Icons.settings_outlined), label: 'Ajustes'),
        ],
      ),
    );
  }

  // ------------------------------------------------------------------ status
  Widget _status() {
    final wifi = s!['wifi'] as Map<String, dynamic>;
    final slack = s!['slack'] as Map<String, dynamic>;
    final ota = s!['ota'] as Map<String, dynamic>;
    return ListView(padding: const EdgeInsets.all(16), children: [
      Card(
        child: ListTile(
          leading: const Icon(Icons.blur_circular, size: 40),
          title: Text('Firmware ${s!['fw']}'),
          subtitle: Text('DSD_DeepPulse_ESP v1.0 rev.A · ${s!['charger']}'),
        ),
      ),
      _tile(Icons.bluetooth, 'Bluetooth', '${s!['ble']} · ${s!['bonds']} emparejado(s)'),
      _tile(Icons.wifi, 'WiFi de casa',
          wifi['ssid'] == '' ? 'Sin configurar' : '${wifi['ssid']} · ${_wifiState(wifi['state'])}'),
      _tile(Icons.tag, 'Slack directo', slack['en'] == true ? _slackState(slack) : 'Desactivado'),
      _tile(Icons.system_update, 'Actualizaciones', _otaText(ota)),
      _tile(Icons.schedule, 'Hora',
          s!['time'] == null ? 'Sin hora' : '${s!['time']}${s!['quiet_now'] == true ? ' · silencio' : ''}'),
      const SizedBox(height: 8),
      FilledButton.tonalIcon(
        onPressed: () => run(dev.syncTime, 'Hora actualizada'),
        icon: const Icon(Icons.update),
        label: const Text('Poner en hora'),
      ),
    ]);
  }

  Widget _tile(IconData i, String t, String sub) =>
      Card(child: ListTile(leading: Icon(i), title: Text(t), subtitle: Text(sub)));

  String _wifiState(Object? st) => switch (st) {
        'connected' => 'Conectado',
        'connecting' => 'Conectando…',
        'failed' => 'No conecta',
        _ => 'Apagado',
      };
  String _slackState(Map<String, dynamic> sl) =>
      switch (sl['state']) {
        'connected' => 'Conectado',
        'connecting' => 'Conectando…',
        'auth_error' => 'Token no válido',
        'error' => 'Error, reintentando',
        _ => 'Apagado (necesita WiFi y token)',
      } +
      ((sl['error'] as String?)?.isNotEmpty == true ? ' (${sl['error']})' : '');
  String _otaText(Map<String, dynamic> o) {
    final st = switch (o['state']) {
      'checking' => 'Buscando…',
      'up_to_date' => 'Al día',
      'available' => 'Versión ${o['latest']} disponible',
      'downloading' => 'Descargando ${o['progress']} %',
      'rebooting' => 'Reiniciando…',
      'error' => 'Error: ${o['error']}',
      _ => s!['auto_update'] == true ? 'Automáticas' : 'Manuales',
    };
    return st;
  }

  // ------------------------------------------------------------------ apps
  Widget _apps() {
    final rules = (s!['rules'] as List).cast<Map<String, dynamic>>();
    return ListView(padding: const EdgeInsets.all(16), children: [
      const Text('Color y patrón de cada app. Las apps que no aparecen usan «Otras apps».'),
      const SizedBox(height: 12),
      for (final r in rules) _RuleCard(rule: r, onSave: (v) => set(v), onTest: () => run(() => dev.command('test', {'rule': r['key']}))),
    ]);
  }

  // ------------------------------------------------------------------ alerts
  Widget _alerts() {
    return ListView(padding: const EdgeInsets.all(16), children: [
      _SliderCard(
        title: 'Brillo del LED', icon: Icons.light_mode, value: s!['brightness'], min: 5,
        onChanged: (v) => set({'brightness': v}),
      ),
      Card(
        child: Column(children: [
          SwitchListTile(
            secondary: const Icon(Icons.volume_up),
            title: const Text('Sonido'),
            value: s!['sound'] == true,
            onChanged: (v) => set({'sound': v ? 1 : 0}),
          ),
          _inlineSlider('Volumen', s!['volume'], 10, (v) => set({'volume': v})),
          const Divider(height: 1),
          SwitchListTile(
            secondary: const Icon(Icons.vibration),
            title: const Text('Vibración'),
            value: s!['vibrate'] == true,
            onChanged: (v) => set({'vibrate': v ? 1 : 0}),
          ),
          _inlineSlider('Intensidad', s!['vib'], 10, (v) => set({'vib': v})),
        ]),
      ),
      Card(
        child: Column(children: [
          _outputTile('Salida J2', 'IO5, conector de la placa', 'out_j2'),
          _outputTile('Salida TP4', 'GPIO20, requiere transistor externo', 'out_tp4'),
        ]),
      ),
      Card(
        child: Column(children: [
          SwitchListTile(
            secondary: const Icon(Icons.bedtime),
            title: const Text('Horario de silencio'),
            subtitle: const Text('Solo luz, sin sonido ni vibración'),
            value: s!['quiet_en'] == true,
            onChanged: (v) => set({'quiet_en': v ? 1 : 0}),
          ),
          ListTile(
            title: const Text('Desde'),
            trailing: _hourPicker('quiet_start'),
          ),
          ListTile(
            title: const Text('Hasta'),
            trailing: _hourPicker('quiet_end'),
          ),
        ]),
      ),
      FilledButton.tonalIcon(
        onPressed: () => run(() => dev.command('test', {'rule': 'other'})),
        icon: const Icon(Icons.play_arrow),
        label: const Text('Probar aviso'),
      ),
    ]);
  }

  Widget _inlineSlider(String label, Object? v, int min, ValueChanged<int> save) => Padding(
        padding: const EdgeInsets.symmetric(horizontal: 16),
        child: Row(children: [
          SizedBox(width: 80, child: Text(label)),
          Expanded(child: _LiveSlider(value: (v as num).toInt(), min: min, onDone: save)),
        ]),
      );

  Widget _outputTile(String t, String sub, String key) => ListTile(
        title: Text(t),
        subtitle: Text(sub),
        trailing: DropdownButton<String>(
          value: s![key] as String,
          onChanged: (v) => set({key: v}),
          items: const [
            DropdownMenuItem(value: 'buzzer', child: Text('Buzzer')),
            DropdownMenuItem(value: 'motor', child: Text('Motor')),
            DropdownMenuItem(value: 'none', child: Text('Nada')),
          ],
        ),
      );

  Widget _hourPicker(String key) => DropdownButton<int>(
        value: (s![key] as num).toInt(),
        onChanged: (v) => set({key: v}),
        items: [
          for (var h = 0; h < 24; h++) DropdownMenuItem(value: h, child: Text('${h.toString().padLeft(2, '0')}:00')),
        ],
      );

  // ------------------------------------------------------------------ network
  Widget _network() {
    final wifi = s!['wifi'] as Map<String, dynamic>;
    final slack = s!['slack'] as Map<String, dynamic>;
    return ListView(padding: const EdgeInsets.all(16), children: [
      Card(
        child: Column(crossAxisAlignment: CrossAxisAlignment.stretch, children: [
          ListTile(
            leading: const Icon(Icons.wifi),
            title: const Text('WiFi de casa'),
            subtitle: Text(wifi['ssid'] == ''
                ? 'Solo para Slack directo y actualizaciones'
                : '${wifi['ssid']} · ${_wifiState(wifi['state'])}${wifi['ip'] != '' ? ' · ${wifi['ip']}' : ''}'),
          ),
          Padding(
            padding: const EdgeInsets.fromLTRB(16, 0, 16, 12),
            child: Wrap(spacing: 8, children: [
              FilledButton(onPressed: _chooseWifi, child: const Text('Elegir red')),
              if (wifi['ssid'] != '')
                OutlinedButton(
                    onPressed: () => set({'wifi_ssid': ''}, 'Red olvidada'), child: const Text('Olvidar')),
            ]),
          ),
        ]),
      ),
      Card(
        child: Column(crossAxisAlignment: CrossAxisAlignment.stretch, children: [
          SwitchListTile(
            secondary: const Icon(Icons.tag),
            title: const Text('Slack directo'),
            subtitle: Text(slack['en'] == true ? _slackState(slack) : 'Avisos de Slack por WiFi, sin el teléfono'),
            value: slack['en'] == true,
            onChanged: (v) {
              if (v && wifi['ssid'] == '') {
                _snack('Primero configura el WiFi de casa');
                return;
              }
              if (v && slack['token_set'] != true) {
                _editToken(enable: true);
                return;
              }
              set({'slack_en': v ? 1 : 0});
            },
          ),
          ListTile(
            title: const Text('Token de app (xapp-…)'),
            subtitle: Text(slack['token_set'] == true ? 'Guardado' : 'Sin configurar · guía en docs/slack.md'),
            trailing: const Icon(Icons.edit),
            onTap: () => _editToken(),
          ),
        ]),
      ),
    ]);
  }

  Future<void> _chooseWifi() async {
    final nets = await showModalBottomSheet<String>(
      context: context,
      builder: (_) => _WifiSheet(device: dev),
    );
    if (nets == null || !mounted) return;
    final pass = await _askText('Contraseña de "$nets"', obscure: true, hint: 'Vacía si la red es abierta');
    if (pass == null) return;
    await set({'wifi_ssid': nets, 'wifi_pass': pass}, 'WiFi guardado, conectando…');
  }

  Future<void> _editToken({bool enable = false}) async {
    final t = await _askText('Token de app de Slack', obscure: true, hint: 'xapp-…');
    if (t == null || t.isEmpty) return;
    await set({'slack_token': t.trim(), if (enable) 'slack_en': 1}, 'Token guardado');
  }

  Future<String?> _askText(String title, {bool obscure = false, String? hint}) {
    final c = TextEditingController();
    return showDialog<String>(
      context: context,
      builder: (ctx) => AlertDialog(
        title: Text(title),
        content: TextField(
          controller: c,
          obscureText: obscure,
          autofocus: true,
          decoration: InputDecoration(hintText: hint),
        ),
        actions: [
          TextButton(onPressed: () => Navigator.pop(ctx), child: const Text('Cancelar')),
          FilledButton(onPressed: () => Navigator.pop(ctx, c.text), child: const Text('Guardar')),
        ],
      ),
    );
  }

  // ------------------------------------------------------------------ more
  Widget _more() {
    final ota = s!['ota'] as Map<String, dynamic>;
    return ListView(padding: const EdgeInsets.all(16), children: [
      Card(
        child: Column(children: [
          ListTile(
            leading: const Icon(Icons.system_update),
            title: Text('Firmware ${ota['current']}'),
            subtitle: Text('Última publicada: ${(ota['latest'] as String).isEmpty ? '—' : ota['latest']}\n${_otaText(ota)}'),
            isThreeLine: true,
          ),
          if (ota['state'] == 'downloading')
            Padding(
              padding: const EdgeInsets.symmetric(horizontal: 16),
              child: LinearProgressIndicator(value: (ota['progress'] as num) / 100),
            ),
          SwitchListTile(
            title: const Text('Actualizar automáticamente'),
            subtitle: const Text('Con WiFi de casa y conectado al USB'),
            value: s!['auto_update'] == true,
            onChanged: (v) => set({'auto_update': v ? 1 : 0}),
          ),
          Padding(
            padding: const EdgeInsets.fromLTRB(16, 0, 16, 12),
            child: Row(children: [
              OutlinedButton(
                  onPressed: () => run(() => dev.command('ota_check'), 'Buscando…'), child: const Text('Buscar')),
              const SizedBox(width: 8),
              FilledButton(
                onPressed: ota['state'] == 'available' ? () => run(() => dev.command('ota_install'), 'Instalando…') : null,
                child: const Text('Instalar'),
              ),
            ]),
          ),
        ]),
      ),
      if (AndroidForwarder.supported) _ForwarderCard(device: dev),
      Card(
        child: Column(children: [
          ListTile(
            leading: const Icon(Icons.router),
            title: const Text('Portal WiFi de la placa'),
            subtitle: Text('${s!['ap_ssid']} · ${s!['ap_open'] == true ? 'abierto' : 'con contraseña'}'),
            onTap: () async {
              final p = await _askText('Nueva contraseña del portal (8-64)', obscure: true);
              if (p != null && p.length >= 8) await set({'ap_pass': p});
            },
          ),
          ListTile(
            leading: const Icon(Icons.bluetooth_disabled),
            title: const Text('Olvidar teléfonos emparejados'),
            onTap: () => _confirm('Se borrarán los emparejamientos de la placa. Olvida también DeepPulse en los ajustes de Bluetooth del teléfono.',
                () => run(() => dev.command('forget'))),
          ),
          ListTile(
            leading: const Icon(Icons.restart_alt),
            title: const Text('Reiniciar DeepPulse'),
            onTap: () => _confirm('¿Reiniciar la placa?', () => run(() => dev.command('reboot'))),
          ),
        ]),
      ),
      Padding(
        padding: const EdgeInsets.all(8),
        child: Text(dev.info, style: Theme.of(context).textTheme.bodySmall, textAlign: TextAlign.center),
      ),
    ]);
  }

  void _confirm(String msg, VoidCallback ok) => showDialog(
        context: context,
        builder: (ctx) => AlertDialog(
          content: Text(msg),
          actions: [
            TextButton(onPressed: () => Navigator.pop(ctx), child: const Text('Cancelar')),
            FilledButton(
                onPressed: () {
                  Navigator.pop(ctx);
                  ok();
                },
                child: const Text('Aceptar')),
          ],
        ),
      );
}

/// Slider that only saves when the finger is lifted.
class _LiveSlider extends StatefulWidget {
  const _LiveSlider({required this.value, required this.min, required this.onDone});
  final int value, min;
  final ValueChanged<int> onDone;

  @override
  State<_LiveSlider> createState() => _LiveSliderState();
}

class _LiveSliderState extends State<_LiveSlider> {
  double? _v;

  @override
  Widget build(BuildContext context) {
    final v = _v ?? widget.value.toDouble();
    return Row(children: [
      Expanded(
        child: Slider(
          value: v.clamp(widget.min.toDouble(), 100),
          min: widget.min.toDouble(),
          max: 100,
          divisions: 100 - widget.min,
          label: '${v.round()} %',
          onChanged: (x) => setState(() => _v = x),
          onChangeEnd: (x) {
            widget.onDone(x.round());
            _v = null;
          },
        ),
      ),
      SizedBox(width: 44, child: Text('${v.round()}%', textAlign: TextAlign.end)),
    ]);
  }
}

class _SliderCard extends StatelessWidget {
  const _SliderCard({required this.title, required this.icon, required this.value, required this.min, required this.onChanged});
  final String title;
  final IconData icon;
  final Object? value;
  final int min;
  final ValueChanged<int> onChanged;

  @override
  Widget build(BuildContext context) => Card(
        child: Padding(
          padding: const EdgeInsets.fromLTRB(16, 12, 16, 4),
          child: Column(crossAxisAlignment: CrossAxisAlignment.start, children: [
            Row(children: [Icon(icon), const SizedBox(width: 12), Text(title)]),
            _LiveSlider(value: (value as num).toInt(), min: min, onDone: onChanged),
          ]),
        ),
      );
}

class _RuleCard extends StatefulWidget {
  const _RuleCard({required this.rule, required this.onSave, required this.onTest});
  final Map<String, dynamic> rule;
  final Future<void> Function(Map<String, Object?>) onSave;
  final VoidCallback onTest;

  @override
  State<_RuleCard> createState() => _RuleCardState();
}

class _RuleCardState extends State<_RuleCard> {
  bool _open = false;

  Color get _color => Color(int.parse('ff${widget.rule['color']}', radix: 16));
  String get _k => widget.rule['key'] as String;

  String _hex(Color c) {
    final argb = c.toARGB32();
    return (argb & 0xffffff).toRadixString(16).padLeft(6, '0');
  }

  Future<void> _pickColor() async {
    var picked = _color;
    final ok = await showDialog<bool>(
      context: context,
      builder: (ctx) => AlertDialog(
        title: const Text('Color'),
        content: SingleChildScrollView(
          child: ColorPicker(
            pickerColor: _color,
            onColorChanged: (c) => picked = c,
            enableAlpha: false,
            labelTypes: const [],
          ),
        ),
        actions: [
          TextButton(onPressed: () => Navigator.pop(ctx, false), child: const Text('Cancelar')),
          FilledButton(onPressed: () => Navigator.pop(ctx, true), child: const Text('Guardar')),
        ],
      ),
    );
    if (ok == true) {
      await widget.onSave({'${_k}_color': _hex(picked)});
      widget.onTest();
    }
  }

  Widget _num(String label, String field, int min, int max, int step) {
    final v = (widget.rule[field] as num).toInt();
    return Row(children: [
      Expanded(child: Text(label)),
      IconButton(
          onPressed: v - step >= min ? () => widget.onSave({'${_k}_$field': v - step}) : null,
          icon: const Icon(Icons.remove_circle_outline)),
      SizedBox(width: 48, child: Text('$v', textAlign: TextAlign.center)),
      IconButton(
          onPressed: v + step <= max ? () => widget.onSave({'${_k}_$field': v + step}) : null,
          icon: const Icon(Icons.add_circle_outline)),
    ]);
  }

  @override
  Widget build(BuildContext context) {
    final r = widget.rule;
    final name = _ruleNames[_k] ?? (_k, Icons.notifications);
    final en = r['en'] == true;
    return Card(
      child: Column(children: [
        ListTile(
          leading: GestureDetector(
            onTap: _pickColor,
            child: CircleAvatar(backgroundColor: _color, child: Icon(name.$2, color: Colors.black54)),
          ),
          title: Text(name.$1),
          subtitle: Text('${r['beeps']} × ${r['on']} ms${(r['rep'] as num) > 1 ? ' · ×${r['rep']}' : ''}'),
          trailing: Switch(value: en, onChanged: (v) => widget.onSave({'${_k}_en': v ? 1 : 0})),
          onTap: () => setState(() => _open = !_open),
        ),
        if (_open)
          Padding(
            padding: const EdgeInsets.fromLTRB(16, 0, 8, 8),
            child: Column(children: [
              _num('Pitidos', 'beeps', 1, 10, 1),
              _num('Duración (ms)', 'on', 20, 2000, 20),
              _num('Pausa (ms)', 'gap', 20, 2000, 20),
              _num('Repeticiones', 'rep', 1, 5, 1),
              Align(
                alignment: Alignment.centerRight,
                child: TextButton.icon(onPressed: widget.onTest, icon: const Icon(Icons.play_arrow), label: const Text('Probar')),
              ),
            ]),
          ),
      ]),
    );
  }
}

class _WifiSheet extends StatefulWidget {
  const _WifiSheet({required this.device});
  final DeepPulseDevice device;

  @override
  State<_WifiSheet> createState() => _WifiSheetState();
}

class _WifiSheetState extends State<_WifiSheet> {
  List<Map<String, dynamic>>? _nets;
  String? _error;

  @override
  void initState() {
    super.initState();
    widget.device.command('scan').then((r) {
      if (mounted) setState(() => _nets = (r['networks'] as List).cast<Map<String, dynamic>>());
    }).catchError((Object e) {
      if (mounted) setState(() => _error = '$e');
    });
  }

  @override
  Widget build(BuildContext context) {
    if (_error != null) return Padding(padding: const EdgeInsets.all(24), child: Text(_error!));
    if (_nets == null) {
      return const Padding(
        padding: EdgeInsets.all(32),
        child: Column(mainAxisSize: MainAxisSize.min, children: [
          CircularProgressIndicator(),
          SizedBox(height: 12),
          Text('El DeepPulse está buscando redes…'),
        ]),
      );
    }
    return ListView(shrinkWrap: true, children: [
      const ListTile(title: Text('Redes que ve el DeepPulse (2,4 GHz)')),
      for (final n in _nets!)
        ListTile(
          leading: Icon(n['open'] == true ? Icons.wifi : Icons.wifi_lock),
          title: Text(n['ssid'] as String),
          trailing: Text('${n['rssi']} dBm'),
          onTap: () => Navigator.pop(context, n['ssid'] as String),
        ),
    ]);
  }
}

class _ForwarderCard extends StatefulWidget {
  const _ForwarderCard({required this.device});
  final DeepPulseDevice device;

  @override
  State<_ForwarderCard> createState() => _ForwarderCardState();
}

class _ForwarderCardState extends State<_ForwarderCard> with WidgetsBindingObserver {
  bool _access = false;
  String? _target;
  int _count = 0;

  @override
  void initState() {
    super.initState();
    WidgetsBinding.instance.addObserver(this);
    _load();
  }

  @override
  void dispose() {
    WidgetsBinding.instance.removeObserver(this);
    super.dispose();
  }

  @override
  void didChangeAppLifecycleState(AppLifecycleState state) {
    if (state == AppLifecycleState.resumed) _load(); // back from the settings screen
  }

  Future<void> _load() async {
    final a = await AndroidForwarder.hasAccess();
    final t = await AndroidForwarder.target();
    final c = await AndroidForwarder.forwardedCount();
    if (!mounted) return;
    setState(() {
      _access = a;
      _target = t;
      _count = c;
    });
  }

  @override
  Widget build(BuildContext context) {
    final mine = _target == widget.device.id;
    return Card(
      child: Column(children: [
        SwitchListTile(
          secondary: const Icon(Icons.notifications_active),
          title: const Text('Reenviar notificaciones de Android'),
          subtitle: Text(!_access
              ? 'Falta el permiso de acceso a notificaciones'
              : mine
                  ? 'Activo · $_count reenviadas. Solo se envía la app y la categoría, nunca el texto.'
                  : 'Desactivado'),
          value: _access && mine,
          onChanged: (v) async {
            if (v && !_access) {
              await AndroidForwarder.openAccessSettings();
              return;
            }
            await AndroidForwarder.setTarget(v ? widget.device.id : null);
            _load();
          },
        ),
      ]),
    );
  }
}
