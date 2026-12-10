# DeepPulse — DSD_DeepPulse_ESP

Dispositivo de DeepSea Developments (DSD) que avisa al usuario de las notificaciones de su teléfono (WhatsApp, Slack, Discord, Messenger, etc.) con un LED RGB y un buzzer.

Responder siempre en español. El código y los comentarios técnicos van en inglés.

## Producto
- Las notificaciones llegan **solo desde el teléfono por BLE**. No hay integración directa con Slack ni otras APIs por WiFi.
  - **iPhone:** ANCS (Apple Notification Center Service), sin app.
  - **Android:** app compañera (Kotlin, `NotificationListenerService`) que reenvía por un servicio GATT propio.
- **Portal de configuración en la placa:** SoftAP + portal cautivo, solo en modo configuración. Permite emparejar el teléfono, asignar color y patrón por app, y fijar horario de silencio, brillo y volumen. La configuración se guarda en NVS.
- **Fases:**
  1. Bring-up ✅ (probado en placa el 2026-12-09)
  2. BLE (ANCS + GATT Android): ANCS probado con un iPhone real (emparejado, "ANCS ready"); Android pendiente de la app
  3. Portal ✅ firmware 0.3.0: WiFi AP + portal cautivo. Probado desde la consola y confirmado por el usuario en el teléfono el 2026-12-09 (se abre y funciona). Guía: `docs/portal.md`
  4. App Android (`android/`)
- **Pendiente:** confirmar si los canales verde y azul del LED están cruzados (un WhatsApp se vio azul); leer la hora del iPhone por CTS.
- **Protocolo BLE, UUIDs y reglas por app:** `docs/ble_protocol.md`.

## Hardware: v1.0 rev.A
- **Placa:** 2 capas, 30 × 30 mm. Gerbers del 24-02-2025.
- **MCU:** ESP32-C3-WROOM-02-H4 (U1), 4 MB flash, WiFi + BLE 5.0 (sin Bluetooth clásico).
- **Alimentación:** USB-C J3 → cargador MCP73833 (U2, R_PROG = 1k → 1 A) → VBAT → LDO TPS78533 (IC1) → net **VDD** (3,3 V). No existe una net "3V3".
- **LED, botón y buzzer son externos:** LED RGB de ánodo común en J5, botón en J6, buzzer en J2.
- **Revisión completa y problemas conocidos:** `docs/hardware_review_revA.md`.
- **Procedimiento de pruebas:** `docs/bringup_revA.md`.

### Pines (verificados contra el PDF del esquemático, pág. 1)
| Pin mód. | GPIO | Net | Función |
|---|---|---|---|
| 18 | IO0 | LED_G | Activo bajo, R2 680 Ω → J5.2 |
| 17 | IO1 | LED_R | Activo bajo, R3 680 Ω → J5.3 |
| 16 | IO2 | — | NC, strapping, flotante |
| 15 | IO3 | LED_B | Activo bajo, R4 680 Ω → J5.4 |
| 3 | IO4 | BTN_1 | Botón J6, pull-up 10k, activo bajo |
| 4 | IO5 | HAPTIC | Buzzer J2 vía NMOS Q2, activo alto |
| 5 | IO6 | BAT_MON_EN | Activa el divisor de batería, activo alto |
| 6 | IO7 | BAT_MON | VBAT/11, **IO7 no tiene ADC** |
| 7 | IO8 | CHG_END | MCP73833 STAT2, OD + pull-up, strapping |
| 8 | IO9 | BOOT | TP6, strapping |
| 10 | IO10 | CHG | MCP73833 STAT1, OD + pull-up |
| 11/12 | GPIO20/21 | DEBUG_RX/TX | TP4/TP5 |
| 13/14 | IO18/IO19 | USB_N/USB_P | USB nativo (consola y flasheo) |

**`firmware/include/pins.h` es la única fuente de los pines en el código.** No cambiar un pin sin verificarlo antes en el esquemático.

### Problemas conocidos de rev.A que afectan al firmware
- **No se puede medir la batería:** BAT_MON está en IO7, que no tiene ADC. `battery_read_mv()` devuelve `ESP_ERR_NOT_SUPPORTED`.
- **LED verde y azul muy tenues** (680 Ω con Vf de 3,2 V).
- **Sin PG:** "sin USB" y "fallo del cargador" se leen igual (STAT1 = STAT2 = 1).
- **Tipo de buzzer sin confirmar** (activo o pasivo). Se puede elegir en tiempo de ejecución con `buzzmode`.

## Estructura de carpetas
```
DeepPulse/
├── Altium - DSD_DeepPulse_ESP.rar   original, no tocar
├── hardware/                         contenido extraído del .rar (solo lectura)
│   ├── *.SchDoc / *.PcbDoc / *.BomDoc   binarios de Altium: NO modificar ni regenerar
│   ├── SHC-...pdf                       esquemático (referencia principal)
│   └── Project Outputs for DSD_DeepPulse_ESP/  BOM xlsx, DRC, Gerber, NC Drill
├── firmware/                         PlatformIO + ESP-IDF
│   ├── platformio.ini, CMakeLists.txt, sdkconfig.defaults
│   ├── backup/       volcado de la flash original de la placa (no versionar)
│   ├── include/pins.h
│   └── src/  main.c, led, buzzer, button, battery, charger, app_console,
│             notify (reglas app → LED/buzzer), ancs (cliente iPhone), dp_ble (NimBLE + GATT),
│             settings (NVS), portal (WiFi AP + DNS), web_server (API), web/index.html (página)
│   ├── components/dns_server/   DNS cautivo copiado del ejemplo de ESP-IDF (Unlicense/CC0)
│   ├── partitions.csv           app de 3 MB; nvs en 0x9000
├── docs/                             revisión de hardware y procedimiento de bring-up
└── CLAUDE.md
```

## Repositorio
- GitHub **público**: https://github.com/Rodrigo6282/DeepPulse (rama `main`).
- **No se publican** `hardware/`, el `.rar` ni `firmware/backup/` (lo excluye el `.gitignore` raíz). No añadirlos al repo.
- Los commits usan el correo *noreply* de GitHub (configuración local del repo), nunca el correo personal.

## Convenciones
- No borrar ni mover los archivos originales. Todo lo nuevo va en carpetas propias (`firmware/`, `docs/`, `android/`).
- Al afirmar algo del hardware, citar la fuente (página del PDF o fila del BOM). Si algo no se ha verificado, decirlo.
- **Firmware:**
  - ESP-IDF en C, un módulo `.c`/`.h` por periférico, prefijo por módulo (`led_`, `buzzer_`…).
  - Las funciones devuelven `esp_err_t` y se registra con `ESP_LOGx` y un `TAG` por archivo.
  - El nivel activo de cada señal se define en `pins.h` (`*_ACTIVE_LEVEL`).
- **BLE:** usar NimBLE (menos RAM que Bluedroid).
- **Privacidad:** nunca pedir, registrar ni guardar el contenido de las notificaciones; solo el identificador de la app y la categoría.
- **Tamaño:** la app ocupa el 40 % de la partición de 3 MB (fw 0.3.0, `partitions.csv`). Si se añade OTA habrá que pasar a dos particiones de ~1,9 MB. No mover `nvs` de 0x9000: ahí están los emparejamientos y los ajustes.
- **Portal:** el WiFi solo se enciende con el portal abierto. La API usa `x-www-form-urlencoded` porque ESP-IDF 6 ya no trae cJSON. Las respuestas JSON se generan con `snprintf`.
- **Configuración:** si se cambia `sdkconfig.defaults`, hay que borrar `firmware/sdkconfig.deeppulse_revA` para que se regenere.

## Compilar y flashear
Plataforma fijada en `espressif32 @ 9.0.0` (ESP-IDF 6.1.1). La placa de desarrollo está en **COM6** (configurado en `platformio.ini`). Si `pio` no está en el PATH, usar `python -m platformio`.
```
cd firmware
pio run                      # compilar
pio run -t upload            # flashear por USB nativo
pio device monitor           # consola (escribir 'help')
pio run -t menuconfig        # configuración de ESP-IDF
pio run -t clean
```
Si la placa no entra en modo download: TP6 (BOOT) a GND mientras se pulsa TP1 (EN) a GND.
