import 'package:flutter/cupertino.dart' show CupertinoPicker;
import 'package:flutter/material.dart';

import '../../device_controller.dart';
import '../../ui/theme.dart';
import '../../ui/widgets.dart';

class AlertsTab extends StatelessWidget {
  const AlertsTab({super.key, required this.c});
  final DeviceController c;

  @override
  Widget build(BuildContext context) {
    final sound = c.flag('sound'), vib = c.flag('vibrate'), quiet = c.flag('quiet_en');
    final start = c.intOf('quiet_start'), end = c.intOf('quiet_end');
    return TabScroll(children: [
      const SectionHeader('Aviso', subtitle: 'Cómo te avisa DeepPulse: luz, sonido y vibración.'),

      // ------------------------------------------------------------- light
      DpCard(
        child: Column(crossAxisAlignment: CrossAxisAlignment.start, children: [
          const Row(children: [
            IconBadge(Icons.light_mode_rounded, color: DpColors.warn),
            SizedBox(width: 14),
            Text('Brillo de la luz', style: TextStyle(fontSize: 16, fontWeight: FontWeight.w700)),
          ]),
          const SizedBox(height: 6),
          LiveSlider(
            value: c.intOf('brightness'),
            min: 5,
            leading: Icons.brightness_low_rounded,
            trailing: Icons.brightness_high_rounded,
            onDone: (v) => c.set({'brightness': v}),
          ),
        ]),
      ),

      // ------------------------------------------------------------- sound
      DpCard(
        child: Column(children: [
          SwitchRow(
            icon: Icons.volume_up_rounded,
            title: 'Sonido',
            subtitle: sound ? 'El buzzer pita con cada aviso' : 'Sin pitidos',
            value: sound,
            color: DpColors.ok,
            onChanged: (v) => c.set({'sound': v ? 1 : 0}),
          ),
          AnimatedSize(
            duration: const Duration(milliseconds: 200),
            child: sound
                ? Padding(
                    padding: const EdgeInsets.only(top: 6),
                    child: LiveSlider(
                      value: c.intOf('volume'),
                      min: 10,
                      leading: Icons.volume_mute_rounded,
                      trailing: Icons.volume_up_rounded,
                      onDone: (v) => c.set({'volume': v}),
                    ),
                  )
                : const SizedBox(width: double.infinity),
          ),
        ]),
      ),

      // --------------------------------------------------------- vibration
      DpCard(
        child: Column(children: [
          SwitchRow(
            icon: Icons.vibration_rounded,
            title: 'Vibración',
            subtitle: vib ? 'El motor vibra con cada aviso' : 'Sin vibración',
            value: vib,
            color: DpColors.accent2,
            onChanged: (v) => c.set({'vibrate': v ? 1 : 0}),
          ),
          AnimatedSize(
            duration: const Duration(milliseconds: 200),
            child: vib
                ? Padding(
                    padding: const EdgeInsets.only(top: 6),
                    child: LiveSlider(
                      value: c.intOf('vib'),
                      min: 10,
                      leading: Icons.waves_rounded,
                      trailing: Icons.tsunami_rounded,
                      onDone: (v) => c.set({'vib': v}),
                    ),
                  )
                : const SizedBox(width: double.infinity),
          ),
        ]),
      ),

      // ------------------------------------------------------------- quiet
      DpCard(
        child: Column(crossAxisAlignment: CrossAxisAlignment.start, children: [
          SwitchRow(
            icon: Icons.bedtime_rounded,
            title: 'Horario de silencio',
            subtitle: 'En esas horas solo se enciende la luz',
            value: quiet,
            color: DpColors.accent2,
            onChanged: (v) => c.set({'quiet_en': v ? 1 : 0}),
          ),
          const SizedBox(height: 18),
          AnimatedOpacity(
            duration: const Duration(milliseconds: 200),
            opacity: quiet ? 1 : 0.4,
            child: Column(children: [
              Row(children: [
                Expanded(
                  child: _TimeBox(
                    label: 'Desde',
                    icon: Icons.nightlight_round,
                    hour: start,
                    onTap: quiet ? () => _pickHour(context, 'Empieza el silencio', 'quiet_start', start) : null,
                  ),
                ),
                const Padding(
                  padding: EdgeInsets.symmetric(horizontal: 10),
                  child: Icon(Icons.arrow_forward_rounded, color: DpColors.faint),
                ),
                Expanded(
                  child: _TimeBox(
                    label: 'Hasta',
                    icon: Icons.wb_sunny_rounded,
                    hour: end,
                    onTap: quiet ? () => _pickHour(context, 'Termina el silencio', 'quiet_end', end) : null,
                  ),
                ),
              ]),
              const SizedBox(height: 18),
              _DayBar(start: start, end: end),
            ]),
          ),
        ]),
      ),

      // ----------------------------------------------------------- outputs
      DpCard(
        padding: const EdgeInsets.fromLTRB(18, 4, 18, 4),
        child: Theme(
          data: Theme.of(context).copyWith(dividerColor: Colors.transparent),
          child: ExpansionTile(
            tilePadding: EdgeInsets.zero,
            leading: const IconBadge(Icons.memory_rounded, color: DpColors.muted),
            title: const Text('Qué hay conectado', style: TextStyle(fontWeight: FontWeight.w700)),
            subtitle: Text('J2: ${_outName(c.s['out_j2'])} · TP4: ${_outName(c.s['out_tp4'])}',
                style: const TextStyle(color: DpColors.muted, fontSize: 13)),
            childrenPadding: const EdgeInsets.only(bottom: 14),
            children: [
              _OutputPicker(label: 'Conector J2', value: '${c.s['out_j2']}', onChanged: (v) => c.set({'out_j2': v})),
              const SizedBox(height: 12),
              _OutputPicker(
                  label: 'TP4 (requiere modificar la placa)',
                  value: '${c.s['out_tp4']}',
                  onChanged: (v) => c.set({'out_tp4': v})),
            ],
          ),
        ),
      ),

      GradientButton(
        label: 'Probar aviso',
        icon: Icons.play_arrow_rounded,
        onPressed: () => c.command('test', args: {'rule': 'other'}, ok: 'Mira tu DeepPulse ✨'),
      ),
    ]);
  }

  static String _outName(Object? v) => switch (v) {
        'buzzer' => 'buzzer',
        'motor' => 'motor',
        _ => 'nada',
      };

  Future<void> _pickHour(BuildContext context, String title, String key, int current) async {
    var h = current;
    final ok = await showModalBottomSheet<bool>(
      context: context,
      builder: (ctx) => Padding(
        padding: const EdgeInsets.fromLTRB(22, 0, 22, 24),
        child: Column(mainAxisSize: MainAxisSize.min, crossAxisAlignment: CrossAxisAlignment.stretch, children: [
          Text(title, style: const TextStyle(fontSize: 20, fontWeight: FontWeight.w800)),
          const SizedBox(height: 10),
          SizedBox(
            height: 200,
            child: CupertinoPicker(
              itemExtent: 46,
              scrollController: FixedExtentScrollController(initialItem: current),
              selectionOverlay: Container(
                decoration: BoxDecoration(
                  color: DpColors.accent.withValues(alpha: 0.12),
                  borderRadius: BorderRadius.circular(12),
                ),
              ),
              onSelectedItemChanged: (i) => h = i,
              children: [
                for (var i = 0; i < 24; i++)
                  Center(
                    child: Text('${twoDigits(i)}:00',
                        style: const TextStyle(fontSize: 26, fontWeight: FontWeight.w700, color: DpColors.text)),
                  ),
              ],
            ),
          ),
          const SizedBox(height: 14),
          GradientButton(label: 'Listo', onPressed: () => Navigator.pop(ctx, true)),
        ]),
      ),
    );
    if (ok == true && h != current) await c.set({key: h});
  }
}

class _TimeBox extends StatelessWidget {
  const _TimeBox({required this.label, required this.icon, required this.hour, this.onTap});
  final String label;
  final IconData icon;
  final int hour;
  final VoidCallback? onTap;

  @override
  Widget build(BuildContext context) => Material(
        color: const Color(0xFF0A1128),
        borderRadius: BorderRadius.circular(18),
        child: InkWell(
          borderRadius: BorderRadius.circular(18),
          onTap: onTap,
          child: Padding(
            padding: const EdgeInsets.symmetric(vertical: 14, horizontal: 16),
            child: Column(crossAxisAlignment: CrossAxisAlignment.start, children: [
              Row(children: [
                Icon(icon, size: 16, color: DpColors.muted),
                const SizedBox(width: 6),
                Text(label, style: const TextStyle(color: DpColors.muted, fontSize: 13)),
              ]),
              const SizedBox(height: 4),
              Text('${twoDigits(hour)}:00', style: const TextStyle(fontSize: 28, fontWeight: FontWeight.w800)),
            ]),
          ),
        ),
      );
}

/// 24 hours as a bar; the quiet window is highlighted (it may cross midnight).
class _DayBar extends StatelessWidget {
  const _DayBar({required this.start, required this.end});
  final int start, end;

  bool _quiet(int h) => start == end ? false : start < end ? h >= start && h < end : h >= start || h < end;

  @override
  Widget build(BuildContext context) => Column(children: [
        Row(children: [
          for (var h = 0; h < 24; h++)
            Expanded(
              child: Container(
                height: 22,
                margin: const EdgeInsets.symmetric(horizontal: 1),
                decoration: BoxDecoration(
                  gradient: _quiet(h)
                      ? const LinearGradient(
                          begin: Alignment.topCenter,
                          end: Alignment.bottomCenter,
                          colors: [DpColors.accent2, DpColors.accent])
                      : null,
                  color: _quiet(h) ? null : const Color(0xFF1C2647),
                  borderRadius: BorderRadius.circular(4),
                ),
              ),
            ),
        ]),
        const SizedBox(height: 6),
        const Row(mainAxisAlignment: MainAxisAlignment.spaceBetween, children: [
          Text('0 h', style: TextStyle(color: DpColors.faint, fontSize: 11)),
          Text('6 h', style: TextStyle(color: DpColors.faint, fontSize: 11)),
          Text('12 h', style: TextStyle(color: DpColors.faint, fontSize: 11)),
          Text('18 h', style: TextStyle(color: DpColors.faint, fontSize: 11)),
          Text('24 h', style: TextStyle(color: DpColors.faint, fontSize: 11)),
        ]),
      ]);
}

class _OutputPicker extends StatelessWidget {
  const _OutputPicker({required this.label, required this.value, required this.onChanged});
  final String label, value;
  final ValueChanged<String> onChanged;

  @override
  Widget build(BuildContext context) => Column(crossAxisAlignment: CrossAxisAlignment.start, children: [
        Text(label, style: const TextStyle(color: DpColors.muted, fontSize: 13)),
        const SizedBox(height: 8),
        SizedBox(
          width: double.infinity,
          child: SegmentedButton<String>(
            showSelectedIcon: false,
            segments: const [
              ButtonSegment(value: 'buzzer', label: Text('Buzzer'), icon: Icon(Icons.volume_up_rounded)),
              ButtonSegment(value: 'motor', label: Text('Motor'), icon: Icon(Icons.vibration_rounded)),
              ButtonSegment(value: 'none', label: Text('Nada'), icon: Icon(Icons.block_rounded)),
            ],
            selected: {value},
            onSelectionChanged: (s) => onChanged(s.first),
          ),
        ),
      ]);
}
