import 'package:flutter/material.dart';
import 'package:flutter/services.dart';

import 'screens/connect_screen.dart';
import 'ui/theme.dart';

void main() {
  WidgetsFlutterBinding.ensureInitialized();
  SystemChrome.setSystemUIOverlayStyle(const SystemUiOverlayStyle(
    statusBarColor: Colors.transparent,
    statusBarIconBrightness: Brightness.light,
    systemNavigationBarColor: DpColors.bg,
  ));
  runApp(const DeepPulseApp());
}

class DeepPulseApp extends StatelessWidget {
  const DeepPulseApp({super.key, this.home});

  /// Overrides the first screen (used by the demo preview and the tests).
  final Widget? home;

  @override
  Widget build(BuildContext context) => MaterialApp(
        title: 'DeepPulse',
        debugShowCheckedModeBanner: false,
        theme: buildDpTheme(),
        home: home ?? const ConnectScreen(),
      );
}
