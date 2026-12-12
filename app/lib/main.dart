import 'package:flutter/material.dart';

import 'screens/connect_screen.dart';

void main() => runApp(const DeepPulseApp());

class DeepPulseApp extends StatelessWidget {
  const DeepPulseApp({super.key});

  @override
  Widget build(BuildContext context) {
    const seed = Color(0xFF4F8CFF);
    return MaterialApp(
      title: 'DeepPulse',
      debugShowCheckedModeBanner: false,
      themeMode: ThemeMode.dark,
      darkTheme: ThemeData(
        useMaterial3: true,
        colorScheme: ColorScheme.fromSeed(seedColor: seed, brightness: Brightness.dark)
            .copyWith(surface: const Color(0xFF0B1020)),
        scaffoldBackgroundColor: const Color(0xFF0B1020),
        cardTheme: const CardThemeData(
          color: Color(0xFF141B2F),
          shape: RoundedRectangleBorder(borderRadius: BorderRadius.all(Radius.circular(16))),
        ),
      ),
      theme: ThemeData(useMaterial3: true, colorSchemeSeed: seed),
      home: const ConnectScreen(),
    );
  }
}
