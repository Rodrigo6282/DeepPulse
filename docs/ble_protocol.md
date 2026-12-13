# DeepPulse — protocolo BLE (firmware 0.4.0, protocolo v2)

DeepPulse funciona como **periférico BLE** y admite **hasta dos teléfonos a la vez** (normalmente un iPhone por ANCS y un Android con la app; la sesión ANCS es del primer iPhone que se conecta). Las notificaciones llegan solo desde el teléfono. Por privacidad, la placa nunca pide ni guarda el contenido de los mensajes: solo recibe qué app generó la notificación y de qué categoría es.

## Anuncio
| Campo | Valor |
|---|---|
| Nombre (scan response) | `DeepPulse` |
| Solicitud de servicio (adv) | ANCS `7905F431-B5CE-4E99-A40F-4B1E122D00D0` |
| Servicio anunciado (scan response) | DeepPulse `d5e00001-5d1c-4b6e-9f2a-3c7d8e0b1a42` |
| Intervalo | 200–300 ms |

## Seguridad
- Emparejamiento **Just Works** (la placa no tiene pantalla ni teclado), LE Secure Connections y bonding.
- Se intercambian las claves ENC e ID, para reconocer al teléfono aunque cambie su dirección aleatoria.
- Los bonds se guardan en NVS. `bleforget` en la consola los borra todos.
- La placa pide cifrado en cuanto se conecta un teléfono, así que el emparejamiento empieza solo.

## iPhone: ANCS (no necesita app)
1. Tras cifrar el enlace, la placa busca ANCS y se suscribe primero a Data Source y después a Notification Source.
2. Por cada notificación nueva (EventID = Added) pide solo el atributo `AppIdentifier`, que es el bundle ID.
3. Se ignoran las notificaciones *PreExisting* (las que ya estaban antes de conectar) y las *Silent*.
4. Si no consigue el bundle ID, avisa igual usando solo la categoría.

## Servicio DeepPulse (app compañera, Android e iOS)
Servicio `d5e00001-5d1c-4b6e-9f2a-3c7d8e0b1a42`

| Característica | UUID | Propiedades | Contenido |
|---|---|---|---|
| Notify | `d5e00002-5d1c-4b6e-9f2a-3c7d8e0b1a42` | Write, Write Without Response, **requiere cifrado** | Trama v1 (ver abajo) |
| Info | `d5e00003-5d1c-4b6e-9f2a-3c7d8e0b1a42` | Read | Texto ASCII, p. ej. `DeepPulse fw 0.4.0 proto 2 hw revA` |
| Control | `d5e00004-5d1c-4b6e-9f2a-3c7d8e0b1a42` | Write, **requiere cifrado** | Petición de configuración `"<orden> <argumentos>"` (v2) |
| Response | `d5e00005-5d1c-4b6e-9f2a-3c7d8e0b1a42` | Notify | Respuesta JSON troceada, termina en `\n` (v2) |

Las órdenes de Control y el formato de las respuestas están en [`config_api.md`](config_api.md). La app tiene que suscribirse a Response (CCCD) antes de escribir en Control.

Protocolo v2 = v1 + canal de configuración. La trama de notificación no cambia y sigue empezando por `0x01`. La versión del servicio se lee en Info (`proto 2`).

### Trama v1 (escritura en Notify)
| Byte | Campo | Valores |
|---|---|---|
| 0 | Versión | `0x01` |
| 1 | Evento | `0x00` = notificación publicada, `0x01` = eliminada (se ignora de momento) |
| 2 | Categoría | Igual que en ANCS: 0 Other, 1 IncomingCall, 2 MissedCall, 3 Voicemail, 4 Social, 5 Schedule, 6 Email, 7 News, 8 Health, 9 Business, 10 Location, 11 Entertainment |
| 3… | Paquete | Nombre del paquete Android en UTF-8, de 1 a 100 bytes, sin terminador |

Ejemplo, un WhatsApp nuevo: `01 00 04 63 6F 6D 2E 77 68 61 74 73 61 70 70` (`com.whatsapp`).

Errores ATT:
- `0x0D` Invalid Attribute Value Length: la trama mide menos de 4 bytes o más de 103.
- `0x06` Request Not Supported: versión de trama desconocida (el byte 0 no es `0x01`).
- Error de cifrado o autenticación insuficiente: el enlace no está emparejado.

La app debe negociar un MTU de 185 o más (la placa lo prefiere) para que los nombres de paquete largos quepan en una sola escritura.

## Reglas
El color, el patrón y el estado (activa o no) de cada regla se cambian desde el portal o la app. Los identificadores de app son fijos en el firmware. Para verlas: `rules` en la consola. Para probarlas sin teléfono: `notify <regla|app_id> [categoría]`. La tabla muestra los valores por defecto.

| Regla | Coincide con | LED | Buzzer |
|---|---|---|---|
| call | categoría 1 (llamada entrante) | rojo | 3 × 300 ms, repetido 3 veces |
| whatsapp | `net.whatsapp.WhatsApp`, `com.whatsapp`, `net.whatsapp.WhatsAppSMB`, `com.whatsapp.w4b` | verde | 2 × 100 ms |
| slack | `com.tinyspeck.chatlyio`, `com.Slack` | morado | 1 × 400 ms |
| discord | `com.hammerandchisel.discord`, `com.discord` | índigo | 3 × 60 ms |
| messenger | `com.facebook.Messenger`, `com.facebook.orca` | azul claro | 2 × 250 ms |
| other | cualquier otra app | blanco | 1 × 50 ms |

Los bundle IDs y nombres de paquete hay que confirmarlos con teléfonos reales: cada notificación queda registrada en la consola como `notify: [iOS] app=...`.

## Señales de estado
| Evento | LED | Buzzer |
|---|---|---|
| Enlace cifrado (teléfono conectado) | azul, 2 destellos cortos | — |
| Desconexión | rojo, 1 destello | — |
