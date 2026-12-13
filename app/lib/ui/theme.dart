import 'package:flutter/material.dart';

/// DeepPulse visual identity: deep navy, soft glass cards, blue-violet accent.
class DpColors {
  static const bg = Color(0xFF060A17);
  static const bgTop = Color(0xFF0D1533);
  static const card = Color(0xFF111A33);
  static const cardHi = Color(0xFF172243);
  static const stroke = Color(0x1AFFFFFF);
  static const text = Color(0xFFEFF3FF);
  static const muted = Color(0xFF8E99BC);
  static const faint = Color(0xFF5A6488);
  static const accent = Color(0xFF5B8CFF);
  static const accent2 = Color(0xFFA56BFF);
  static const ok = Color(0xFF38DB98);
  static const warn = Color(0xFFFFB648);
  static const bad = Color(0xFFFF5C7C);

  static const accentGradient = LinearGradient(
    begin: Alignment.topLeft,
    end: Alignment.bottomRight,
    colors: [accent, accent2],
  );
}

ThemeData buildDpTheme() {
  final scheme = ColorScheme.fromSeed(
    seedColor: DpColors.accent,
    brightness: Brightness.dark,
  ).copyWith(
    primary: DpColors.accent,
    secondary: DpColors.accent2,
    surface: DpColors.bg,
    onSurface: DpColors.text,
    error: DpColors.bad,
  );
  final base = ThemeData(useMaterial3: true, colorScheme: scheme, brightness: Brightness.dark);
  return base.copyWith(
    scaffoldBackgroundColor: DpColors.bg,
    textTheme: base.textTheme.apply(bodyColor: DpColors.text, displayColor: DpColors.text),
    appBarTheme: const AppBarTheme(
      backgroundColor: Colors.transparent,
      surfaceTintColor: Colors.transparent,
      elevation: 0,
      centerTitle: false,
      titleTextStyle: TextStyle(fontSize: 22, fontWeight: FontWeight.w700, color: DpColors.text),
    ),
    navigationBarTheme: NavigationBarThemeData(
      backgroundColor: const Color(0xF20A1126),
      surfaceTintColor: Colors.transparent,
      indicatorColor: DpColors.accent.withValues(alpha: 0.22),
      height: 68,
      labelTextStyle: WidgetStateProperty.resolveWith((s) => TextStyle(
            fontSize: 12,
            fontWeight: s.contains(WidgetState.selected) ? FontWeight.w700 : FontWeight.w500,
            color: s.contains(WidgetState.selected) ? DpColors.text : DpColors.muted,
          )),
      iconTheme: WidgetStateProperty.resolveWith((s) => IconThemeData(
            color: s.contains(WidgetState.selected) ? DpColors.text : DpColors.muted,
          )),
    ),
    switchTheme: SwitchThemeData(
      thumbColor: WidgetStateProperty.resolveWith(
          (s) => s.contains(WidgetState.selected) ? Colors.white : DpColors.muted),
      trackColor: WidgetStateProperty.resolveWith(
          (s) => s.contains(WidgetState.selected) ? DpColors.accent : const Color(0xFF26304F)),
      trackOutlineColor: WidgetStateProperty.all(Colors.transparent),
    ),
    sliderTheme: SliderThemeData(
      activeTrackColor: DpColors.accent,
      inactiveTrackColor: const Color(0xFF26304F),
      thumbColor: Colors.white,
      overlayColor: DpColors.accent.withValues(alpha: 0.18),
      trackHeight: 6,
      valueIndicatorColor: DpColors.cardHi,
      valueIndicatorTextStyle: const TextStyle(color: DpColors.text, fontWeight: FontWeight.w600),
    ),
    bottomSheetTheme: const BottomSheetThemeData(
      backgroundColor: Color(0xFF0E1630),
      surfaceTintColor: Colors.transparent,
      showDragHandle: true,
      dragHandleColor: DpColors.faint,
      shape: RoundedRectangleBorder(borderRadius: BorderRadius.vertical(top: Radius.circular(28))),
    ),
    dialogTheme: const DialogThemeData(
      backgroundColor: Color(0xFF111A33),
      surfaceTintColor: Colors.transparent,
      shape: RoundedRectangleBorder(borderRadius: BorderRadius.all(Radius.circular(24))),
    ),
    snackBarTheme: SnackBarThemeData(
      behavior: SnackBarBehavior.floating,
      backgroundColor: DpColors.cardHi,
      contentTextStyle: const TextStyle(color: DpColors.text, fontWeight: FontWeight.w500),
      shape: RoundedRectangleBorder(borderRadius: BorderRadius.circular(14)),
    ),
    inputDecorationTheme: InputDecorationTheme(
      filled: true,
      fillColor: const Color(0xFF0A1128),
      hintStyle: const TextStyle(color: DpColors.faint),
      border: OutlineInputBorder(borderRadius: BorderRadius.circular(16), borderSide: BorderSide.none),
      enabledBorder: OutlineInputBorder(
          borderRadius: BorderRadius.circular(16), borderSide: const BorderSide(color: DpColors.stroke)),
      focusedBorder: OutlineInputBorder(
          borderRadius: BorderRadius.circular(16), borderSide: const BorderSide(color: DpColors.accent, width: 1.5)),
      contentPadding: const EdgeInsets.symmetric(horizontal: 18, vertical: 16),
    ),
    filledButtonTheme: FilledButtonThemeData(
      style: FilledButton.styleFrom(
        minimumSize: const Size(0, 52),
        shape: RoundedRectangleBorder(borderRadius: BorderRadius.circular(16)),
        textStyle: base.textTheme.labelLarge?.copyWith(fontSize: 15, fontWeight: FontWeight.w700),
      ),
    ),
    outlinedButtonTheme: OutlinedButtonThemeData(
      style: OutlinedButton.styleFrom(
        minimumSize: const Size(0, 52),
        foregroundColor: DpColors.text,
        side: const BorderSide(color: DpColors.stroke),
        shape: RoundedRectangleBorder(borderRadius: BorderRadius.circular(16)),
        textStyle: base.textTheme.labelLarge?.copyWith(fontSize: 15, fontWeight: FontWeight.w600),
      ),
    ),
    textButtonTheme: TextButtonThemeData(
      style: TextButton.styleFrom(
        foregroundColor: DpColors.accent,
        textStyle: base.textTheme.labelLarge?.copyWith(fontSize: 14.5, fontWeight: FontWeight.w600),
      ),
    ),
    dividerTheme: const DividerThemeData(color: DpColors.stroke, space: 1),
  );
}
