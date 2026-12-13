// Renders every screen of the demo mode with the real fonts and saves it as a
// PNG in test/goldens/ (run with --update-goldens to refresh the images).
import 'dart:io';

import 'package:deeppulse/ble/demo_link.dart';
import 'package:deeppulse/main.dart';
import 'package:deeppulse/screens/device_screen.dart';
import 'package:flutter/material.dart';
import 'package:flutter/rendering.dart' show debugDisableShadows;
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';

Future<void> _loadFonts() async {
  final root = Platform.environment['FLUTTER_ROOT'] ?? 'C:/Users/rodri/dev/flutter';
  final dir = '$root/bin/cache/artifacts/material_fonts';
  Future<ByteData> bytes(String f) async => ByteData.sublistView(await File('$dir/$f').readAsBytes());
  final roboto = FontLoader('Roboto');
  for (final f in ['roboto-regular.ttf', 'roboto-medium.ttf', 'roboto-bold.ttf', 'roboto-black.ttf']) {
    roboto.addFont(bytes(f));
  }
  await roboto.load();
  await (FontLoader('MaterialIcons')..addFont(bytes('materialicons-regular.otf'))).load();
}

void main() {
  setUpAll(_loadFonts);

  Future<void> shoot(WidgetTester t, String name) async {
    await t.pump(const Duration(milliseconds: 700));
    await expectLater(find.byType(MaterialApp), matchesGoldenFile('goldens/$name.png'));
  }

  Future<void> openDemo(WidgetTester t, {int tab = 0}) async {
    // flutter_test draws shadows as solid shapes by default; show them as on a phone.
    debugDisableShadows = false;
    t.view.physicalSize = const Size(412 * 2.5, 915 * 2.5);
    t.view.devicePixelRatio = 2.5;
    await t.pumpWidget(DeepPulseApp(home: DeviceScreen(link: DemoLink(), initialTab: tab)));
    await t.pump(const Duration(milliseconds: 400)); // first state read
    await t.pump(const Duration(milliseconds: 400));
  }

  Future<void> close(WidgetTester t) async {
    await t.pumpWidget(const SizedBox());
    await t.pump(const Duration(seconds: 1));
    debugDisableShadows = true;
  }

  testWidgets('home', (t) async {
    await openDemo(t);
    await shoot(t, '1_inicio');
    await close(t);
  });

  testWidgets('apps', (t) async {
    await openDemo(t, tab: 1);
    await shoot(t, '2_apps');
    await t.tap(find.text('WhatsApp'));
    await t.pump(const Duration(milliseconds: 500));
    await shoot(t, '3_editor_app');
    await close(t);
  });

  testWidgets('alerts', (t) async {
    await openDemo(t, tab: 2);
    await shoot(t, '4_aviso');
    await t.drag(find.byType(ListView).first, const Offset(0, -500));
    await shoot(t, '5_aviso_horario');
    await close(t);
  });

  testWidgets('network', (t) async {
    await openDemo(t, tab: 3);
    await shoot(t, '6_conexion');
    await t.tap(find.text('Cambiar red'));
    await t.pump(const Duration(milliseconds: 1800)); // demo scan
    await shoot(t, '7_wifi');
    await close(t);
  });

  testWidgets('slack token', (t) async {
    await openDemo(t, tab: 3);
    await t.tap(find.text('Cambiar token'));
    await t.pump(const Duration(milliseconds: 500));
    await shoot(t, '8_slack_token');
    await close(t);
  });

  testWidgets('system', (t) async {
    await openDemo(t, tab: 4);
    await shoot(t, '9_sistema');
    await close(t);
  });
}
