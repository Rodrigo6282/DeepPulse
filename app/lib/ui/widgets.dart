import 'dart:math' as math;

import 'package:flutter/material.dart';

import 'theme.dart';

/// Full-screen background: navy with a soft glow at the top.
class DpBackground extends StatelessWidget {
  const DpBackground({super.key, required this.child, this.glow = DpColors.accent});
  final Widget child;
  final Color glow;

  @override
  Widget build(BuildContext context) => DecoratedBox(
        decoration: const BoxDecoration(
          gradient: LinearGradient(
            begin: Alignment.topCenter,
            end: Alignment.bottomCenter,
            colors: [DpColors.bgTop, DpColors.bg, DpColors.bg],
            stops: [0, 0.45, 1],
          ),
        ),
        child: Stack(children: [
          Positioned(
            top: -160,
            left: -60,
            right: -60,
            child: IgnorePointer(
              child: Container(
                height: 380,
                decoration: BoxDecoration(
                  shape: BoxShape.circle,
                  gradient: RadialGradient(colors: [glow.withValues(alpha: 0.20), glow.withValues(alpha: 0)]),
                ),
              ),
            ),
          ),
          Positioned.fill(child: child),
        ]),
      );
}

/// Rounded "glass" card used everywhere.
class DpCard extends StatelessWidget {
  const DpCard({
    super.key,
    required this.child,
    this.padding = const EdgeInsets.all(18),
    this.onTap,
    this.gradient,
    this.borderColor,
    this.margin = const EdgeInsets.only(bottom: 14),
  });
  final Widget child;
  final EdgeInsets padding;
  final EdgeInsets margin;
  final VoidCallback? onTap;
  final Gradient? gradient;
  final Color? borderColor;

  @override
  Widget build(BuildContext context) => Padding(
        padding: margin,
        child: Material(
          color: Colors.transparent,
          child: Ink(
            decoration: BoxDecoration(
              color: gradient == null ? DpColors.card : null,
              gradient: gradient,
              borderRadius: BorderRadius.circular(24),
              border: Border.all(color: borderColor ?? DpColors.stroke),
            ),
            child: InkWell(
              borderRadius: BorderRadius.circular(24),
              onTap: onTap,
              child: Padding(padding: padding, child: child),
            ),
          ),
        ),
      );
}

/// Title + optional explanation above a group of cards.
class SectionHeader extends StatelessWidget {
  const SectionHeader(this.title, {super.key, this.subtitle, this.trailing});
  final String title;
  final String? subtitle;
  final Widget? trailing;

  @override
  Widget build(BuildContext context) => Padding(
        padding: const EdgeInsets.fromLTRB(4, 6, 4, 14),
        child: Row(crossAxisAlignment: CrossAxisAlignment.end, children: [
          Expanded(
            child: Column(crossAxisAlignment: CrossAxisAlignment.start, children: [
              Text(title, style: const TextStyle(fontSize: 26, fontWeight: FontWeight.w800, letterSpacing: -0.5)),
              if (subtitle != null) ...[
                const SizedBox(height: 6),
                Text(subtitle!, style: const TextStyle(color: DpColors.muted, fontSize: 14.5, height: 1.35)),
              ],
            ]),
          ),
          ?trailing,
        ]),
      );
}

/// Small rounded label with a colored dot.
class StatusPill extends StatelessWidget {
  const StatusPill(this.label, {super.key, required this.color, this.dot = true});
  final String label;
  final Color color;
  final bool dot;

  @override
  Widget build(BuildContext context) => Container(
        padding: const EdgeInsets.symmetric(horizontal: 10, vertical: 5),
        decoration: BoxDecoration(
          color: color.withValues(alpha: 0.14),
          borderRadius: BorderRadius.circular(99),
        ),
        child: Row(mainAxisSize: MainAxisSize.min, children: [
          if (dot) ...[
            Container(width: 7, height: 7, decoration: BoxDecoration(color: color, shape: BoxShape.circle)),
            const SizedBox(width: 6),
          ],
          Flexible(
            child: Text(label,
                maxLines: 1,
                overflow: TextOverflow.ellipsis,
                style: TextStyle(color: color, fontSize: 12.5, fontWeight: FontWeight.w700)),
          ),
        ]),
      );
}

/// Rounded square with an icon, tinted with [color].
class IconBadge extends StatelessWidget {
  const IconBadge(this.icon, {super.key, this.color = DpColors.accent, this.size = 44});
  final IconData icon;
  final Color color;
  final double size;

  @override
  Widget build(BuildContext context) => Container(
        width: size,
        height: size,
        decoration: BoxDecoration(
          color: color.withValues(alpha: 0.16),
          borderRadius: BorderRadius.circular(size * 0.32),
        ),
        child: Icon(icon, color: color, size: size * 0.52),
      );
}

/// A glowing LED, optionally breathing. [child] goes in the middle.
class GlowOrb extends StatefulWidget {
  const GlowOrb({super.key, required this.color, this.size = 56, this.breathe = false, this.child, this.on = true});
  final Color color;
  final double size;
  final bool breathe;
  final bool on;
  final Widget? child;

  @override
  State<GlowOrb> createState() => _GlowOrbState();
}

class _GlowOrbState extends State<GlowOrb> with SingleTickerProviderStateMixin {
  late final AnimationController _c =
      AnimationController(vsync: this, duration: const Duration(milliseconds: 2400));

  @override
  void initState() {
    super.initState();
    if (widget.breathe) _c.repeat(reverse: true);
  }

  @override
  void didUpdateWidget(GlowOrb old) {
    super.didUpdateWidget(old);
    if (widget.breathe && !_c.isAnimating) _c.repeat(reverse: true);
    if (!widget.breathe && _c.isAnimating) _c.stop();
  }

  @override
  void dispose() {
    _c.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) => AnimatedBuilder(
        animation: _c,
        builder: (context, child) {
          final t = widget.breathe ? Curves.easeInOut.transform(_c.value) : 1.0;
          final c = widget.on ? widget.color : const Color(0xFF2A3354);
          return Container(
            width: widget.size,
            height: widget.size,
            decoration: BoxDecoration(
              shape: BoxShape.circle,
              gradient: RadialGradient(
                colors: [Color.lerp(c, Colors.white, 0.35)!, c],
                stops: const [0, 0.9],
              ),
              boxShadow: widget.on
                  ? [
                      BoxShadow(
                        color: c.withValues(alpha: 0.35 + 0.30 * t),
                        blurRadius: widget.size * (0.35 + 0.35 * t),
                        spreadRadius: widget.size * 0.04 * t,
                      ),
                    ]
                  : null,
            ),
            child: child,
          );
        },
        child: widget.child == null ? null : Center(child: widget.child),
      );
}

/// Expanding rings around a glowing orb: "looking for your DeepPulse".
class RadarPulse extends StatefulWidget {
  const RadarPulse({super.key, this.active = true, this.size = 230});
  final bool active;
  final double size;

  @override
  State<RadarPulse> createState() => _RadarPulseState();
}

class _RadarPulseState extends State<RadarPulse> with SingleTickerProviderStateMixin {
  late final AnimationController _c =
      AnimationController(vsync: this, duration: const Duration(milliseconds: 2600));

  @override
  void initState() {
    super.initState();
    if (widget.active) _c.repeat();
  }

  @override
  void didUpdateWidget(RadarPulse old) {
    super.didUpdateWidget(old);
    if (widget.active && !_c.isAnimating) _c.repeat();
    if (!widget.active && _c.isAnimating) _c.stop();
  }

  @override
  void dispose() {
    _c.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) => SizedBox(
        width: widget.size,
        height: widget.size,
        child: AnimatedBuilder(
          animation: _c,
          builder: (context, _) => CustomPaint(
            painter: _RingsPainter(widget.active ? _c.value : 0.35),
            child: const Center(
              child: GlowOrb(
                color: DpColors.accent,
                size: 74,
                breathe: true,
                child: Icon(Icons.sensors_rounded, color: Colors.white, size: 34),
              ),
            ),
          ),
        ),
      );
}

class _RingsPainter extends CustomPainter {
  _RingsPainter(this.t);
  final double t;

  @override
  void paint(Canvas canvas, Size size) {
    final center = size.center(Offset.zero);
    final maxR = size.width / 2;
    for (var i = 0; i < 3; i++) {
      final p = (t + i / 3) % 1.0;
      final r = 40 + (maxR - 40) * p;
      final paint = Paint()
        ..style = PaintingStyle.stroke
        ..strokeWidth = 2
        ..color = DpColors.accent.withValues(alpha: (1 - p) * 0.55);
      canvas.drawCircle(center, r, paint);
    }
  }

  @override
  bool shouldRepaint(_RingsPainter old) => old.t != t;
}

/// WiFi signal strength as 4 bars.
class SignalBars extends StatelessWidget {
  const SignalBars(this.rssi, {super.key, this.color = DpColors.text});
  final int rssi;
  final Color color;

  int get level => rssi >= -55 ? 4 : rssi >= -67 ? 3 : rssi >= -78 ? 2 : rssi > -100 ? 1 : 0;

  @override
  Widget build(BuildContext context) => Row(
        mainAxisSize: MainAxisSize.min,
        crossAxisAlignment: CrossAxisAlignment.end,
        children: [
          for (var i = 0; i < 4; i++)
            Container(
              width: 4,
              height: 6.0 + i * 4,
              margin: const EdgeInsets.only(left: 2),
              decoration: BoxDecoration(
                color: i < level ? color : color.withValues(alpha: 0.2),
                borderRadius: BorderRadius.circular(2),
              ),
            ),
        ],
      );
}

/// Slider that shows its value live and saves when the finger is lifted.
class LiveSlider extends StatefulWidget {
  const LiveSlider({
    super.key,
    required this.value,
    required this.onDone,
    this.min = 0,
    this.max = 100,
    this.enabled = true,
    this.leading,
    this.trailing,
  });
  final int value, min, max;
  final bool enabled;
  final ValueChanged<int> onDone;
  final IconData? leading, trailing;

  @override
  State<LiveSlider> createState() => _LiveSliderState();
}

class _LiveSliderState extends State<LiveSlider> {
  double? _v;

  @override
  Widget build(BuildContext context) {
    final v = (_v ?? widget.value.toDouble()).clamp(widget.min.toDouble(), widget.max.toDouble());
    final color = widget.enabled ? DpColors.muted : DpColors.faint;
    return Row(children: [
      if (widget.leading != null) Icon(widget.leading, size: 20, color: color),
      Expanded(
        child: Slider(
          value: v,
          min: widget.min.toDouble(),
          max: widget.max.toDouble(),
          onChanged: widget.enabled ? (x) => setState(() => _v = x) : null,
          onChangeEnd: (x) {
            widget.onDone(x.round());
            _v = null;
          },
        ),
      ),
      if (widget.trailing != null) Icon(widget.trailing, size: 22, color: color),
      SizedBox(
        width: 52,
        child: Text('${v.round()} %',
            textAlign: TextAlign.end,
            style: TextStyle(fontWeight: FontWeight.w700, color: widget.enabled ? DpColors.text : DpColors.faint)),
      ),
    ]);
  }
}

/// A labelled row with a switch, used inside cards.
class SwitchRow extends StatelessWidget {
  const SwitchRow({
    super.key,
    required this.icon,
    required this.title,
    required this.value,
    required this.onChanged,
    this.subtitle,
    this.color = DpColors.accent,
  });
  final IconData icon;
  final String title;
  final String? subtitle;
  final bool value;
  final ValueChanged<bool>? onChanged;
  final Color color;

  @override
  Widget build(BuildContext context) => Row(children: [
        IconBadge(icon, color: value ? color : DpColors.faint),
        const SizedBox(width: 14),
        Expanded(
          child: Column(crossAxisAlignment: CrossAxisAlignment.start, children: [
            Text(title, style: const TextStyle(fontSize: 16, fontWeight: FontWeight.w700)),
            if (subtitle != null) ...[
              const SizedBox(height: 2),
              Text(subtitle!, style: const TextStyle(color: DpColors.muted, fontSize: 13)),
            ],
          ]),
        ),
        Switch(value: value, onChanged: onChanged),
      ]);
}

/// Row that opens something: icon, title, subtitle, chevron.
class NavRow extends StatelessWidget {
  const NavRow({
    super.key,
    required this.icon,
    required this.title,
    this.subtitle,
    this.onTap,
    this.color = DpColors.accent,
    this.danger = false,
  });
  final IconData icon;
  final String title;
  final String? subtitle;
  final VoidCallback? onTap;
  final Color color;
  final bool danger;

  @override
  Widget build(BuildContext context) => InkWell(
        borderRadius: BorderRadius.circular(16),
        onTap: onTap,
        child: Padding(
          padding: const EdgeInsets.symmetric(vertical: 10),
          child: Row(children: [
            IconBadge(icon, color: danger ? DpColors.bad : color, size: 40),
            const SizedBox(width: 14),
            Expanded(
              child: Column(crossAxisAlignment: CrossAxisAlignment.start, children: [
                Text(title,
                    style: TextStyle(
                        fontSize: 15.5, fontWeight: FontWeight.w600, color: danger ? DpColors.bad : DpColors.text)),
                if (subtitle != null) ...[
                  const SizedBox(height: 2),
                  Text(subtitle!, style: const TextStyle(color: DpColors.muted, fontSize: 13)),
                ],
              ]),
            ),
            const Icon(Icons.chevron_right_rounded, color: DpColors.faint),
          ]),
        ),
      );
}

/// Button filled with the accent gradient.
class GradientButton extends StatelessWidget {
  const GradientButton({super.key, required this.label, this.icon, this.onPressed, this.busy = false});
  final String label;
  final IconData? icon;
  final VoidCallback? onPressed;
  final bool busy;

  @override
  Widget build(BuildContext context) {
    final enabled = onPressed != null && !busy;
    return Opacity(
      opacity: enabled || busy ? 1 : 0.45,
      child: DecoratedBox(
        decoration: BoxDecoration(
          gradient: DpColors.accentGradient,
          borderRadius: BorderRadius.circular(16),
          boxShadow: enabled
              ? [BoxShadow(color: DpColors.accent.withValues(alpha: 0.35), blurRadius: 18, offset: const Offset(0, 6))]
              : null,
        ),
        child: Material(
          color: Colors.transparent,
          child: InkWell(
            borderRadius: BorderRadius.circular(16),
            onTap: enabled ? onPressed : null,
            child: SizedBox(
              height: 54,
              child: Center(
                child: busy
                    ? const SizedBox(
                        width: 22, height: 22, child: CircularProgressIndicator(strokeWidth: 2.5, color: Colors.white))
                    : Row(mainAxisSize: MainAxisSize.min, children: [
                        if (icon != null) ...[Icon(icon, color: Colors.white, size: 20), const SizedBox(width: 8)],
                        Text(label,
                            style: const TextStyle(color: Colors.white, fontSize: 15.5, fontWeight: FontWeight.w700)),
                      ]),
              ),
            ),
          ),
        ),
      ),
    );
  }
}

/// Circular progress with a percentage inside.
class ProgressRing extends StatelessWidget {
  const ProgressRing({super.key, required this.value, this.size = 96});
  final double value;
  final double size;

  @override
  Widget build(BuildContext context) => SizedBox(
        width: size,
        height: size,
        child: CustomPaint(
          painter: _RingPainter(value),
          child: Center(
            child: Text('${(value * 100).round()} %',
                style: const TextStyle(fontSize: 20, fontWeight: FontWeight.w800)),
          ),
        ),
      );
}

class _RingPainter extends CustomPainter {
  _RingPainter(this.v);
  final double v;

  @override
  void paint(Canvas canvas, Size size) {
    final rect = Offset.zero & size;
    final stroke = size.width * 0.09;
    final r = rect.deflate(stroke / 2);
    canvas.drawArc(r, 0, math.pi * 2, false,
        Paint()
          ..style = PaintingStyle.stroke
          ..strokeWidth = stroke
          ..color = const Color(0xFF26304F));
    canvas.drawArc(
        r,
        -math.pi / 2,
        math.pi * 2 * v.clamp(0, 1),
        false,
        Paint()
          ..style = PaintingStyle.stroke
          ..strokeWidth = stroke
          ..strokeCap = StrokeCap.round
          ..shader = const SweepGradient(colors: [DpColors.accent, DpColors.accent2, DpColors.accent])
              .createShader(rect));
  }

  @override
  bool shouldRepaint(_RingPainter old) => old.v != v;
}

/// Common scroll container of every tab (room for the floating nav bar).
class TabScroll extends StatelessWidget {
  const TabScroll({super.key, required this.children});
  final List<Widget> children;

  @override
  Widget build(BuildContext context) => ListView(
        padding: const EdgeInsets.fromLTRB(18, 14, 18, 110),
        children: children,
      );
}

String twoDigits(int n) => n.toString().padLeft(2, '0');
