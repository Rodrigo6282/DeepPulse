# API de configuración — DeepPulse (firmware 0.4.0)

El portal web y la app móvil usan la misma API (`firmware/src/config_api.c`). Cada petición es una **orden** seguida de **argumentos** en formato `x-www-form-urlencoded` (`clave=valor&clave=valor`, con los valores codificados para URL). La respuesta siempre es JSON: `{"ok":true,...}` o `{"ok":false,"error":"..."}`.

## Transportes
| Transporte | Petición | Respuesta |
|---|---|---|
| HTTP (portal, http://192.168.4.1) | `POST /api/<orden>` con los argumentos en el cuerpo. `GET /api/state` equivale a `get`. | Cuerpo JSON (HTTP 400 si `ok` es false) |
| BLE (app) | Escritura con respuesta en **Control** `d5e00004-…`: `"<orden> <argumentos>"` en UTF-8, máximo 512 bytes. Requiere enlace cifrado (teléfono emparejado). | Notificaciones en **Response** `d5e00005-…`. El JSON llega troceado al tamaño del MTU y termina con `\n`. |
| Consola USB | `api <orden> [argumentos]` | Impreso en la consola |

En BLE se atiende una petición cada vez. Si la placa está ocupada, la escritura falla con *Insufficient Resources* y la app debe reintentarla. Si una orden `set` supera los 512 bytes, divídela en varias: los cambios son parciales.

## Órdenes
| Orden | Argumentos | Qué hace |
|---|---|---|
| `get` | — | Estado completo (ver abajo). Nunca incluye contraseñas ni tokens. |
| `set` | claves de la tabla siguiente | Cambia solo las claves enviadas. Se validan todas antes de aplicar nada: si una no es válida, no cambia nada. |
| `test` | `rule=<regla>` | Reproduce el aviso de una regla, aunque esté activo el horario de silencio |
| `time` | `epoch=<s UTC>&tz=<min>` | Pone en hora la placa y guarda la zona horaria |
| `scan` | — | `{"ok":true,"networks":[{"ssid","rssi","open"}]}` |
| `ota_check` | — | Busca una versión nueva, sin instalarla. El resultado aparece en `ota` del estado. |
| `ota_install` | — | Instala ya la última versión, aunque funcione con batería |
| `forget` | — | Borra los teléfonos emparejados |
| `portal_exit` | — | Cierra el portal |
| `reboot` | — | Reinicia la placa |

## Claves de `set`
| Clave | Valores | Notas |
|---|---|---|
| `brightness` | 5–100 | Brillo del LED, % |
| `sound` / `vibrate` | 0/1 | Activa las salidas configuradas como buzzer o como motor |
| `volume` / `vib` | 10–100 | Ciclo de trabajo PWM del buzzer y del motor, % |
| `out_j2` / `out_tp4` | `none`, `buzzer`, `motor` | Qué hay conectado en J2 (IO5) y en TP4 (GPIO20, requiere modificar el hardware) |
| `quiet_en` | 0/1 | Horario de silencio: en esas horas solo se enciende el LED |
| `quiet_start` / `quiet_end` | 0–23 | Hora de inicio y de fin; el horario puede cruzar la medianoche |
| `tz` | −720…840 | Zona horaria en minutos respecto a UTC |
| `ap_pass` | 8–64 caracteres | Contraseña del portal. Si llega vacía, no cambia. |
| `ap_open` | 1 | Quita la contraseña del portal |
| `wifi_ssid` | 0–32 caracteres | WiFi de casa. Vacío olvida la red y su contraseña. |
| `wifi_pass` | vacía u 8–64 caracteres | Solo cambia si se envía. Vacía significa red abierta. |
| `auto_update` | 0/1 | Actualizaciones automáticas (activadas por defecto) |
| `slack_en` | 0/1 | Slack directo (desactivado por defecto) |
| `wifi_en` | 0/1 | WiFi de casa permitido (activado por defecto). Con 0 la radio WiFi queda apagada aunque Slack o las actualizaciones estén activados, y la batería dura más. El portal (modo AP) sigue funcionando |
| `slack_token` | `xapp-…` | Token de app de Slack. Vacío lo borra. |
| `<regla>_en` | 0/1 | Reglas: `call`, `whatsapp`, `slack`, `discord`, `messenger`, `other` |
| `<regla>_color` | `rrggbb` | Color en hexadecimal, con o sin `#` |
| `<regla>_beeps` | 1–10 | Número de pitidos o destellos |
| `<regla>_on` / `<regla>_gap` | 20–2000 | Duración de cada pitido y pausa entre pitidos, en ms |
| `<regla>_rep` | 1–5 | Repeticiones del patrón |

Las claves desconocidas se ignoran.

## Estado (`get`)
```json
{"ok":true,"fw":"0.4.0","hw":"revA","ap_ssid":"DeepPulse-56DD","portal":true,
 "ble":"iPhone (ANCS)","bonds":1,"charger":"CHARGING","time":"17:23","quiet_now":false,
 "brightness":100,"sound":true,"volume":100,"vibrate":true,"vib":80,"out_j2":"buzzer","out_tp4":"none",
 "quiet_en":false,"quiet_start":22,"quiet_end":7,"tz":-300,"ap_open":false,
 "wifi":{"en":true,"ssid":"Casa","pass_set":true,"state":"connected","ip":"192.168.1.50","rssi":-54},
 "slack":{"en":true,"token_set":true,"state":"connected","error":""},
 "auto_update":true,"ota":{"state":"up_to_date","current":"0.4.0","latest":"0.4.0","progress":0,"error":""},
 "rules":[{"key":"whatsapp","en":true,"color":"00ff00","beeps":2,"on":100,"gap":120,"rep":1}, ...]}
```
- `wifi.state`: `off`, `connecting`, `connected`, `failed`.
- `slack.state`: `off`, `connecting`, `connected`, `auth_error`, `error`.
- `ota.state`: `idle`, `checking`, `up_to_date`, `available`, `downloading`, `rebooting`, `error`.

## Seguridad
- Por BLE, Control solo acepta escrituras con el enlace cifrado. Por HTTP, el acceso lo protege la contraseña WPA2 de la red del portal.
- Las contraseñas y el token nunca se devuelven. El estado solo indica si están configurados (`pass_set`, `token_set`).
- Se guardan sin cifrar en NVS. En producción habría que activar el cifrado de flash y de NVS (ver `docs/ota.md`).
