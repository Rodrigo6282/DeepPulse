import 'dart:async';

import 'package:flutter/material.dart';
import 'package:flutter_blue_plus/flutter_blue_plus.dart';

import '../ble/deeppulse_device.dart';
import 'device_screen.dart';

/// Finds DeepPulse boards nearby (they advertise the DeepPulse service UUID).
class ConnectScreen extends StatefulWidget {
  const ConnectScreen({super.key});

  @override
  State<ConnectScreen> createState() => _ConnectScreenState();
}

class _ConnectScreenState extends State<ConnectScreen> {
  final _results = <ScanResult>[];
  StreamSubscription<List<ScanResult>>? _scanSub;
  StreamSubscription<BluetoothAdapterState>? _adapterSub;
  BluetoothAdapterState _adapter = BluetoothAdapterState.unknown;
  bool _scanning = false;
  String? _connecting;

  @override
  void initState() {
    super.initState();
    _adapterSub = FlutterBluePlus.adapterState.listen((s) {
      setState(() => _adapter = s);
      if (s == BluetoothAdapterState.on) _scan();
    });
    _scanSub = FlutterBluePlus.scanResults.listen((r) {
      setState(() => _results
        ..clear()
        ..addAll(r));
    });
    FlutterBluePlus.isScanning.listen((v) {
      if (mounted) setState(() => _scanning = v);
    });
  }

  @override
  void dispose() {
    _scanSub?.cancel();
    _adapterSub?.cancel();
    FlutterBluePlus.stopScan();
    super.dispose();
  }

  /// Boards already connected at system level (iOS keeps the ANCS link open,
  /// Android keeps the forwarder link). They stop advertising while connected.
  List<BluetoothDevice> _system = [];

  Future<void> _scan() async {
    try {
      final sys = await FlutterBluePlus.systemDevices([DpUuids.service]);
      if (mounted) setState(() => _system = sys);
      await FlutterBluePlus.startScan(withServices: [DpUuids.service], timeout: const Duration(seconds: 10));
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
      await Navigator.of(context).push(MaterialPageRoute(builder: (_) => DeviceScreen(device: dev)));
    } catch (e) {
      _snack('$e');
      try {
        await d.disconnect();
      } catch (_) {}
    } finally {
      if (mounted) setState(() => _connecting = null);
    }
  }

  void _snack(String m) => ScaffoldMessenger.of(context).showSnackBar(SnackBar(content: Text(m)));

  @override
  Widget build(BuildContext context) {
    final off = _adapter != BluetoothAdapterState.on;
    return Scaffold(
      appBar: AppBar(title: const Text('DeepPulse')),
      floatingActionButton: off
          ? null
          : FloatingActionButton.extended(
              onPressed: _scanning ? null : _scan,
              icon: _scanning
                  ? const SizedBox(width: 18, height: 18, child: CircularProgressIndicator(strokeWidth: 2))
                  : const Icon(Icons.search),
              label: Text(_scanning ? 'Buscando…' : 'Buscar'),
            ),
      body: off
          ? const _Hint(icon: Icons.bluetooth_disabled, text: 'Activa el Bluetooth para buscar tu DeepPulse.')
          : _results.isEmpty && _system.isEmpty
              ? const _Hint(
                  icon: Icons.sensors,
                  text: 'Acerca el DeepPulse al teléfono.\n\nSi ya está emparejado con otro teléfono, '
                      'desconéctalo primero: la placa atiende a un teléfono cada vez.')
              : ListView(
                  padding: const EdgeInsets.all(16),
                  children: [
                    for (final d in _system)
                      Card(
                        child: ListTile(
                          leading: const Icon(Icons.link, size: 36),
                          title: Text(d.platformName.isEmpty ? 'DeepPulse' : d.platformName),
                          subtitle: const Text('Ya conectado a este teléfono'),
                          trailing: _connecting == d.remoteId.str
                              ? const CircularProgressIndicator()
                              : const Icon(Icons.chevron_right),
                          onTap: _connecting == null ? () => _connect(d) : null,
                        ),
                      ),
                    for (final r in _results.where((r) => !_system.any((d) => d.remoteId == r.device.remoteId)))
                      Card(
                        child: ListTile(
                          leading: const Icon(Icons.blur_circular, size: 36),
                          title: Text(r.device.platformName.isEmpty ? 'DeepPulse' : r.device.platformName),
                          subtitle: Text('${r.device.remoteId.str} · ${r.rssi} dBm'),
                          trailing: _connecting == r.device.remoteId.str
                              ? const CircularProgressIndicator()
                              : const Icon(Icons.chevron_right),
                          onTap: _connecting == null ? () => _connect(r.device) : null,
                        ),
                      ),
                  ],
                ),
    );
  }
}

class _Hint extends StatelessWidget {
  const _Hint({required this.icon, required this.text});
  final IconData icon;
  final String text;

  @override
  Widget build(BuildContext context) => Center(
        child: Padding(
          padding: const EdgeInsets.all(32),
          child: Column(mainAxisSize: MainAxisSize.min, children: [
            Icon(icon, size: 64, color: Theme.of(context).colorScheme.primary),
            const SizedBox(height: 16),
            Text(text, textAlign: TextAlign.center),
          ]),
        ),
      );
}
