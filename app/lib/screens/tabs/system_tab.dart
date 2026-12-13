import 'package:flutter/material.dart';

import '../../device_controller.dart';
import '../../platform/android_forwarder.dart';
import '../../ui/labels.dart';
import '../../ui/theme.dart';
import '../../ui/widgets.dart';

class SystemTab extends StatelessWidget {
  const SystemTab({super.key, required this.c});
  final DeviceController c;

  @override
  Widget build(BuildContext context) {
    final o = c.ota;
    final state = o['state'] as String;
    final st = otaStatus(o, auto: c.flag('auto_update'));
    final hasWifi = (c.wifi['ssid'] as String).isNotEmpty;
    final installing = state == 'downloading' || state == 'rebooting';
    return TabScroll(children: [
      const SectionHeader('Sistema', subtitle: 'Actualizaciones y opciones de la placa.'),

      // ------------------------------------------------------------ update
      DpCard(
        padding: const EdgeInsets.all(22),
        gradient: LinearGradient(
          begin: Alignment.topLeft,
          end: Alignment.bottomRight,
          colors: [
            (state == 'available' ? DpColors.accent2 : DpColors.accent).withValues(alpha: 0.26),
            DpColors.card,
          ],
        ),
        child: Column(crossAxisAlignment: CrossAxisAlignment.stretch, children: [
          Row(children: [
            if (installing)
              ProgressRing(value: (o['progress'] as num) / 100, size: 84)
            else
              GlowOrb(
                color: state == 'available' ? DpColors.accent2 : DpColors.accent,
                size: 64,
                breathe: state == 'available' || state == 'checking',
                child: Icon(
                  state == 'up_to_date' ? Icons.verified_rounded : Icons.system_update_rounded,
                  color: Colors.white,
                  size: 30,
                ),
              ),
            const SizedBox(width: 18),
            Expanded(
              child: Column(crossAxisAlignment: CrossAxisAlignment.start, children: [
                const Text('Firmware', style: TextStyle(color: DpColors.muted, fontSize: 13)),
                Text('Versión ${o['current']}', style: const TextStyle(fontSize: 24, fontWeight: FontWeight.w800)),
                const SizedBox(height: 6),
                StatusPill(st.label, color: st.color),
              ]),
            ),
          ]),
          if (state == 'error' && (o['error'] as String).isNotEmpty) ...[
            const SizedBox(height: 12),
            Text(otaErrorText(o['error'] as String), style: const TextStyle(color: DpColors.bad, fontSize: 13)),
          ],
          if (installing) ...[
            const SizedBox(height: 14),
            const Text('No desconectes la placa. Se reiniciará sola al terminar.',
                style: TextStyle(color: DpColors.muted, fontSize: 13)),
          ],
          const SizedBox(height: 18),
          if (!hasWifi)
            const Text('Configura el WiFi de casa en «Conexión» para poder actualizar.',
                style: TextStyle(color: DpColors.warn, fontSize: 13.5))
          else if (state == 'available')
            GradientButton(
              label: 'Instalar versión ${o['latest']}',
              icon: Icons.download_rounded,
              onPressed: () => _confirmInstall(context, '${o['latest']}'),
            )
          else
            OutlinedButton.icon(
              onPressed: installing || state == 'checking'
                  ? null
                  : () => c.command('ota_check', ok: 'Buscando actualizaciones…'),
              icon: state == 'checking'
                  ? const SizedBox(width: 18, height: 18, child: CircularProgressIndicator(strokeWidth: 2))
                  : const Icon(Icons.refresh_rounded),
              label: const Text('Buscar actualizaciones'),
            ),
          const SizedBox(height: 16),
          const Divider(),
          const SizedBox(height: 12),
          SwitchRow(
            icon: Icons.autorenew_rounded,
            title: 'Actualizar sola',
            subtitle: 'Instala las versiones nuevas cuando está enchufada al USB',
            value: c.flag('auto_update'),
            onChanged: (v) => c.set({'auto_update': v ? 1 : 0}),
          ),
        ]),
      ),

      if (AndroidForwarder.supported) _ForwarderCard(c: c),

      // ------------------------------------------------------------ device
      DpCard(
        padding: const EdgeInsets.fromLTRB(18, 8, 18, 8),
        child: Column(children: [
          NavRow(
            icon: Icons.schedule_rounded,
            title: 'Poner en hora',
            subtitle: 'Hora de la placa: ${c.s['time'] ?? '--:--'}',
            onTap: () => c.run(c.link.syncTime, ok: 'Hora actualizada'),
          ),
          NavRow(
            icon: Icons.router_rounded,
            title: 'Contraseña del portal',
            subtitle: '${c.s['ap_ssid']} · se abre manteniendo el botón 3 s',
            onTap: () => _portalPassword(context),
          ),
          NavRow(
            icon: Icons.bluetooth_disabled_rounded,
            title: 'Olvidar teléfonos',
            subtitle: '${c.s['bonds']} emparejado(s)',
            onTap: () => _confirm(
              context,
              '¿Olvidar los teléfonos emparejados?',
              'Tendrás que volver a emparejar. Olvida también DeepPulse en los ajustes de Bluetooth del teléfono.',
              () => c.command('forget', ok: 'Emparejamientos borrados'),
            ),
          ),
          NavRow(
            icon: Icons.restart_alt_rounded,
            title: 'Reiniciar DeepPulse',
            danger: true,
            onTap: () => _confirm(context, '¿Reiniciar la placa?', 'La app se desconectará unos segundos.',
                () => c.command('reboot')),
          ),
        ]),
      ),
      Padding(
        padding: const EdgeInsets.only(top: 4),
        child: Text(c.link.info,
            textAlign: TextAlign.center, style: const TextStyle(color: DpColors.faint, fontSize: 12)),
      ),
    ]);
  }

  void _confirmInstall(BuildContext context, String v) => _confirm(
        context,
        'Instalar la versión $v',
        'Tarda menos de un minuto. La placa se reiniciará sola. Si algo fallara, vuelve a la versión anterior.',
        () => c.command('ota_install', ok: 'Instalando…'),
      );

  Future<void> _portalPassword(BuildContext context) async {
    final ctl = TextEditingController();
    final p = await showDialog<String>(
      context: context,
      builder: (ctx) => AlertDialog(
        title: const Text('Contraseña del portal'),
        content: TextField(
          controller: ctl,
          obscureText: true,
          autofocus: true,
          decoration: const InputDecoration(hintText: 'Entre 8 y 64 caracteres'),
        ),
        actions: [
          TextButton(onPressed: () => Navigator.pop(ctx), child: const Text('Cancelar')),
          FilledButton(onPressed: () => Navigator.pop(ctx, ctl.text), child: const Text('Guardar')),
        ],
      ),
    );
    ctl.dispose();
    if (p == null) return;
    if (p.length < 8 || p.length > 64) {
      c.onMessage('La contraseña debe tener entre 8 y 64 caracteres');
      return;
    }
    await c.set({'ap_pass': p}, ok: 'Contraseña cambiada');
  }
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

/// Android only: forward this phone's notifications to the board.
class _ForwarderCard extends StatefulWidget {
  const _ForwarderCard({required this.c});
  final DeviceController c;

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
    if (widget.c.link.isDemo) return;
    final a = await AndroidForwarder.hasAccess();
    final t = await AndroidForwarder.target();
    final n = await AndroidForwarder.forwardedCount();
    if (!mounted) return;
    setState(() {
      _access = a;
      _target = t;
      _count = n;
    });
  }

  @override
  Widget build(BuildContext context) {
    final mine = _target == widget.c.link.id;
    final on = _access && mine;
    return DpCard(
      child: Column(crossAxisAlignment: CrossAxisAlignment.start, children: [
        SwitchRow(
          icon: Icons.notifications_active_rounded,
          title: 'Avisos de este teléfono',
          subtitle: !_access
              ? 'Falta dar permiso de acceso a notificaciones'
              : on
                  ? '$_count avisos enviados a DeepPulse'
                  : 'Desactivado',
          value: on,
          color: DpColors.ok,
          onChanged: widget.c.link.isDemo
              ? null
              : (v) async {
                  if (v && !_access) {
                    await AndroidForwarder.openAccessSettings();
                    return;
                  }
                  await AndroidForwarder.setTarget(v ? widget.c.link.id : null);
                  _load();
                },
        ),
        const SizedBox(height: 10),
        const Text('Solo se envía qué app avisó y su tipo, nunca el texto. Funciona aunque cierres la app.',
            style: TextStyle(color: DpColors.muted, fontSize: 12.5)),
      ]),
    );
  }
}
