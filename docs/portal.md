# Portal de configuración — DeepPulse (firmware 0.4.0)

## Cómo se abre
1. **Mantén pulsado el botón 3 segundos.** El LED da 3 destellos cian con pitidos. Desde la consola también vale `portal on`.
2. En el teléfono o el ordenador, conéctate a la red WiFi **`DeepPulse-XXXX`**. Las cuatro últimas cifras salen de la MAC; en la placa de desarrollo es `DeepPulse-56DD`.
   - Contraseña por defecto: **`deeppulse`**. Se puede cambiar o quitar desde el propio portal.
3. La página se abre sola. Si no, entra en **http://192.168.4.1**.

## Cómo se cierra
- *Sistema → Cerrar portal*.
- Volver a mantener pulsado el botón 3 s, o escribir `portal off` en la consola. El LED da 1 destello cian largo.
- Se cierra solo tras **10 minutos sin actividad**.

El Bluetooth sigue funcionando todo el tiempo. El WiFi del portal solo está encendido mientras está abierto. Si hay WiFi de casa configurado y Slack directo o las actualizaciones están activados, la placa también queda conectada a esa red (modo AP + STA).

## Secciones
| Pestaña | Qué se configura |
|---|---|
| Apps | Para cada regla (Llamadas, WhatsApp, Slack, Discord, Messenger, Otras apps): activar o desactivar, color, pitidos, duración, pausa y repeticiones. «Probar» guarda la regla y la reproduce. |
| Luz y aviso | Brillo del LED; sonido y volumen; vibración e intensidad; qué hay conectado en J2 y en TP4 (buzzer, motor o nada) |
| Silencio | Horario de silencio (solo LED) y botón para poner la hora del teléfono |
| WiFi y Slack | WiFi de casa (con búsqueda de redes) y Slack directo con token `xapp-` (ver [`slack.md`](slack.md)) |
| Actualizar | Versión instalada y última publicada, actualización automática, buscar e instalar ([`ota.md`](ota.md)) |
| Sistema | Teléfonos emparejados, contraseña de la red del portal, reiniciar, cerrar el portal |

Arriba se ve siempre el estado: teléfono, WiFi, Slack, batería y hora. Se actualiza cada 3 s. Cada sección se guarda por separado y solo envía sus propios campos. Todo queda en NVS y sobrevive a reinicios.

## Hora
La placa no tiene reloj con batería. Recibe la hora:
- del teléfono, cada vez que se abre el portal;
- por **NTP**, cuando está conectada al WiFi de casa.

Sin ninguna de las dos, el horario de silencio no se aplica.

## API
La página usa la API común descrita en [`config_api.md`](config_api.md): `GET /api/state` y `POST /api/<orden>`. La app móvil usa la misma API por BLE.

## Limitaciones conocidas
- El portal va por HTTP sin TLS: el acceso lo protege la contraseña WPA2 de la red del portal.
- Las contraseñas y el token de Slack se guardan sin cifrar en NVS (pendiente para producción: cifrado de flash y de NVS).
