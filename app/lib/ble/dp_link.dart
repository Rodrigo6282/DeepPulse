/// What the UI needs from a DeepPulse: the real board over BLE
/// ([DeepPulseDevice]) or the simulated one of the demo mode ([DemoLink]).
abstract class DpLink {
  String get name;

  /// BLE address (used by the Android notification forwarder).
  String get id;

  /// Contents of the Info characteristic ("DeepPulse fw … proto … hw …").
  String get info;

  bool get isDemo;

  /// Emits false when the link drops.
  Stream<bool> get connection;

  Future<Map<String, dynamic>> command(String cmd, [Map<String, Object?> args = const {}]);
  Future<Map<String, dynamic>> state();
  Future<void> set(Map<String, Object?> values);
  Future<void> syncTime();
  Future<void> disconnect();
}
