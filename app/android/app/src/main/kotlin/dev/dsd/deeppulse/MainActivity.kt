package dev.dsd.deeppulse

import android.content.ComponentName
import android.content.Context
import android.content.Intent
import android.provider.Settings
import io.flutter.embedding.android.FlutterActivity
import io.flutter.embedding.engine.FlutterEngine
import io.flutter.plugin.common.MethodChannel

class MainActivity : FlutterActivity() {
    override fun configureFlutterEngine(flutterEngine: FlutterEngine) {
        super.configureFlutterEngine(flutterEngine)
        MethodChannel(flutterEngine.dartExecutor.binaryMessenger, "dev.dsd.deeppulse/forwarder")
            .setMethodCallHandler { call, result ->
                when (call.method) {
                    "hasAccess" -> result.success(hasNotificationAccess())
                    "openAccessSettings" -> {
                        startActivity(Intent(Settings.ACTION_NOTIFICATION_LISTENER_SETTINGS))
                        result.success(null)
                    }
                    "setTarget" -> {
                        val address = call.argument<String>("address")
                        getSharedPreferences(NotificationForwarder.PREFS, Context.MODE_PRIVATE).edit()
                            .putString(NotificationForwarder.KEY_TARGET, address).apply()
                        NotificationForwarder.instance?.reloadTarget()
                        result.success(null)
                    }
                    "getTarget" -> result.success(NotificationForwarder.target(this))
                    "forwardedCount" -> result.success(NotificationForwarder.forwarded)
                    else -> result.notImplemented()
                }
            }
    }

    private fun hasNotificationAccess(): Boolean {
        val flat = Settings.Secure.getString(contentResolver, "enabled_notification_listeners") ?: return false
        val me = ComponentName(this, NotificationForwarder::class.java)
        return flat.split(":").any { ComponentName.unflattenFromString(it) == me }
    }
}
