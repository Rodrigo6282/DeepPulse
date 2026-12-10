# Portal de configuración — DeepPulse (firmware 0.3.0)

## Cómo se abre
1. **Mantén pulsado el botón 3 segundos.** El LED da 3 destellos cian con pitidos. Desde la consola también vale `portal on`.
2. En el teléfono o el ordenador, conéctate a la red WiFi **`DeepPulse-XXXX`**. Las cuatro últimas cifras salen de la MAC de la placa; en la placa de desarrollo es `DeepPulse-56DD`.
   - Contraseña por defecto: **`deeppulse`**. Se puede cambiar o quitar desde el propio portal.
3. La página de configuración se abre sola. Si no, entra en **http://192.168.4.1**.

## Cómo se cierra
Pulsa **Salir** en la página, vuelve a mantener el botón 3 s o escribe `portal off`. El LED da 1 destello cian largo.

Si pasan **10 minutos sin actividad** en la página, se cierra solo. El WiFi solo está encendido mientras el portal está abierto, para no gastar batería. El Bluetooth sigue funcionando todo el tiempo y las notificaciones no se pierden.

## Qué se puede configurar
| Sección | Opciones |
|---|---|
| Notificaciones por app | Para cada regla (Llamadas, WhatsApp, Slack, Discord, Messenger, Otras apps): activar o desactivar, color del LED, número de pitidos, duración, pausa y repeticiones. El botón «Probar» guarda los cambios y reproduce el aviso. |
| General | Brillo del LED (5–100 %), sonido sí/no, horario de silencio (solo LED, sin pitidos) |
| Teléfono | Estado de la conexión, número de teléfonos emparejados, olvidar teléfonos |
| Red del portal | Cambiar la contraseña o dejar la red abierta. Se aplica la próxima vez que se abra el portal. |
| Sistema | Versión de firmware, estado del cargador |

Todo se guarda en NVS y sobrevive a reinicios y a cortes de batería.

## Hora y horario de silencio
La placa no tiene reloj propio. Cada vez que se abre el portal, la página le pasa la hora y la zona horaria del teléfono. Si la placa se queda sin alimentación, pierde la hora y el horario de silencio no se aplica hasta que se vuelva a abrir el portal.

Pendiente: leer la hora del iPhone por BLE (Current Time Service), para que no haga falta abrir el portal.

## API (para pruebas)
| Método | Ruta | Datos |
|---|---|---|
| GET | `/api/state` | JSON con estado, ajustes y reglas |
| POST | `/api/config` | Formulario: `brightness`, `sound`, `quiet_en`, `quiet_start`, `quiet_end`, `ap_pass`, `ap_open`, y por regla `<regla>_en`, `_color` (hex sin #), `_beeps`, `_on`, `_gap`, `_rep` |
| POST | `/api/test` | `rule=<regla>` |
| POST | `/api/time` | `epoch=<segundos UTC>&tz=<minutos respecto a UTC>` |
| POST | `/api/forget` | — |
| POST | `/api/exit` | — |

## Limitaciones conocidas
- La contraseña del portal y los ajustes se guardan sin cifrar en NVS. Para producción habría que activar el cifrado de flash y de NVS.
- El portal funciona por HTTP sin TLS: el acceso lo protege la contraseña WPA2 de la red.
