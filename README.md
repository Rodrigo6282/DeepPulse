# DeepPulse

DeepPulse es un dispositivo pequeño que avisa de las notificaciones del teléfono (WhatsApp, Slack, Discord, Messenger, llamadas…) con un LED RGB y un buzzer y/o un motor de vibración. Cada app tiene su propio color y su patrón de aviso.

- **iPhone:** no necesita app. Usa ANCS (Apple Notification Center Service) por Bluetooth LE.
- **Android:** necesita la app compañera ([app/](app/), Flutter), que reenvía las notificaciones por BLE. El protocolo está en [docs/ble_protocol.md](docs/ble_protocol.md).
- **App (iOS y Android):** configura la placa por Bluetooth: colores, apps, brillo, intensidad, WiFi, Slack y actualizaciones.
- **Slack directo (opcional):** con el WiFi de casa, la placa recibe Slack sin el teléfono. Ver [docs/slack.md](docs/slack.md).
- **Actualizaciones automáticas** desde GitHub Releases, con reversión si la nueva versión falla. Ver [docs/ota.md](docs/ota.md).
- **Configuración:** la placa crea su propia red WiFi con un portal web. Se abre manteniendo el botón 3 s. Ver [docs/portal.md](docs/portal.md).
- **Privacidad:** la placa solo recibe qué app generó la notificación y su categoría, nunca el contenido de los mensajes.

## Instalar el firmware sin programar
Abre **https://rodrigo6282.github.io/DeepPulse/** en Chrome o Edge, conecta la placa por USB y pulsa **Instalar DeepPulse**. La página ([installer/](installer/), con [ESP Web Tools](https://esphome.github.io/esp-web-tools/)) instala la última versión publicada y se actualiza con cada release.

## Hardware
Placa DSD_DeepPulse_ESP v1.0 rev.A:
- ESP32-C3-WROOM-02-H4
- USB-C, cargador LiPo MCP73833 y LDO TPS78533
- LED RGB, buzzer o motor y botón externos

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
| 4. Firmware 0.4.0: buzzer/motor, WiFi, OTA, Slack, API común | compilado y probado en parte |
| 5. App Flutter (iOS + Android) | escrita, sin compilar |

## Documentación
- [docs/user_manual.md](docs/user_manual.md): manual de usuario del dispositivo y del portal (en inglés)
- [docs/hardware_review_revA.md](docs/hardware_review_revA.md): revisión de la placa rev.A y problemas conocidos
- [docs/bringup_revA.md](docs/bringup_revA.md): procedimiento de pruebas
- [docs/ble_protocol.md](docs/ble_protocol.md): protocolo BLE y reglas por app
- [docs/portal.md](docs/portal.md): portal de configuración
- [docs/config_api.md](docs/config_api.md): API de configuración (portal, app y consola)
- [docs/slack.md](docs/slack.md): Slack directo
- [docs/ota.md](docs/ota.md): actualizaciones y publicación de releases

---
DeepSea Developments (DSD)
