import 'dart:async';

import 'package:flutter/material.dart';

import '../ble/dp_link.dart';
import '../device_controller.dart';
import '../ui/theme.dart';
import '../ui/widgets.dart';
import 'tabs/alerts_tab.dart';
import 'tabs/apps_tab.dart';
import 'tabs/home_tab.dart';
import 'tabs/network_tab.dart';
import 'tabs/system_tab.dart';

/// Shell of a connected DeepPulse: five tabs sharing one [DeviceController].
class DeviceScreen extends StatefulWidget {
  const DeviceScreen({super.key, required this.link, this.initialTab = 0});
  final DpLink link;
  final int initialTab;

  @override
  State<DeviceScreen> createState() => _DeviceScreenState();
}

class _DeviceScreenState extends State<DeviceScreen> {
  late final DeviceController c = DeviceController(widget.link, onMessage: _snack);
  late int _tab = widget.initialTab;
  StreamSubscription<bool>? _connSub;

  @override
  void initState() {
    super.initState();
    c.start();
    _connSub = widget.link.connection.listen((up) {
      if (!up && mounted) {
        _snack('Se perdió la conexión con el DeepPulse');
        Navigator.of(context).maybePop();
      }
    });
  }

  @override
  void dispose() {
    _connSub?.cancel();
    c.dispose();
    widget.link.disconnect();
    super.dispose();
  }

  void _snack(String m) {
    if (!mounted) return;
    ScaffoldMessenger.of(context)
      ..hideCurrentSnackBar()
      ..showSnackBar(SnackBar(content: Text(m), duration: const Duration(seconds: 2)));
  }

  void _go(int tab) => setState(() => _tab = tab);

  @override
  Widget build(BuildContext context) => Scaffold(
        extendBody: true,
        body: DpBackground(
          child: SafeArea(
            bottom: false,
            child: ListenableBuilder(
              listenable: c,
              builder: (context, _) {
                if (c.state == null) {
                  return const Center(
                    child: Column(mainAxisSize: MainAxisSize.min, children: [
                      GlowOrb(color: DpColors.accent, size: 64, breathe: true),
                      SizedBox(height: 22),
                      Text('Leyendo la configuración…', style: TextStyle(color: DpColors.muted)),
                    ]),
                  );
                }
                return AnimatedSwitcher(
                  duration: const Duration(milliseconds: 220),
                  child: KeyedSubtree(
                    key: ValueKey(_tab),
                    child: switch (_tab) {
                      0 => HomeTab(c: c, onNavigate: _go),
                      1 => AppsTab(c: c),
                      2 => AlertsTab(c: c),
                      3 => NetworkTab(c: c),
                      _ => SystemTab(c: c),
                    },
                  ),
                );
              },
            ),
          ),
        ),
        bottomNavigationBar: NavigationBar(
          selectedIndex: _tab,
          onDestinationSelected: _go,
          destinations: const [
            NavigationDestination(
                icon: Icon(Icons.home_outlined), selectedIcon: Icon(Icons.home_rounded), label: 'Inicio'),
            NavigationDestination(
                icon: Icon(Icons.palette_outlined), selectedIcon: Icon(Icons.palette_rounded), label: 'Apps'),
            NavigationDestination(
                icon: Icon(Icons.notifications_outlined),
                selectedIcon: Icon(Icons.notifications_rounded),
                label: 'Aviso'),
            NavigationDestination(
                icon: Icon(Icons.wifi_rounded), selectedIcon: Icon(Icons.wifi_rounded), label: 'Conexión'),
            NavigationDestination(
                icon: Icon(Icons.system_update_outlined),
                selectedIcon: Icon(Icons.system_update_rounded),
                label: 'Sistema'),
          ],
        ),
      );
}
