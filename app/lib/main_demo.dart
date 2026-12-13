// Entry point of the web preview: the app with a simulated DeepPulse.
// flutter build web -t lib/main_demo.dart
import 'package:flutter/material.dart';

import 'ble/demo_link.dart';
import 'main.dart';
import 'screens/device_screen.dart';

void main() => runApp(DeepPulseApp(home: _DemoHome()));

/// Reopens the demo after "Desconectar", so the preview never ends on a blank page.
class _DemoHome extends StatelessWidget {
  @override
  Widget build(BuildContext context) => Navigator(
        onGenerateRoute: (_) => MaterialPageRoute(builder: (_) => _Restart()),
      );
}

class _Restart extends StatefulWidget {
  @override
  State<_Restart> createState() => _RestartState();
}

class _RestartState extends State<_Restart> {
  @override
  void initState() {
    super.initState();
    WidgetsBinding.instance.addPostFrameCallback((_) => _open());
  }

  Future<void> _open() async {
    while (mounted) {
      await Navigator.of(context).push(MaterialPageRoute(builder: (_) => DeviceScreen(link: DemoLink())));
    }
  }

  @override
  Widget build(BuildContext context) => const ColoredBox(color: Color(0xFF060A17));
}
