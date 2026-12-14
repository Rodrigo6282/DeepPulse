# DeepPulse — DSD_DeepPulse_ESP

Dispositivo de DeepSea Developments (DSD) que avisa al usuario de las notificaciones de su teléfono (WhatsApp, Slack, Discord, Messenger, etc.) con un LED RGB, un buzzer y/o un motor de vibración.

Responder siempre en español. El código y los comentarios técnicos van en inglés.

## Producto
- Las notificaciones llegan **desde el teléfono por BLE**:
  - **iPhone:** ANCS (Apple Notification Center Service), sin app.
  - **Android:** app compañera que reenvía por un servicio GATT propio (trama v1).
- **Slack directo (opcional, desactivado por defecto, decidido el 2026-12-12):** Socket Mode por el WiFi de casa con un token `xapp-`. Guía: `docs/slack.md`. Es la única integración directa; el resto de apps llegan solo por el teléfono.
- **Portal de configuración en la placa:** SoftAP + portal cautivo; se abre manteniendo el botón 3 s. Guía: `docs/portal.md`.
- **App móvil (Flutter, iOS + Android):** configuración por BLE (canal Control/Response, protocolo v2) y, en Android, reenvío de notificaciones. Carpeta `app/`.
- **Configuración:** misma API para el portal, la app y la consola (`config_api.c`, `docs/config_api.md`). Se guarda en NVS.
- **Instalador web** (`installer/`, ESP Web Tools): https://rodrigo6282.github.io/DeepPulse/ — el workflow lo despliega en GitHub Pages con el commit de `main` que cambia `version.h` (o a mano con *Run workflow*); desde la etiqueta no, porque el entorno `github-pages` solo admite `main`. Flashea por partes (bootloader, particiones, otadata, app en 0x20000) para conservar `nvs` salvo que se marque *borrar*. Probado por el usuario el 2026-12-13: instaló la 0.4.3 en una segunda placa desde la página.
- **OTA automática** desde GitHub Releases con reversión (`docs/ota.md`). Se publica con una etiqueta `vX.Y.Z` (workflow `.github/workflows/firmware.yml`).
- **Fases:**
  1. Bring-up ✅ (probado en placa el 2026-12-09)
  2. BLE (ANCS + GATT Android): ANCS probado con un iPhone real (emparejado, "ANCS ready"); Android pendiente de la app
  3. Portal ✅ firmware 0.3.0: WiFi AP + portal cautivo. Probado desde la consola y confirmado por el usuario en el teléfono el 2026-12-09 (se abre y funciona). Guía: `docs/portal.md`
  4. Firmware 0.4.0 (en curso desde el 2026-12-12): salidas buzzer/motor, API común, canal BLE de configuración, WiFi de casa, OTA, Slack directo y portal rediseñado. Probado en placa: API por consola, escaneo WiFi, portal en modo AP, conexión al WiFi de casa y **OTA real de 0.4.0 a 0.4.1 desde GitHub Releases** (2026-12-12; arrancó en ota_1 y canceló la reversión) y **Slack directo** (2026-12-12: conectado por Socket Mode, mensajes directos recibidos y enviados a la regla slack, visto en el registro; hace falta instalar la app en el espacio de trabajo o no llega ningún evento). **Sin probar:** canal BLE (falta la app). **Firmware 0.4.3** (2026-12-13): dos teléfonos a la vez (NimBLE con 2 conexiones; probado solo con el iPhone, falta el Android a la vez), interruptor del WiFi (`wifi_en`, probado por consola: apaga la radio y sube el heap a ~106 KB) y portal con el diseño de la app (flasheado; falta verlo en el teléfono). **Firmware 0.4.4** (2026-12-14): vinculación guiada de teléfonos en el portal (sin probar en un teléfono). Con portal abierto + Slack conectado el heap baja a unos 34 KB (mínimo 22 KB); con el portal cerrado, unos 85 KB.
  5. App Flutter (`app/`)
- **LED:** verde y azul estaban cruzados en el LED de J5; corregido en `pins.h` y confirmado en placa el 2026-12-12 (WhatsApp se ve verde).
- **Pendiente:** leer la hora del iPhone por CTS; rework de TP4 para la segunda salida (`docs/hardware_review_revA.md`).
- **Protocolo BLE, UUIDs y reglas por app:** `docs/ble_protocol.md`.

## Hardware: v1.0 rev.A
- **Placa:** 2 capas, 30 × 30 mm. Gerbers del 24-02-2025.
- **MCU:** ESP32-C3-WROOM-02-H4 (U1), 4 MB flash, WiFi + BLE 5.0 (sin Bluetooth clásico).
- **Alimentación:** USB-C J3 → cargador MCP73833 (U2, R_PROG = 1k → 1 A) → VBAT → LDO TPS78533 (IC1) → net **VDD** (3,3 V). No existe una net "3V3".
- **LED, botón y buzzer son externos:** LED RGB de ánodo común en J5, botón en J6, buzzer o motor en J2. En el LED montado, verde y azul van al revés que en las nets (ver `pins.h`).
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
| 4 | IO5 | HAPTIC | Salida J2 (buzzer o motor) vía NMOS Q2, activo alto |
| 5 | IO6 | BAT_MON_EN | Activa el divisor de batería, activo alto |
| 6 | IO7 | BAT_MON | VBAT/11, **IO7 no tiene ADC** |
| 7 | IO8 | CHG_END | MCP73833 STAT2, OD + pull-up, strapping |
| 8 | IO9 | BOOT | TP6, strapping |
| 10 | IO10 | CHG | MCP73833 STAT1, OD + pull-up |
| 11/12 | GPIO20/21 | DEBUG_RX/TX | TP4/TP5. TP4 = segunda salida opcional (requiere rework) |
| 13/14 | IO18/IO19 | USB_N/USB_P | USB nativo (consola y flasheo) |

**`firmware/include/pins.h` es la única fuente de los pines en el código.** No cambiar un pin sin verificarlo antes en el esquemático.

### Problemas conocidos de rev.A que afectan al firmware
- **No se puede medir la batería:** BAT_MON está en IO7, que no tiene ADC. `battery_read_mv()` devuelve `ESP_ERR_NOT_SUPPORTED`.
- **LED verde y azul muy tenues** (680 Ω con Vf de 3,2 V).
- **Sin PG:** "sin USB" y "fallo del cargador" se leen igual (STAT1 = STAT2 = 1).
- **El buzzer de la placa de desarrollo es activo** (pita con nivel continuo). Las salidas van con PWM a 20 kHz, así que un buzzer pasivo no sonaría.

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
│   ├── include/pins.h, version.h   pines; versión del firmware (única fuente)
│   └── src/  main.c, led, outputs (buzzer/motor PWM), button, battery, charger, app_console,
│             notify (reglas app → LED/aviso), ancs (cliente iPhone), dp_ble (NimBLE + GATT),
│             settings (NVS), config_api (API común), net (WiFi STA/AP + SNTP), portal (AP + DNS),
│             web_server (HTTP), web/index.html (página), ota (GitHub Releases), slack (Socket Mode),
│             jsonq (lector JSON mínimo)
│   ├── components/dns_server/   DNS cautivo copiado del ejemplo de ESP-IDF (Unlicense/CC0)
│   ├── partitions.csv           dos slots OTA de 1,875 MB + coredump; nvs en 0x9000
├── app/                              app Flutter (iOS + Android)
├── installer/                        instalador web (ESP Web Tools) para GitHub Pages
├── .github/workflows/firmware.yml    compila; con etiqueta vX.Y.Z publica el release para OTA y el instalador web
├── docs/                             hardware, bring-up, protocolo BLE, API, portal, Slack, OTA
└── CLAUDE.md
```

## Repositorio
- GitHub **público**: https://github.com/Rodrigo6282/DeepPulse (rama `main`).
- **No se publican** `hardware/`, el `.rar` ni `firmware/backup/` (lo excluye el `.gitignore` raíz). No añadirlos al repo.
- Los commits usan el correo *noreply* de GitHub (configuración local del repo), nunca el correo personal.

## Convenciones
- No borrar ni mover los archivos originales. Todo lo nuevo va en carpetas propias (`firmware/`, `docs/`, `app/`).
- Al afirmar algo del hardware, citar la fuente (página del PDF o fila del BOM). Si algo no se ha verificado, decirlo.
- **Firmware:**
  - ESP-IDF en C, un módulo `.c`/`.h` por periférico, prefijo por módulo (`led_`, `outputs_`…).
  - La versión solo se cambia en `include/version.h`; la etiqueta del release tiene que coincidir.
  - Las funciones devuelven `esp_err_t` y se registra con `ESP_LOGx` y un `TAG` por archivo.
  - El nivel activo de cada señal se define en `pins.h` (`*_ACTIVE_LEVEL`).
- **BLE:** usar NimBLE (menos RAM que Bluedroid).
- **Privacidad:** nunca pedir, registrar ni guardar el contenido de las notificaciones; solo el identificador de la app y la categoría. Con Slack solo se lee el tipo de evento, el usuario y el tipo de canal. Nunca registrar contraseñas ni tokens.
- **Tamaño y RAM:** la app ocupa el 78 % de un slot OTA de 1,875 MB (fw 0.4.0). Heap libre: unos 109 KB en reposo y 87 KB con el portal abierto. Una sesión TLS necesita unos 40 KB. No mover `nvs` de 0x9000: ahí están los emparejamientos y los ajustes.
- **WiFi:** STA solo si hay red de casa configurada y Slack o la autoactualización la necesitan; AP solo con el portal abierto. La API usa `x-www-form-urlencoded` y genera JSON con `snprintf`, porque ESP-IDF 6 ya no trae cJSON. Para leer JSON, `jsonq`. Sin componentes gestionados: Slack usa el websocket de `tcp_transport`.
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
