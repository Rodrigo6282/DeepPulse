import 'package:flutter/material.dart';
import 'package:flutter/services.dart';

import '../../device_controller.dart';
import '../../ui/labels.dart';
import '../../ui/theme.dart';
import '../../ui/widgets.dart';

class NetworkTab extends StatelessWidget {
  const NetworkTab({super.key, required this.c});
  final DeviceController c;

  @override
  Widget build(BuildContext context) {
    final w = c.wifi;
    final ws = wifiStatus(w);
    final hasWifi = (w['ssid'] as String).isNotEmpty;
    // Firmware 0.4.2 and older have no WiFi switch ('en' missing).
    final canSwitch = w.containsKey('en');
    final wifiOn = w['en'] != false;
    final sl = c.slack;
    final ss = slackStatus(sl);
    return TabScroll(children: [
      const SectionHeader('Conexión',
          subtitle: 'El WiFi de casa sirve para las actualizaciones y para recibir Slack sin el teléfono.'),

      // -------------------------------------------------------------- WiFi
      DpCard(
        child: Column(crossAxisAlignment: CrossAxisAlignment.stretch, children: [
          if (canSwitch) ...[
            SwitchRow(
              icon: wifiOn ? Icons.wifi_rounded : Icons.wifi_off_rounded,
              title: 'WiFi',
              subtitle: wifiOn
                  ? 'Apágalo para que la batería dure más'
                  : 'Apagado para ahorrar batería. Sin Slack directo ni actualizaciones',
              value: wifiOn,
              color: DpColors.ok,
              onChanged: (v) => c.set({'wifi_en': v ? 1 : 0}, ok: v ? 'WiFi encendido' : 'WiFi apagado'),
            ),
            const Divider(height: 28),
          ],
          Row(children: [
            IconBadge(Icons.wifi_rounded, color: hasWifi ? ws.color : DpColors.muted, size: 48),
            const SizedBox(width: 14),
            Expanded(
              child: Column(crossAxisAlignment: CrossAxisAlignment.start, children: [
                const Text('WiFi de casa', style: TextStyle(color: DpColors.muted, fontSize: 13)),
                const SizedBox(height: 2),
                Text(hasWifi ? w['ssid'] as String : 'Sin configurar',
                    style: const TextStyle(fontSize: 19, fontWeight: FontWeight.w800)),
              ]),
            ),
            if (w['state'] == 'connected') SignalBars((w['rssi'] as num).toInt(), color: DpColors.ok),
          ]),
          const SizedBox(height: 14),
          Row(children: [
            StatusPill(ws.label, color: ws.color),
            if ((w['ip'] as String).isNotEmpty) ...[
              const SizedBox(width: 8),
              Text('IP ${w['ip']}', style: const TextStyle(color: DpColors.muted, fontSize: 12.5)),
            ],
          ]),
          if (w['state'] == 'failed') ...[
            const SizedBox(height: 10),
            const Text('Revisa la contraseña. DeepPulse solo se conecta a redes de 2,4 GHz.',
                style: TextStyle(color: DpColors.bad, fontSize: 13)),
          ],
          const SizedBox(height: 16),
          Row(children: [
            Expanded(
              child: GradientButton(
                label: hasWifi ? 'Cambiar red' : 'Configurar WiFi',
                icon: Icons.wifi_find_rounded,
                onPressed: () => showModalBottomSheet(
                  context: context,
                  isScrollControlled: true,
                  useSafeArea: true,
                  builder: (_) => _WifiSheet(c: c),
                ),
              ),
            ),
            if (hasWifi) ...[
              const SizedBox(width: 10),
              SizedBox(
                height: 54,
                child: OutlinedButton(
                  onPressed: () => _confirm(context, '¿Olvidar la red "${w['ssid']}"?',
                      'Slack directo y las actualizaciones dejarán de funcionar hasta que configures otra red.',
                      () => c.set({'wifi_ssid': ''}, ok: 'Red olvidada')),
                  child: const Text('Olvidar'),
                ),
              ),
            ],
          ]),
        ]),
      ),

      // ------------------------------------------------------------- Slack
      DpCard(
        child: Column(crossAxisAlignment: CrossAxisAlignment.stretch, children: [
          SwitchRow(
            icon: Icons.tag_rounded,
            title: 'Slack directo',
            subtitle: 'Avisos de Slack por WiFi, aunque el teléfono no esté cerca',
            value: sl['en'] == true,
            color: const Color(0xFFC800FF),
            onChanged: (v) {
              if (v && !hasWifi) {
                c.onMessage('Primero configura el WiFi de casa');
                return;
              }
              if (v && !wifiOn) {
                c.onMessage('Primero enciende el WiFi');
                return;
              }
              if (v && sl['token_set'] != true) {
                _openToken(context, enable: true);
                return;
              }
              c.set({'slack_en': v ? 1 : 0});
            },
          ),
          const SizedBox(height: 14),
          Row(children: [
            StatusPill(ss.label, color: ss.color),
            const Spacer(),
            TextButton.icon(
              onPressed: () => _openToken(context),
              icon: Icon(sl['token_set'] == true ? Icons.key_rounded : Icons.add_rounded, size: 18),
              label: Text(sl['token_set'] == true ? 'Cambiar token' : 'Añadir token'),
            ),
          ]),
          if (sl['state'] == 'auth_error') ...[
            const SizedBox(height: 6),
            Text(
              sl['error'] == 'missing_scope'
                  ? 'Al token le falta el permiso connections:write. Genera otro con ese permiso.'
                  : 'Slack rechazó el token. Comprueba que empieza por xapp- y que no está revocado.',
              style: const TextStyle(color: DpColors.bad, fontSize: 13),
            ),
          ],
          if (sl['en'] == true && sl['state'] == 'connected') ...[
            const SizedBox(height: 6),
            const Text('Mientras Slack directo está conectado, se ignoran los avisos de Slack del teléfono para no avisar dos veces.',
                style: TextStyle(color: DpColors.muted, fontSize: 12.5)),
          ],
        ]),
      ),
    ]);
  }

  void _openToken(BuildContext context, {bool enable = false}) => showModalBottomSheet(
        context: context,
        isScrollControlled: true,
        useSafeArea: true,
        builder: (_) => _TokenSheet(c: c, enable: enable),
      );
}

void _confirm(BuildContext context, String title, String body, VoidCallback ok) => showDialog(
      context: context,
      builder: (ctx) => AlertDialog(
        title: Text(title),
        content: Text(body, style: const TextStyle(color: DpColors.muted)),
        actions: [
          TextButton(onPressed: () => Navigator.pop(ctx), child: const Text('Cancelar')),
          FilledButton(
            onPressed: () {
              Navigator.pop(ctx);
              ok();
            },
            child: const Text('Aceptar'),
          ),
        ],
      ),
    );

// ------------------------------------------------------------------ WiFi sheet
class _WifiSheet extends StatefulWidget {
  const _WifiSheet({required this.c});
  final DeviceController c;

  @override
  State<_WifiSheet> createState() => _WifiSheetState();
}

class _WifiSheetState extends State<_WifiSheet> {
  List<Map<String, dynamic>>? _nets;
  String? _error;
  Map<String, dynamic>? _chosen;
  final _pass = TextEditingController();
  bool _show = false;
  bool _saving = false;

  @override
  void initState() {
    super.initState();
    _scan();
  }

  @override
  void dispose() {
    _pass.dispose();
    super.dispose();
  }

  Future<void> _scan() async {
    setState(() {
      _nets = null;
      _error = null;
    });
    try {
      final r = await widget.c.link.command('scan');
      if (mounted) setState(() => _nets = (r['networks'] as List).cast<Map<String, dynamic>>());
    } catch (e) {
      if (mounted) setState(() => _error = '$e');
    }
  }

  Future<void> _connect() async {
    final open = _chosen!['open'] == true;
    if (!open && _pass.text.length < 8) {
      widget.c.onMessage('La contraseña tiene al menos 8 caracteres');
      return;
    }
    setState(() => _saving = true);
    final ok = await widget.c.set({'wifi_ssid': _chosen!['ssid'], 'wifi_pass': open ? '' : _pass.text},
        ok: 'Guardado. DeepPulse se está conectando…');
    _pass.clear();
    if (!mounted) return;
    setState(() => _saving = false);
    if (ok) Navigator.pop(context);
  }

  @override
  Widget build(BuildContext context) => Padding(
        padding: EdgeInsets.fromLTRB(22, 0, 22, 24 + MediaQuery.of(context).viewInsets.bottom),
        child: AnimatedSize(
          duration: const Duration(milliseconds: 220),
          child: _chosen == null ? _list() : _password(),
        ),
      );

  Widget _list() => Column(mainAxisSize: MainAxisSize.min, crossAxisAlignment: CrossAxisAlignment.stretch, children: [
        Row(children: [
          const Expanded(
            child: Text('Elige tu red', style: TextStyle(fontSize: 22, fontWeight: FontWeight.w800)),
          ),
          IconButton(onPressed: _nets == null ? null : _scan, icon: const Icon(Icons.refresh_rounded)),
        ]),
        const Text('Estas son las redes que ve DeepPulse (solo 2,4 GHz).',
            style: TextStyle(color: DpColors.muted, fontSize: 13.5)),
        const SizedBox(height: 16),
        if (_error != null)
          Text(_error!, style: const TextStyle(color: DpColors.bad))
        else if (_nets == null)
          const Padding(
            padding: EdgeInsets.symmetric(vertical: 28),
            child: Column(children: [
              RadarPulse(size: 150),
              SizedBox(height: 8),
              Text('Buscando redes…', style: TextStyle(color: DpColors.muted)),
            ]),
          )
        else if (_nets!.isEmpty)
          const Padding(
            padding: EdgeInsets.symmetric(vertical: 24),
            child: Text('No se encontró ninguna red de 2,4 GHz.', textAlign: TextAlign.center),
          )
        else
          ConstrainedBox(
            constraints: BoxConstraints(maxHeight: MediaQuery.of(context).size.height * 0.5),
            child: ListView(shrinkWrap: true, children: [
              for (final n in _nets!)
                Padding(
                  padding: const EdgeInsets.only(bottom: 8),
                  child: Material(
                    color: DpColors.card,
                    borderRadius: BorderRadius.circular(16),
                    child: InkWell(
                      borderRadius: BorderRadius.circular(16),
                      onTap: () => setState(() => _chosen = n),
                      child: Padding(
                        padding: const EdgeInsets.symmetric(horizontal: 16, vertical: 15),
                        child: Row(children: [
                          SignalBars((n['rssi'] as num).toInt(), color: DpColors.accent),
                          const SizedBox(width: 16),
                          Expanded(
                            child: Text(n['ssid'] as String,
                                style: const TextStyle(fontSize: 16, fontWeight: FontWeight.w600)),
                          ),
                          Icon(n['open'] == true ? Icons.lock_open_rounded : Icons.lock_rounded,
                              size: 18, color: DpColors.muted),
                        ]),
                      ),
                    ),
                  ),
                ),
            ]),
          ),
      ]);

  Widget _password() {
    final open = _chosen!['open'] == true;
    return Column(mainAxisSize: MainAxisSize.min, crossAxisAlignment: CrossAxisAlignment.stretch, children: [
      Row(children: [
        IconButton(
          onPressed: () => setState(() => _chosen = null),
          icon: const Icon(Icons.arrow_back_rounded),
        ),
        Expanded(
          child: Text('${_chosen!['ssid']}',
              style: const TextStyle(fontSize: 22, fontWeight: FontWeight.w800), overflow: TextOverflow.ellipsis),
        ),
      ]),
      const SizedBox(height: 10),
      if (open)
        const Text('Es una red abierta, no necesita contraseña.', style: TextStyle(color: DpColors.muted))
      else
        TextField(
          controller: _pass,
          obscureText: !_show,
          autofocus: true,
          decoration: InputDecoration(
            hintText: 'Contraseña del WiFi',
            prefixIcon: const Icon(Icons.key_rounded),
            suffixIcon: IconButton(
              onPressed: () => setState(() => _show = !_show),
              icon: Icon(_show ? Icons.visibility_off_rounded : Icons.visibility_rounded),
            ),
          ),
          onSubmitted: (_) => _connect(),
        ),
      const SizedBox(height: 10),
      const Row(children: [
        Icon(Icons.lock_outline_rounded, size: 15, color: DpColors.faint),
        SizedBox(width: 6),
        Expanded(
          child: Text('Se envía cifrada por Bluetooth y se guarda solo en la placa.',
              style: TextStyle(color: DpColors.faint, fontSize: 12.5)),
        ),
      ]),
      const SizedBox(height: 18),
      GradientButton(label: 'Conectar', icon: Icons.wifi_rounded, busy: _saving, onPressed: _connect),
    ]);
  }
}

// ------------------------------------------------------------------ token sheet
const _manifest = '''{
  "display_information": { "name": "DeepPulse" },
  "oauth_config": { "scopes": { "user": ["im:history", "mpim:history"] } },
  "settings": {
    "event_subscriptions": { "user_events": ["message.im", "message.mpim"] },
    "socket_mode_enabled": true,
    "org_deploy_enabled": false,
    "token_rotation_enabled": false
  }
}''';

class _TokenSheet extends StatefulWidget {
  const _TokenSheet({required this.c, required this.enable});
  final DeviceController c;
  final bool enable;

  @override
  State<_TokenSheet> createState() => _TokenSheetState();
}

class _TokenSheetState extends State<_TokenSheet> {
  final _t = TextEditingController();
  bool _saving = false;

  @override
  void dispose() {
    _t.dispose();
    super.dispose();
  }

  String? get _problem {
    final v = _t.text.trim();
    if (v.isEmpty) return null;
    if (v.startsWith('xoxe.') || v.startsWith('xoxp-') || v.startsWith('xoxb-')) {
      return 'Ese no es: DeepPulse necesita el token de nivel de app, el que empieza por xapp-';
    }
    if (!v.startsWith('xapp-')) return 'El token debe empezar por xapp-';
    return null;
  }

  Future<void> _paste() async {
    final d = await Clipboard.getData(Clipboard.kTextPlain);
    if (d?.text != null) setState(() => _t.text = d!.text!.trim());
  }

  Future<void> _save() async {
    setState(() => _saving = true);
    final ok = await widget.c.set({'slack_token': _t.text.trim(), if (widget.enable) 'slack_en': 1},
        ok: 'Token guardado. Conectando con Slack…');
    _t.clear();
    if (!mounted) return;
    setState(() => _saving = false);
    if (ok) Navigator.pop(context);
  }

  @override
  Widget build(BuildContext context) {
    final v = _t.text.trim();
    final valid = v.startsWith('xapp-') && v.length > 20;
    return Padding(
      padding: EdgeInsets.only(bottom: MediaQuery.of(context).viewInsets.bottom),
      child: SingleChildScrollView(
        padding: const EdgeInsets.fromLTRB(22, 0, 22, 24),
        child: Column(crossAxisAlignment: CrossAxisAlignment.stretch, children: [
          const Text('Conectar Slack', style: TextStyle(fontSize: 24, fontWeight: FontWeight.w800)),
          const SizedBox(height: 6),
          const Text('Se hace una vez, desde un ordenador, en api.slack.com/apps.',
              style: TextStyle(color: DpColors.muted, fontSize: 14)),
          const SizedBox(height: 18),
          _Step(
            n: 1,
            title: 'Crea la app con este manifiesto',
            body: 'Create an App › Paste a manifest. Elige tu espacio de trabajo y pega el texto.',
            action: TextButton.icon(
              onPressed: () async {
                await Clipboard.setData(const ClipboardData(text: _manifest));
                widget.c.onMessage('Manifiesto copiado');
              },
              icon: const Icon(Icons.copy_rounded, size: 18),
              label: const Text('Copiar manifiesto'),
            ),
          ),
          const _Step(
            n: 2,
            title: 'Instálala en tu espacio de trabajo',
            body: 'Install App › Install to Workspace. Sin este paso Slack no envía ningún mensaje a DeepPulse.',
            important: true,
          ),
          const _Step(
            n: 3,
            title: 'Genera el token de la app',
            body: 'Basic Information › App-Level Tokens › Generate Token and Scopes, con el permiso '
                'connections:write. Copia el token que empieza por xapp-.',
          ),
          const SizedBox(height: 8),
          TextField(
            controller: _t,
            obscureText: true,
            onChanged: (_) => setState(() {}),
            decoration: InputDecoration(
              hintText: 'xapp-…',
              prefixIcon: const Icon(Icons.key_rounded),
              errorText: _problem,
              errorMaxLines: 3,
              suffixIcon: IconButton(
                tooltip: 'Pegar',
                onPressed: _paste,
                icon: const Icon(Icons.content_paste_rounded),
              ),
            ),
          ),
          const SizedBox(height: 18),
          GradientButton(
            label: 'Guardar token',
            icon: Icons.check_rounded,
            busy: _saving,
            onPressed: valid ? _save : null,
          ),
          if (widget.c.slack['token_set'] == true) ...[
            const SizedBox(height: 6),
            TextButton(
              onPressed: () async {
                final ok = await widget.c.set({'slack_token': '', 'slack_en': 0}, ok: 'Token borrado');
                if (ok && context.mounted) Navigator.pop(context);
              },
              child: const Text('Borrar el token guardado', style: TextStyle(color: DpColors.bad)),
            ),
          ],
        ]),
      ),
    );
  }
}

class _Step extends StatelessWidget {
  const _Step({required this.n, required this.title, required this.body, this.action, this.important = false});
  final int n;
  final String title, body;
  final Widget? action;
  final bool important;

  @override
  Widget build(BuildContext context) => Padding(
        padding: const EdgeInsets.only(bottom: 14),
        child: Row(crossAxisAlignment: CrossAxisAlignment.start, children: [
          Container(
            width: 30,
            height: 30,
            alignment: Alignment.center,
            decoration: const BoxDecoration(gradient: DpColors.accentGradient, shape: BoxShape.circle),
            child: Text('$n', style: const TextStyle(fontWeight: FontWeight.w800, color: Colors.white)),
          ),
          const SizedBox(width: 14),
          Expanded(
            child: Column(crossAxisAlignment: CrossAxisAlignment.start, children: [
              Text(title, style: const TextStyle(fontSize: 15.5, fontWeight: FontWeight.w700)),
              const SizedBox(height: 3),
              Text(body,
                  style: TextStyle(color: important ? DpColors.warn : DpColors.muted, fontSize: 13.5, height: 1.35)),
              if (action != null) Align(alignment: Alignment.centerLeft, child: action),
            ]),
          ),
        ]),
      );
}
