import 'package:flutter/material.dart';
import 'package:flutter_colorpicker/flutter_colorpicker.dart' show HueRingPicker;

import '../../device_controller.dart';
import '../../ui/labels.dart';
import '../../ui/theme.dart';
import '../../ui/widgets.dart';

class AppsTab extends StatelessWidget {
  const AppsTab({super.key, required this.c});
  final DeviceController c;

  @override
  Widget build(BuildContext context) {
    final on = c.rules.where((r) => r['en'] == true).length;
    return TabScroll(children: [
      SectionHeader(
        'Apps',
        subtitle: 'Elige qué apps te avisan y con qué color. Toca una para cambiar su color y su ritmo.',
        trailing: StatusPill('$on activas', color: DpColors.accent, dot: false),
      ),
      for (final r in c.rules) _AppCard(c: c, rule: r),
      const SizedBox(height: 4),
      const Row(children: [
        Icon(Icons.lock_outline_rounded, size: 16, color: DpColors.faint),
        SizedBox(width: 8),
        Expanded(
          child: Text('DeepPulse solo recibe qué app te escribió, nunca el contenido del mensaje.',
              style: TextStyle(color: DpColors.faint, fontSize: 12.5)),
        ),
      ]),
    ]);
  }
}

class _AppCard extends StatelessWidget {
  const _AppCard({required this.c, required this.rule});
  final DeviceController c;
  final Map<String, dynamic> rule;

  @override
  Widget build(BuildContext context) {
    final key = rule['key'] as String;
    final meta = metaFor(key);
    final en = rule['en'] == true;
    final color = colorFromHex(rule['color'] as String);
    return AnimatedOpacity(
      duration: const Duration(milliseconds: 200),
      opacity: en ? 1 : 0.55,
      child: DpCard(
        padding: const EdgeInsets.fromLTRB(16, 14, 8, 14),
        borderColor: en ? color.withValues(alpha: 0.28) : null,
        onTap: () => showAppEditor(context, c, key),
        child: Row(children: [
          GlowOrb(color: color, size: 48, on: en, child: Icon(meta.icon, color: Colors.white, size: 24)),
          const SizedBox(width: 16),
          Expanded(
            child: Column(crossAxisAlignment: CrossAxisAlignment.start, children: [
              Text(meta.name, style: const TextStyle(fontSize: 17, fontWeight: FontWeight.w700)),
              const SizedBox(height: 3),
              Text(en ? '${rhythmName(rule)} · ${meta.hint}' : 'No avisa',
                  maxLines: 1,
                  overflow: TextOverflow.ellipsis,
                  style: const TextStyle(color: DpColors.muted, fontSize: 13)),
            ]),
          ),
          Switch(value: en, onChanged: (v) => c.set({'${key}_en': v ? 1 : 0})),
        ]),
      ),
    );
  }
}

Future<void> showAppEditor(BuildContext context, DeviceController c, String key) => showModalBottomSheet(
      context: context,
      isScrollControlled: true,
      useSafeArea: true,
      builder: (_) => _AppEditor(c: c, rule: Map.of(c.rules.firstWhere((r) => r['key'] == key))),
    );

/// Color + rhythm editor for one app, with a live preview of the LED.
class _AppEditor extends StatefulWidget {
  const _AppEditor({required this.c, required this.rule});
  final DeviceController c;
  final Map<String, dynamic> rule;

  @override
  State<_AppEditor> createState() => _AppEditorState();
}

class _AppEditorState extends State<_AppEditor> {
  late final Map<String, dynamic> r = widget.rule;
  late final Map<String, dynamic> _orig = Map.of(widget.rule);
  bool _advanced = false;
  bool _saving = false;

  String get _key => r['key'] as String;
  Color get _color => colorFromHex(r['color'] as String);

  Map<String, Object?> get _changes => {
        for (final f in ['color', 'beeps', 'on', 'gap', 'rep'])
          if (r[f] != _orig[f]) '${_key}_$f': r[f],
      };

  Future<void> _save({bool test = false}) async {
    setState(() => _saving = true);
    final ch = _changes;
    var ok = true;
    if (ch.isNotEmpty) ok = await widget.c.set(ch);
    if (ok) _orig.addAll(r);
    if (ok && test) await widget.c.command('test', args: {'rule': _key}, ok: 'Mira tu DeepPulse ✨');
    if (!mounted) return;
    setState(() => _saving = false);
    if (ok && !test) Navigator.pop(context);
  }

  Future<void> _customColor() async {
    var picked = _color;
    final ok = await showDialog<bool>(
      context: context,
      builder: (ctx) => AlertDialog(
        title: const Text('Color a tu gusto'),
        content: SingleChildScrollView(
          child: HueRingPicker(
            pickerColor: _color,
            onColorChanged: (c) => picked = c,
            enableAlpha: false,
            displayThumbColor: true,
          ),
        ),
        actions: [
          TextButton(onPressed: () => Navigator.pop(ctx, false), child: const Text('Cancelar')),
          FilledButton(onPressed: () => Navigator.pop(ctx, true), child: const Text('Usar')),
        ],
      ),
    );
    if (ok == true) setState(() => r['color'] = hexFromColor(picked));
  }

  @override
  Widget build(BuildContext context) {
    final meta = metaFor(_key);
    final custom = !ledPalette.contains(r['color']);
    return Padding(
      padding: EdgeInsets.only(bottom: MediaQuery.of(context).viewInsets.bottom),
      child: SingleChildScrollView(
        padding: const EdgeInsets.fromLTRB(22, 0, 22, 24),
        child: Column(crossAxisAlignment: CrossAxisAlignment.stretch, children: [
          Row(children: [
            IconBadge(meta.icon, color: _color),
            const SizedBox(width: 14),
            Expanded(
              child: Text(meta.name, style: const TextStyle(fontSize: 24, fontWeight: FontWeight.w800)),
            ),
          ]),
          const SizedBox(height: 18),
          _Preview(color: _color, rule: r),
          const SizedBox(height: 24),
          const Text('Color', style: TextStyle(fontSize: 17, fontWeight: FontWeight.w800)),
          const SizedBox(height: 12),
          Wrap(spacing: 12, runSpacing: 12, children: [
            for (final hex in ledPalette)
              _Swatch(
                color: colorFromHex(hex),
                selected: r['color'] == hex,
                onTap: () => setState(() => r['color'] = hex),
              ),
            _Swatch(
              color: custom ? _color : DpColors.cardHi,
              selected: custom,
              icon: Icons.colorize_rounded,
              onTap: _customColor,
            ),
          ]),
          const SizedBox(height: 26),
          const Text('Ritmo', style: TextStyle(fontSize: 17, fontWeight: FontWeight.w800)),
          const SizedBox(height: 4),
          const Text('Cómo parpadea la luz y suena o vibra el aviso.',
              style: TextStyle(color: DpColors.muted, fontSize: 13.5)),
          const SizedBox(height: 12),
          for (final x in rhythms)
            _RhythmOption(
              rhythm: x,
              color: _color,
              selected: x.matches(r),
              onTap: () => setState(() {
                r['beeps'] = x.beeps;
                r['on'] = x.on;
                r['gap'] = x.gap;
                r['rep'] = x.rep;
              }),
            ),
          TextButton.icon(
            onPressed: () => setState(() => _advanced = !_advanced),
            icon: Icon(_advanced ? Icons.expand_less_rounded : Icons.tune_rounded),
            label: Text(_advanced ? 'Ocultar ajuste fino' : 'Ajuste fino'),
          ),
          if (_advanced)
            DpCard(
              padding: const EdgeInsets.fromLTRB(16, 6, 6, 6),
              child: Column(children: [
                _Stepper(label: 'Pitidos o destellos', value: r['beeps'] as int, min: 1, max: 10, step: 1,
                    onChanged: (v) => setState(() => r['beeps'] = v)),
                _Stepper(label: 'Duración de cada uno', unit: 'ms', value: r['on'] as int, min: 20, max: 2000, step: 20,
                    onChanged: (v) => setState(() => r['on'] = v)),
                _Stepper(label: 'Pausa entre ellos', unit: 'ms', value: r['gap'] as int, min: 20, max: 2000, step: 20,
                    onChanged: (v) => setState(() => r['gap'] = v)),
                _Stepper(label: 'Repeticiones', value: r['rep'] as int, min: 1, max: 5, step: 1,
                    onChanged: (v) => setState(() => r['rep'] = v)),
              ]),
            ),
          const SizedBox(height: 18),
          Row(children: [
            Expanded(
              child: OutlinedButton.icon(
                onPressed: _saving ? null : () => _save(test: true),
                icon: const Icon(Icons.play_arrow_rounded),
                label: const Text('Probar'),
              ),
            ),
            const SizedBox(width: 12),
            Expanded(
              flex: 2,
              child: GradientButton(
                label: 'Guardar',
                icon: Icons.check_rounded,
                busy: _saving,
                onPressed: _save,
              ),
            ),
          ]),
        ]),
      ),
    );
  }
}

/// The LED blinking with the selected rhythm, plus its timeline.
class _Preview extends StatefulWidget {
  const _Preview({required this.color, required this.rule});
  final Color color;
  final Map<String, dynamic> rule;

  @override
  State<_Preview> createState() => _PreviewState();
}

class _PreviewState extends State<_Preview> with SingleTickerProviderStateMixin {
  late final AnimationController _c = AnimationController(vsync: this);

  List<(int, int)> get _segments {
    // (start, end) in ms of each "on" period; repeats separated by a longer pause.
    final r = widget.rule;
    final beeps = r['beeps'] as int, on = r['on'] as int, gap = r['gap'] as int, rep = r['rep'] as int;
    final out = <(int, int)>[];
    var t = 0;
    for (var k = 0; k < rep; k++) {
      for (var b = 0; b < beeps; b++) {
        out.add((t, t + on));
        t += on + gap;
      }
      t += 400;
    }
    return out;
  }

  int get _total => (_segments.isEmpty ? 0 : _segments.last.$2) + 900;

  void _restart() {
    _c
      ..duration = Duration(milliseconds: _total)
      ..repeat();
  }

  @override
  void initState() {
    super.initState();
    _restart();
  }

  @override
  void didUpdateWidget(_Preview old) {
    super.didUpdateWidget(old);
    if (_c.duration?.inMilliseconds != _total) _restart();
  }

  @override
  void dispose() {
    _c.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    final segs = _segments;
    final total = _total;
    return DpCard(
      margin: EdgeInsets.zero,
      padding: const EdgeInsets.fromLTRB(20, 22, 20, 18),
      child: AnimatedBuilder(
        animation: _c,
        builder: (context, _) {
          final t = _c.value * total;
          final lit = segs.any((s) => t >= s.$1 && t < s.$2);
          return Column(children: [
            GlowOrb(color: widget.color, size: 84, on: lit),
            const SizedBox(height: 20),
            SizedBox(
              height: 14,
              child: LayoutBuilder(builder: (context, box) {
                final w = box.maxWidth;
                return Stack(children: [
                  Container(
                    decoration: BoxDecoration(color: const Color(0xFF1C2647), borderRadius: BorderRadius.circular(7)),
                  ),
                  for (final s in segs)
                    Positioned(
                      left: w * s.$1 / total,
                      width: (w * (s.$2 - s.$1) / total).clamp(3, w),
                      top: 0,
                      bottom: 0,
                      child: Container(
                        decoration: BoxDecoration(color: widget.color, borderRadius: BorderRadius.circular(7)),
                      ),
                    ),
                  Positioned(
                    left: (w * t / total).clamp(0, w - 2),
                    top: -2,
                    bottom: -2,
                    child: Container(width: 2, color: Colors.white),
                  ),
                ]);
              }),
            ),
            const SizedBox(height: 10),
            Text(
              '${widget.rule['beeps']} × ${widget.rule['on']} ms'
              '${(widget.rule['rep'] as int) > 1 ? ' · se repite ${widget.rule['rep']} veces' : ''}',
              style: const TextStyle(color: DpColors.muted, fontSize: 13),
            ),
          ]);
        },
      ),
    );
  }
}

class _Swatch extends StatelessWidget {
  const _Swatch({required this.color, required this.selected, required this.onTap, this.icon});
  final Color color;
  final bool selected;
  final VoidCallback onTap;
  final IconData? icon;

  @override
  Widget build(BuildContext context) => GestureDetector(
        onTap: onTap,
        child: AnimatedContainer(
          duration: const Duration(milliseconds: 160),
          width: 44,
          height: 44,
          padding: const EdgeInsets.all(3),
          decoration: BoxDecoration(
            shape: BoxShape.circle,
            border: Border.all(color: selected ? Colors.white : Colors.transparent, width: 2.5),
          ),
          child: Container(
            decoration: BoxDecoration(
              color: color,
              shape: BoxShape.circle,
              boxShadow: [BoxShadow(color: color.withValues(alpha: selected ? 0.6 : 0.25), blurRadius: selected ? 14 : 6)],
            ),
            child: icon == null
                ? (selected ? const Icon(Icons.check_rounded, size: 20, color: Colors.black54) : null)
                : Icon(icon, size: 18, color: Colors.white),
          ),
        ),
      );
}

class _RhythmOption extends StatelessWidget {
  const _RhythmOption({required this.rhythm, required this.color, required this.selected, required this.onTap});
  final Rhythm rhythm;
  final Color color;
  final bool selected;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) => Padding(
        padding: const EdgeInsets.only(bottom: 8),
        child: Material(
          color: selected ? color.withValues(alpha: 0.13) : DpColors.card,
          borderRadius: BorderRadius.circular(16),
          child: InkWell(
            borderRadius: BorderRadius.circular(16),
            onTap: onTap,
            child: Container(
              padding: const EdgeInsets.symmetric(horizontal: 14, vertical: 12),
              decoration: BoxDecoration(
                borderRadius: BorderRadius.circular(16),
                border: Border.all(color: selected ? color.withValues(alpha: 0.7) : DpColors.stroke),
              ),
              child: Row(children: [
                Icon(rhythm.icon, color: selected ? color : DpColors.muted),
                const SizedBox(width: 14),
                Expanded(
                  child: Column(crossAxisAlignment: CrossAxisAlignment.start, children: [
                    Text(rhythm.name, style: const TextStyle(fontWeight: FontWeight.w700, fontSize: 15)),
                    Text(rhythm.description, style: const TextStyle(color: DpColors.muted, fontSize: 12.5)),
                  ]),
                ),
                _MiniTimeline(rhythm: rhythm, color: selected ? color : DpColors.faint),
                const SizedBox(width: 8),
                Icon(selected ? Icons.radio_button_checked_rounded : Icons.radio_button_off_rounded,
                    color: selected ? color : DpColors.faint),
              ]),
            ),
          ),
        ),
      );
}

class _MiniTimeline extends StatelessWidget {
  const _MiniTimeline({required this.rhythm, required this.color});
  final Rhythm rhythm;
  final Color color;

  @override
  Widget build(BuildContext context) {
    final bars = <Widget>[];
    for (var k = 0; k < rhythm.rep; k++) {
      for (var b = 0; b < rhythm.beeps; b++) {
        bars.add(Container(
          width: (rhythm.on / 40).clamp(3, 24).toDouble(),
          height: 10,
          margin: const EdgeInsets.only(right: 3),
          decoration: BoxDecoration(color: color, borderRadius: BorderRadius.circular(3)),
        ));
      }
      if (k < rhythm.rep - 1) bars.add(const SizedBox(width: 5));
    }
    return Row(mainAxisSize: MainAxisSize.min, children: bars);
  }
}

class _Stepper extends StatelessWidget {
  const _Stepper({
    required this.label,
    required this.value,
    required this.min,
    required this.max,
    required this.step,
    required this.onChanged,
    this.unit = '',
  });
  final String label, unit;
  final int value, min, max, step;
  final ValueChanged<int> onChanged;

  @override
  Widget build(BuildContext context) => Row(children: [
        Expanded(child: Text(label, style: const TextStyle(fontSize: 14.5))),
        IconButton(
          onPressed: value - step >= min ? () => onChanged(value - step) : null,
          icon: const Icon(Icons.remove_circle_outline_rounded),
        ),
        SizedBox(
          width: 64,
          child: Text(unit.isEmpty ? '$value' : '$value $unit',
              textAlign: TextAlign.center, style: const TextStyle(fontWeight: FontWeight.w700)),
        ),
        IconButton(
          onPressed: value + step <= max ? () => onChanged(value + step) : null,
          icon: const Icon(Icons.add_circle_outline_rounded),
        ),
      ]);
}
