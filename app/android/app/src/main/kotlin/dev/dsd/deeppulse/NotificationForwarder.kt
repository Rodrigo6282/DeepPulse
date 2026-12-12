package dev.dsd.deeppulse

import android.annotation.SuppressLint
import android.app.Notification
import android.bluetooth.BluetoothDevice
import android.bluetooth.BluetoothGatt
import android.bluetooth.BluetoothGattCallback
import android.bluetooth.BluetoothGattCharacteristic
import android.bluetooth.BluetoothManager
import android.bluetooth.BluetoothProfile
import android.content.Context
import android.os.Build
import android.os.Handler
import android.os.Looper
import android.service.notification.NotificationListenerService
import android.service.notification.StatusBarNotification
import android.util.Log
import java.util.UUID

/**
 * Forwards new notifications to the paired DeepPulse (docs/ble_protocol.md, frame v1):
 *   [0x01][event 0x00][ANCS category][package name UTF-8, max 100 bytes]
 *
 * Privacy: only the package name and the category are read. The title, text and
 * any other extras of the notification are never accessed, logged or stored.
 *
 * Runs on its own BLE connection (autoConnect) so it keeps working when the
 * Flutter UI is closed; Android keeps NotificationListenerServices alive.
 */
class NotificationForwarder : NotificationListenerService() {

    companion object {
        private const val TAG = "DeepPulseFwd"
        const val PREFS = "deeppulse"
        const val KEY_TARGET = "target"
        private val SERVICE: UUID = UUID.fromString("d5e00001-5d1c-4b6e-9f2a-3c7d8e0b1a42")
        private val NOTIFY: UUID = UUID.fromString("d5e00002-5d1c-4b6e-9f2a-3c7d8e0b1a42")
        private const val MIN_GAP_SAME_APP_MS = 1500L
        private const val QUEUE_MAX = 8

        @Volatile var instance: NotificationForwarder? = null
        @Volatile var forwarded = 0

        fun target(ctx: Context): String? =
            ctx.getSharedPreferences(PREFS, Context.MODE_PRIVATE).getString(KEY_TARGET, null)
    }

    private val main = Handler(Looper.getMainLooper())
    private var gatt: BluetoothGatt? = null
    private var notifyChar: BluetoothGattCharacteristic? = null
    private var writing = false
    private val queue = ArrayDeque<ByteArray>()
    private val lastByKey = HashMap<String, Long>()
    private val lastByPkg = HashMap<String, Long>()

    override fun onListenerConnected() {
        instance = this
        reloadTarget()
    }

    override fun onListenerDisconnected() {
        instance = null
        closeGatt()
    }

    override fun onDestroy() {
        instance = null
        closeGatt()
        super.onDestroy()
    }

    /** Called when the target device changes in the app. */
    fun reloadTarget() = main.post {
        closeGatt()
        val addr = target(this) ?: return@post
        connect(addr)
    }

    // ------------------------------------------------------------------ notifications
    override fun onNotificationPosted(sbn: StatusBarNotification) {
        if (target(this) == null || sbn.packageName == packageName) return
        val n = sbn.notification
        val category = mapCategory(n.category)
        val isCall = category == 1
        if (n.flags and Notification.FLAG_GROUP_SUMMARY != 0) return
        if (!isCall && (n.flags and (Notification.FLAG_ONGOING_EVENT or Notification.FLAG_FOREGROUND_SERVICE) != 0)) return
        if (!isCall && !sbn.isClearable) return

        // Updates of an existing notification: forward only if it alerts again
        // (e.g. a new WhatsApp message in the same chat), not silent refreshes.
        val now = System.currentTimeMillis()
        val seen = lastByKey[sbn.key]
        if (seen != null && (n.flags and Notification.FLAG_ONLY_ALERT_ONCE != 0)) return
        if (now - (lastByPkg[sbn.packageName] ?: 0L) < MIN_GAP_SAME_APP_MS) return
        lastByKey[sbn.key] = now
        lastByPkg[sbn.packageName] = now
        if (lastByKey.size > 200) lastByKey.clear()

        val pkg = sbn.packageName.toByteArray(Charsets.UTF_8).let { if (it.size > 100) it.copyOf(100) else it }
        val frame = byteArrayOf(0x01, 0x00, category.toByte()) + pkg
        main.post { enqueue(frame) }
    }

    override fun onNotificationRemoved(sbn: StatusBarNotification) {
        lastByKey.remove(sbn.key)
    }

    private fun mapCategory(c: String?): Int = when (c) {
        Notification.CATEGORY_CALL -> 1
        "missed_call" -> 2                       // Notification.CATEGORY_MISSED_CALL (API 33)
        Notification.CATEGORY_MESSAGE, Notification.CATEGORY_SOCIAL -> 4
        Notification.CATEGORY_EVENT, Notification.CATEGORY_REMINDER, Notification.CATEGORY_ALARM -> 5
        Notification.CATEGORY_EMAIL -> 6
        Notification.CATEGORY_RECOMMENDATION -> 7
        Notification.CATEGORY_NAVIGATION -> 10
        Notification.CATEGORY_TRANSPORT -> 11
        else -> 0
    }

    // ------------------------------------------------------------------ BLE
    private fun enqueue(frame: ByteArray) {
        if (queue.size >= QUEUE_MAX) queue.removeFirst()
        queue.addLast(frame)
        if (gatt == null) target(this)?.let { connect(it) }
        pump()
    }

    @SuppressLint("MissingPermission")
    private fun pump() {
        val g = gatt ?: return
        val c = notifyChar ?: return
        if (writing || queue.isEmpty()) return
        val frame = queue.removeFirst()
        writing = true
        val ok = if (Build.VERSION.SDK_INT >= 33) {
            g.writeCharacteristic(c, frame, BluetoothGattCharacteristic.WRITE_TYPE_DEFAULT) == BluetoothGatt.GATT_SUCCESS
        } else {
            @Suppress("DEPRECATION")
            c.writeType = BluetoothGattCharacteristic.WRITE_TYPE_DEFAULT
            @Suppress("DEPRECATION")
            c.value = frame
            @Suppress("DEPRECATION")
            g.writeCharacteristic(c)
        }
        if (!ok) {
            writing = false
            queue.addFirst(frame)
            main.postDelayed({ pump() }, 500)
        }
    }

    @SuppressLint("MissingPermission")
    private fun connect(address: String) {
        val mgr = getSystemService(Context.BLUETOOTH_SERVICE) as BluetoothManager
        val adapter = mgr.adapter ?: return
        if (!adapter.isEnabled) return
        try {
            val dev = adapter.getRemoteDevice(address)
            // autoConnect=true: Android reconnects by itself whenever the board is in range.
            gatt = dev.connectGatt(this, true, callback, BluetoothDevice.TRANSPORT_LE)
        } catch (e: SecurityException) {
            Log.w(TAG, "missing Bluetooth permission")
        } catch (e: IllegalArgumentException) {
            Log.w(TAG, "invalid address")
        }
    }

    @SuppressLint("MissingPermission")
    private fun closeGatt() {
        try {
            gatt?.close()
        } catch (_: SecurityException) {
        }
        gatt = null
        notifyChar = null
        writing = false
    }

    private val callback = object : BluetoothGattCallback() {
        @SuppressLint("MissingPermission")
        override fun onConnectionStateChange(g: BluetoothGatt, status: Int, newState: Int) {
            main.post {
                if (newState == BluetoothProfile.STATE_CONNECTED) {
                    g.requestMtu(185)
                } else if (newState == BluetoothProfile.STATE_DISCONNECTED) {
                    notifyChar = null
                    writing = false
                    // autoConnect keeps trying in the background.
                }
            }
        }

        @SuppressLint("MissingPermission")
        override fun onMtuChanged(g: BluetoothGatt, mtu: Int, status: Int) {
            main.post { g.discoverServices() }
        }

        override fun onServicesDiscovered(g: BluetoothGatt, status: Int) {
            main.post {
                notifyChar = g.getService(SERVICE)?.getCharacteristic(NOTIFY)
                if (notifyChar == null) Log.w(TAG, "DeepPulse service not found")
                pump()
            }
        }

        override fun onCharacteristicWrite(g: BluetoothGatt, c: BluetoothGattCharacteristic, status: Int) {
            main.post {
                writing = false
                if (status == BluetoothGatt.GATT_SUCCESS) forwarded++
                else Log.w(TAG, "write failed: $status (not paired yet?)")
                pump()
            }
        }
    }
}
