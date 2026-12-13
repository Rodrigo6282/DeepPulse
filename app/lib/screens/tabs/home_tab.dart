import 'package:flutter/material.dart';

import '../../device_controller.dart';
import '../../ui/labels.dart';
import '../../ui/theme.dart';
import '../../ui/widgets.dart';

class HomeTab extends StatelessWidget {
  const HomeTab({super.key, required this.c, required this.onNavigate});
  final DeviceController c;
  final ValueChanged<int> onNavigate;

  @override
  Widget build(BuildContext context) {
    final on = c.rules.where((r) => r['en'] == true).toList();
    final quiet = c.flag('quiet_now');
    final wifi = wifiStatus(c.wifi);
    final slack = slackStatus(c.slack);
    final ota = otaStatus(c.ota, auto: c.flag('auto_update'));
    return TabScroll(children: [
      Row(children: [
        Expanded(
          child: Column(crossAxisAlignment: CrossAxisAlignment.start, children: [
            Text(c.link.isDemo ? 'Modo demostración' : 'Tu dispositivo',
                style: const TextStyle(color: DpColors.muted, fontSize: 15)),
            const SizedBox(height: 2),
            Text(c.link.name, style: const TextStyle(fontSize: 28, fontWeight: FontWeight.w800, letterSpacing: -0.6)),
          ]),
        ),
        IconButton.filledTonal(
          tooltip: 'Desconectar',
          onPressed: () => Navigator.of(context).maybePop(),
          icon: const Icon(Icons.logout_rounded),
        ),
      ]),
      const SizedBox(height: 18),

      // ---------------------------------------------------------------- hero
      DpCard(
        padding: const EdgeInsets.all(22),
        gradient: LinearGradient(
          begin: Alignment.topLeft,
          end: Alignment.bottomRight,
          colors: [DpColors.accent.withValues(alpha: 0.28), DpColors.accent2.withValues(alpha: 0.16), DpColors.card],
        ),
        child: Column(crossAxisAlignment: CrossAxisAlignment.start, children: [
          Row(children: [
            GlowOrb(
              color: on.isEmpty ? DpColors.faint : colorFromHex(on.first['color'] as String),
              size: 64,
              breathe: true,
              on: on.isNotEmpty,
              child: Icon(quiet ? Icons.bedtime_rounded : Icons.blur_on_rounded, color: Colors.white, size: 30),
            ),
            const SizedBox(width: 18),
            Expanded(
              child: Column(crossAxisAlignment: CrossAxisAlignment.start, children: [
                Text(quiet ? 'Modo silencio' : 'Listo para avisarte',
                    style: const TextStyle(fontSize: 20, fontWeight: FontWeight.w800)),
                const SizedBox(height: 4),
                Text(
                  quiet
                      ? 'Solo luz hasta las ${twoDigits(c.intOf('quiet_end'))}:00'
                      : '${on.length} de ${c.rules.length} apps avisan',
                  style: const TextStyle(color: DpColors.muted, fontSize: 14),
                ),
              ]),
            ),
          ]),
          const SizedBox(height: 18),
          Wrap(spacing: 8, runSpacing: 8, children: [
            for (final r in on)
              Container(
                padding: const EdgeInsets.fromLTRB(6, 5, 12, 5),
                decoration: BoxDecoration(
                  color: Colors.black.withValues(alpha: 0.22),
                  borderRadius: BorderRadius.circular(99),
                ),
                child: Row(mainAxisSize: MainAxisSize.min, children: [
                  GlowOrb(color: colorFromHex(r['color'] as String), size: 16),
                  const SizedBox(width: 7),
                  Text(metaFor(r['key'] as String).name,
                      style: const TextStyle(fontSize: 13, fontWeight: FontWeight.w600)),
                ]),
              ),
          ]),
          const SizedBox(height: 18),
          Row(children: [
            Expanded(
              child: GradientButton(
                label: 'Probar aviso',
                icon: Icons.play_arrow_rounded,
                onPressed: () => c.command('test',
                    args: {'rule': on.isEmpty ? 'other' : on.first['key']}, ok: 'Mira tu DeepPulse ✨'),
              ),
            ),
            const SizedBox(width: 10),
            SizedBox(
              height: 54,
              child: OutlinedButton.icon(
                onPressed: () => onNavigate(1),
                icon: const Icon(Icons.palette_outlined, size: 20),
                label: const Text('Colores'),
              ),
            ),
          ]),
        ]),
      ),

      const SizedBox(height: 12),
      _ChargerCard(charger: c.s['charger']),

      // ------------------------------------------------------------- status
      const Padding(
        padding: EdgeInsets.fromLTRB(4, 8, 4, 12),
        child: Text('Estado', style: TextStyle(fontSize: 18, fontWeight: FontWeight.w800)),
      ),
      GridView.count(
        crossAxisCount: 2,
        shrinkWrap: true,
        physics: const NeverScrollableScrollPhysics(),
        mainAxisSpacing: 12,
        crossAxisSpacing: 12,
        childAspectRatio: 1.08,
        children: [
          _StatusTile(
            icon: Icons.bluetooth_rounded,
            title: 'Teléfono',
            value: '${c.s['ble']}',
            status: const StatusText('Conectado', DpColors.ok),
            onTap: () => onNavigate(4),
          ),
          _StatusTile(
            icon: Icons.wifi_rounded,
            title: 'WiFi',
            value: (c.wifi['ssid'] as String).isEmpty ? 'Sin red' : c.wifi['ssid'] as String,
            status: wifi,
            onTap: () => onNavigate(3),
          ),
          _StatusTile(
            icon: Icons.tag_rounded,
            title: 'Slack directo',
            value: c.slack['en'] == true ? 'Por WiFi' : 'Desde el teléfono',
            status: slack,
            onTap: () => onNavigate(3),
          ),
          _StatusTile(
            icon: Icons.system_update_rounded,
            title: 'Firmware',
            value: 'Versión ${c.s['fw']}',
            status: ota,
            onTap: () => onNavigate(4),
          ),
        ],
      ),
      const SizedBox(height: 14),
      DpCard(
        onTap: () => onNavigate(2),
        child: Row(children: [
          IconBadge(Icons.bedtime_rounded, color: c.flag('quiet_en') ? DpColors.accent2 : DpColors.faint),
          const SizedBox(width: 14),
          Expanded(
            child: Column(crossAxisAlignment: CrossAxisAlignment.start, children: [
              const Text('Horario de silencio', style: TextStyle(fontSize: 16, fontWeight: FontWeight.w700)),
              const SizedBox(height: 2),
              Text(
                c.flag('quiet_en')
                    ? 'De ${twoDigits(c.intOf('quiet_start'))}:00 a ${twoDigits(c.intOf('quiet_end'))}:00 · solo luz'
                    : 'Desactivado',
                style: const TextStyle(color: DpColors.muted, fontSize: 13),
              ),
            ]),
          ),
          Text(c.s['time'] == null ? '--:--' : '${c.s['time']}',
              style: const TextStyle(fontSize: 20, fontWeight: FontWeight.w800, color: DpColors.muted)),
        ]),
      ),
    ]);
  }
}

class _ChargerCard extends StatelessWidget {
  const _ChargerCard({required this.charger});
  final Object? charger;

  @override
  Widget build(BuildContext context) {
    final i = chargerInfo(charger);
    return DpCard(
      child: Row(children: [
        IconBadge(i.icon, color: i.status.color == DpColors.muted ? DpColors.muted : i.status.color),
        const SizedBox(width: 14),
        Expanded(
          child: Column(crossAxisAlignment: CrossAxisAlignment.start, children: [
            Text(i.title, style: const TextStyle(fontSize: 16, fontWeight: FontWeight.w700)),
            const SizedBox(height: 2),
            Text(i.detail, style: const TextStyle(color: DpColors.muted, fontSize: 13)),
          ]),
        ),
        const SizedBox(width: 8),
        StatusPill(i.status.label, color: i.status.color),
      ]),
    );
  }
}

class _StatusTile extends StatelessWidget {
  const _StatusTile({
    required this.icon,
    required this.title,
    required this.value,
    required this.status,
    required this.onTap,
  });
  final IconData icon;
  final String title, value;
  final StatusText status;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) => DpCard(
        margin: EdgeInsets.zero,
        padding: const EdgeInsets.all(16),
        onTap: onTap,
        child: Column(crossAxisAlignment: CrossAxisAlignment.start, children: [
          Row(children: [
            IconBadge(icon, color: status.color == DpColors.faint ? DpColors.muted : status.color, size: 36),
            const Spacer(),
            const Icon(Icons.chevron_right_rounded, color: DpColors.faint, size: 20),
          ]),
          const Spacer(),
          Text(title, style: const TextStyle(color: DpColors.muted, fontSize: 12.5)),
          const SizedBox(height: 2),
          Text(value,
              maxLines: 1,
              overflow: TextOverflow.ellipsis,
              style: const TextStyle(fontSize: 15.5, fontWeight: FontWeight.w700)),
          const SizedBox(height: 6),
          StatusPill(status.label, color: status.color),
        ]),
      );
}
