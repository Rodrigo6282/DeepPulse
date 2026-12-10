# DeepPulse

DeepPulse es un dispositivo pequeño que avisa de las notificaciones del teléfono (WhatsApp, Slack, Discord, Messenger, llamadas…) con un LED RGB y un buzzer. Cada app tiene su propio color y su patrón de pitidos.

- **iPhone:** no necesita app. Usa ANCS (Apple Notification Center Service) por Bluetooth LE.
- **Android:** necesita una app compañera, que está en desarrollo. El protocolo está en [docs/ble_protocol.md](docs/ble_protocol.md).
- **Configuración:** la placa crea su propia red WiFi con un portal web. Se abre manteniendo el botón 3 s. Ver [docs/portal.md](docs/portal.md).
- **Privacidad:** la placa solo recibe qué app generó la notificación y su categoría, nunca el contenido de los mensajes.

## Hardware
Placa DSD_DeepPulse_ESP v1.0 rev.A:
- ESP32-C3-WROOM-02-H4
- USB-C, cargador LiPo MCP73833 y LDO TPS78533
- LED RGB, buzzer y botón externos

Los archivos de diseño (Altium) no se publican en este repositorio. La revisión del diseño y el mapa de pines están en [docs/hardware_review_revA.md](docs/hardware_review_revA.md).

## Firmware
ESP-IDF 6.1 (C) con PlatformIO, Bluetooth con NimBLE.

```
cd firmware
pio run                 # compilar
pio run -t upload       # flashear por el USB nativo
pio device monitor      # consola: escribir 'help'
```
Antes de flashear, ajusta `upload_port`/`monitor_port` en `firmware/platformio.ini` (por defecto `COM6`).

## Estado
| Fase | Estado |
|---|---|
| 1. Bring-up de la placa | ✅ |
| 2. Notificaciones por BLE: iPhone (ANCS) | ✅ probado con iPhone |
| 2. Notificaciones por BLE: Android | firmware listo, falta la app |
| 3. Portal de configuración | ✅ |
| 4. App Android | pendiente |

## Documentación
- [docs/hardware_review_revA.md](docs/hardware_review_revA.md): revisión de la placa rev.A y problemas conocidos
- [docs/bringup_revA.md](docs/bringup_revA.md): procedimiento de pruebas
- [docs/ble_protocol.md](docs/ble_protocol.md): protocolo BLE y reglas por app
- [docs/portal.md](docs/portal.md): portal de configuración

---
DeepSea Developments (DSD)
