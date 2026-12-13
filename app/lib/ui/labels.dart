import 'package:flutter/material.dart';

import 'theme.dart';

/// How each firmware rule is shown.
class AppMeta {
  const AppMeta(this.name, this.icon, this.hint);
  final String name;
  final IconData icon;
  final String hint;
}

const appMeta = <String, AppMeta>{
  'call': AppMeta('Llamadas', Icons.call_rounded, 'Llamadas entrantes y perdidas'),
  'whatsapp': AppMeta('WhatsApp', Icons.chat_rounded, 'Mensajes y grupos'),
  'slack': AppMeta('Slack', Icons.tag_rounded, 'Desde el teléfono o Slack directo'),
  'discord': AppMeta('Discord', Icons.headset_mic_rounded, 'Mensajes y menciones'),
  'messenger': AppMeta('Messenger', Icons.forum_rounded, 'Facebook Messenger'),
  'other': AppMeta('Otras apps', Icons.apps_rounded, 'Correo, Telegram, Instagram y el resto'),
};

AppMeta metaFor(String key) => appMeta[key] ?? AppMeta(key, Icons.notifications_rounded, '');

/// Colors that look good on the RGB LED.
const ledPalette = <String>[
  'ff0000', 'ff4d00', 'ffb000', 'ffee00', //
  '7dff00', '00ff00', '00ffa0', '00e5ff',
  '00a0ff', '3c3cff', '8a00ff', 'c800ff',
  'ff00b4', 'ff2a6d', 'ffffff', 'ffd2a0',
];

Color colorFromHex(String hex) => Color(int.parse('ff${hex.padLeft(6, '0')}', radix: 16));

String hexFromColor(Color c) => (c.toARGB32() & 0xffffff).toRadixString(16).padLeft(6, '0');

/// Ready-made rhythms: beeps, on ms, gap ms, repeats.
class Rhythm {
  const Rhythm(this.name, this.description, this.beeps, this.on, this.gap, this.rep, this.icon);
  final String name, description;
  final int beeps, on, gap, rep;
  final IconData icon;

  bool matches(Map<String, dynamic> r) =>
      r['beeps'] == beeps && r['on'] == on && r['gap'] == gap && r['rep'] == rep;
}

const rhythms = <Rhythm>[
  Rhythm('Suave', 'Un toque corto', 1, 150, 100, 1, Icons.water_drop_rounded),
  Rhythm('Doble', 'Dos toques rápidos', 2, 100, 120, 1, Icons.more_horiz_rounded),
  Rhythm('Triple', 'Tres toques muy rápidos', 3, 60, 80, 1, Icons.graphic_eq_rounded),
  Rhythm('Largo', 'Un aviso de un segundo', 1, 1000, 100, 1, Icons.horizontal_rule_rounded),
  Rhythm('Insistente', 'Se repite tres veces', 3, 300, 300, 3, Icons.campaign_rounded),
];

String rhythmName(Map<String, dynamic> r) {
  for (final x in rhythms) {
    if (x.matches(r)) return x.name;
  }
  return 'Personalizado';
}

// ------------------------------------------------------------------ status
class StatusText {
  const StatusText(this.label, this.color);
  final String label;
  final Color color;
}

StatusText wifiStatus(Map<String, dynamic> w) {
  if (w['en'] == false) return const StatusText('Apagado', DpColors.faint);
  if ((w['ssid'] as String).isEmpty) return const StatusText('Sin configurar', DpColors.faint);
  return switch (w['state']) {
    'connected' => const StatusText('Conectado', DpColors.ok),
    'connecting' => const StatusText('Conectando…', DpColors.warn),
    'failed' => const StatusText('No conecta', DpColors.bad),
    _ => const StatusText('En reposo', DpColors.muted),
  };
}

StatusText slackStatus(Map<String, dynamic> s) {
  if (s['en'] != true) return const StatusText('Apagado', DpColors.faint);
  if (s['token_set'] != true) return const StatusText('Falta el token', DpColors.warn);
  return switch (s['state']) {
    'connected' => const StatusText('Conectado', DpColors.ok),
    'connecting' => const StatusText('Conectando…', DpColors.warn),
    'auth_error' => const StatusText('Token no válido', DpColors.bad),
    'error' => const StatusText('Reintentando…', DpColors.warn),
    _ => const StatusText('Esperando WiFi', DpColors.muted),
  };
}

StatusText otaStatus(Map<String, dynamic> o, {required bool auto}) => switch (o['state']) {
      'checking' => const StatusText('Buscando…', DpColors.warn),
      'up_to_date' => const StatusText('Al día', DpColors.ok),
      'available' => StatusText('Nueva: ${o['latest']}', DpColors.accent),
      'downloading' => StatusText('Instalando ${o['progress']} %', DpColors.accent),
      'rebooting' => const StatusText('Reiniciando…', DpColors.accent),
      'error' => const StatusText('Error al buscar', DpColors.bad),
      _ => StatusText(auto ? 'Automáticas' : 'Manuales', DpColors.muted),
    };

/// Charger state as read from the MCP73833 STAT pins. Rev.A cannot measure
/// the battery voltage (BAT_MON is on IO7, which has no ADC), so there is no
/// percentage. Without PG, "no USB" and "charger fault" read the same.
({IconData icon, String title, String detail, StatusText status}) chargerInfo(Object? c) => switch (c) {
      'CHARGING' => (
          icon: Icons.battery_charging_full_rounded,
          title: 'Batería',
          detail: 'Cargando por USB',
          status: const StatusText('Cargando', DpColors.accent),
        ),
      'COMPLETE' => (
          icon: Icons.battery_full_rounded,
          title: 'Batería',
          detail: 'Carga completa, puedes desconectar el USB',
          status: const StatusText('Llena', DpColors.ok),
        ),
      _ => (
          icon: Icons.battery_std_rounded,
          title: 'Batería',
          detail: 'Funcionando con batería (esta placa no mide el %)',
          status: const StatusText('Sin USB', DpColors.muted),
        ),
    };

String otaErrorText(String e) => switch (e) {
      'no home WiFi connection' => 'La placa no tiene WiFi de casa',
      'no release published' => 'Todavía no hay versiones publicadas',
      '' => '',
      _ => e,
    };
