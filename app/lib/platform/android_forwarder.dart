import 'dart:io';

import 'package:flutter/services.dart';

/// Android only: the native NotificationListenerService (Kotlin) forwards each
/// new notification (package name + category, never its text) to the paired
/// DeepPulse on its own BLE connection, also when this UI is closed.
class AndroidForwarder {
  static const _ch = MethodChannel('dev.dsd.deeppulse/forwarder');

  static bool get supported => Platform.isAndroid;

  /// Whether the user granted "Notification access" to DeepPulse.
  static Future<bool> hasAccess() async =>
      supported && (await _ch.invokeMethod<bool>('hasAccess') ?? false);

  /// Opens the system screen where notification access is granted.
  static Future<void> openAccessSettings() => _ch.invokeMethod('openAccessSettings');

  /// BLE address of the DeepPulse that receives the notifications (null = off).
  static Future<void> setTarget(String? address) => _ch.invokeMethod('setTarget', {'address': address});

  static Future<String?> target() async => supported ? _ch.invokeMethod<String>('getTarget') : null;

  /// Number of notifications forwarded since the service started (diagnostics).
  static Future<int> forwardedCount() async =>
      supported ? (await _ch.invokeMethod<int>('forwardedCount') ?? 0) : 0;
}
