import 'dart:async';

import 'package:flutter/material.dart';
import 'package:flutter_blue_plus/flutter_blue_plus.dart';

import '../ble/deeppulse_device.dart';
import '../ble/demo_link.dart';
import '../ble/dp_link.dart';
import '../ui/theme.dart';
import '../ui/widgets.dart';
import 'device_screen.dart';

/// Finds DeepPulse boards nearby (they advertise the DeepPulse service UUID).
class ConnectScreen extends StatefulWidget {
  const ConnectScreen({super.key});

  @override
  State<ConnectScreen> createState() => _ConnectScreenState();
}

class _ConnectScreenState extends State<ConnectScreen> {
  final _results = <ScanResult>[];
  final _subs = <StreamSubscription<dynamic>>[];
  BluetoothAdapterState _adapter = BluetoothAdapterState.unknown;
  bool _scanning = false;
  String? _connecting;

  /// Boards already connected at system level (iOS keeps the ANCS link open,
  /// Android keeps the forwarder link). They stop advertising while connected.
  List<BluetoothDevice> _system = [];

  @override
  void initState() {
    super.initState();
    try {
      _subs.add(FlutterBluePlus.adapterState.listen((s) {
        setState(() => _adapter = s);
        if (s == BluetoothAdapterState.on) _scan();
      }, onError: (_) {}));
      _subs.add(FlutterBluePlus.scanResults.listen((r) {
        setState(() => _results
          ..clear()
          ..addAll(r));
      }, onError: (_) {}));
      _subs.add(FlutterBluePlus.isScanning.listen((v) {
        if (mounted) setState(() => _scanning = v);
      }, onError: (_) {}));
    } catch (_) {
      // No BLE on this platform (desktop previews): only the demo is available.
    }
  }

  @override
  void dispose() {
    for (final s in _subs) {
      s.cancel();
    }
    FlutterBluePlus.stopScan().catchError((_) {});
    super.dispose();
  }

  Future<void> _scan() async {
    try {
      final sys = await FlutterBluePlus.systemDevices([DpUuids.service]);
      if (mounted) setState(() => _system = sys);
      await FlutterBluePlus.startScan(withServices: [DpUuids.service], timeout: const Duration(seconds: 12));
    } catch (e) {
      _snack('No se pudo buscar: $e');
    }
  }

  Future<void> _connect(BluetoothDevice d) async {
    setState(() => _connecting = d.remoteId.str);
    await FlutterBluePlus.stopScan();
    final dev = DeepPulseDevice(d);
    try {
      await dev.connect();
      await dev.syncTime();
      if (!mounted) return;
      await _open(dev);
    } catch (e) {
      _snack('$e');
      try {
        await d.disconnect();
      } catch (_) {}
    } finally {
      if (mounted) setState(() => _connecting = null);
    }
  }

  Future<void> _open(DpLink link) =>
      Navigator.of(context).push(MaterialPageRoute(builder: (_) => DeviceScreen(link: link)));

  void _snack(String m) => ScaffoldMessenger.of(context).showSnackBar(SnackBar(content: Text(m)));

  @override
  Widget build(BuildContext context) {
    final off = _adapter != BluetoothAdapterState.on;
    final found = [
      for (final d in _system) (d, 'Ya conectado a este teléfono', null as int?),
      for (final r in _results.where((r) => !_system.any((d) => d.remoteId == r.device.remoteId)))
        (r.device, 'Cerca', r.rssi),
    ];
    return Scaffold(
      body: DpBackground(
        child: SafeArea(
          child: Padding(
            padding: const EdgeInsets.symmetric(horizontal: 20),
            child: Column(crossAxisAlignment: CrossAxisAlignment.stretch, children: [
              const SizedBox(height: 18),
              Row(children: [
                Container(
                  width: 38,
                  height: 38,
                  decoration: BoxDecoration(gradient: DpColors.accentGradient, borderRadius: BorderRadius.circular(12)),
                  child: const Icon(Icons.blur_on_rounded, color: Colors.white),
                ),
                const SizedBox(width: 12),
                const Text('DeepPulse', style: TextStyle(fontSize: 24, fontWeight: FontWeight.w800, letterSpacing: -0.5)),
              ]),
              const SizedBox(height: 8),
              Expanded(
                child: ListView(children: [
                  const SizedBox(height: 12),
                  Center(child: RadarPulse(active: !off && (_scanning || found.isEmpty))),
                  const SizedBox(height: 8),
                  Text(
                    off
                        ? 'Activa el Bluetooth'
                        : found.isEmpty
                            ? 'Buscando tu DeepPulse…'
                            : found.length == 1
                                ? 'Encontramos tu DeepPulse'
                                : 'Encontramos ${found.length} DeepPulse',
                    textAlign: TextAlign.center,
                    style: const TextStyle(fontSize: 22, fontWeight: FontWeight.w800),
                  ),
                  const SizedBox(height: 8),
                  Text(
                    off
                        ? 'DeepPulse se configura por Bluetooth. Actívalo en los ajustes del teléfono.'
                        : found.isEmpty
                            ? 'Acerca la placa al teléfono y comprueba que está encendida.'
                            : 'Tócalo para configurarlo.',
                    textAlign: TextAlign.center,
                    style: const TextStyle(color: DpColors.muted, fontSize: 15, height: 1.4),
                  ),
                  const SizedBox(height: 24),
                  for (final (d, label, rssi) in found)
                    DpCard(
                      onTap: _connecting == null ? () => _connect(d) : null,
                      padding: const EdgeInsets.all(16),
                      child: Row(children: [
                        const GlowOrb(
                          color: DpColors.accent,
                          size: 46,
                          child: Icon(Icons.blur_on_rounded, color: Colors.white, size: 24),
                        ),
                        const SizedBox(width: 16),
                        Expanded(
                          child: Column(crossAxisAlignment: CrossAxisAlignment.start, children: [
                            Text(d.platformName.isEmpty ? 'DeepPulse' : d.platformName,
                                style: const TextStyle(fontSize: 17, fontWeight: FontWeight.w700)),
                            const SizedBox(height: 3),
                            Text(label, style: const TextStyle(color: DpColors.muted, fontSize: 13)),
                          ]),
                        ),
                        if (rssi != null) ...[SignalBars(rssi, color: DpColors.accent), const SizedBox(width: 12)],
                        _connecting == d.remoteId.str
                            ? const SizedBox(width: 24, height: 24, child: CircularProgressIndicator(strokeWidth: 2.5))
                            : const Icon(Icons.arrow_forward_rounded, color: DpColors.accent),
                      ]),
                    ),
                  if (!off && found.isEmpty && !_scanning) ...[
                    const SizedBox(height: 4),
                    const _Tip(
                      icon: Icons.info_outline_rounded,
                      text: 'La placa atiende a un teléfono cada vez. Si está conectada a otro, apaga allí el Bluetooth.',
                    ),
                  ],
                ]),
              ),
              if (!off)
                Padding(
                  padding: const EdgeInsets.only(top: 8),
                  child: GradientButton(
                    label: _scanning ? 'Buscando…' : 'Buscar de nuevo',
                    icon: Icons.refresh_rounded,
                    busy: _scanning,
                    onPressed: _scan,
                  ),
                ),
              TextButton(
                onPressed: () => _open(DemoLink()),
                child: const Text('Ver la app en modo demostración'),
              ),
              const SizedBox(height: 8),
            ]),
          ),
        ),
      ),
    );
  }
}

class _Tip extends StatelessWidget {
  const _Tip({required this.icon, required this.text});
  final IconData icon;
  final String text;

  @override
  Widget build(BuildContext context) => Container(
        padding: const EdgeInsets.all(14),
        decoration: BoxDecoration(
          color: DpColors.card.withValues(alpha: 0.6),
          borderRadius: BorderRadius.circular(16),
        ),
        child: Row(crossAxisAlignment: CrossAxisAlignment.start, children: [
          Icon(icon, size: 20, color: DpColors.muted),
          const SizedBox(width: 10),
          Expanded(child: Text(text, style: const TextStyle(color: DpColors.muted, fontSize: 13.5, height: 1.4))),
        ]),
      );
}
