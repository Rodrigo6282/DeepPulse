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
El portal tiene el mismo diseño y las mismas pestañas que la app (barra inferior):

| Pestaña | Qué se configura |
|---|---|
| Inicio | Si no hay ningún teléfono conectado, tarjeta «Vincula tu teléfono». Estado general: apps que avisan, «Probar aviso», batería (estado del cargador; rev.A no mide el %), teléfono, WiFi, Slack, firmware y horario de silencio |
| Apps | Activar o desactivar cada regla (Llamadas, WhatsApp, Slack, Discord, Messenger, Otras apps). Al tocarla: color (paleta o libre), ritmo (Suave, Doble, Triple, Largo, Insistente) y ajuste fino de pitidos, duración, pausa y repeticiones. «Probar» guarda la regla y la reproduce |
| Aviso | Brillo del LED; sonido y volumen; vibración e intensidad; horario de silencio con barra de 24 h y «Poner en hora»; qué hay conectado en J2 y en TP4 |
| Conexión | Interruptor del WiFi (apagarlo alarga la batería), WiFi de casa con búsqueda de redes, Slack directo con token `xapp-` (ver [`slack.md`](slack.md)) |
| Sistema | «Vincular un teléfono», actualizaciones ([`ota.md`](ota.md)), teléfonos emparejados, contraseña de la red del portal, reiniciar, cerrar el portal |

**Vincular un teléfono:** hoja guiada con pestañas iPhone y Android, estado en tiempo real (avisa cuando el teléfono queda conectado), ayuda si no aparece o no avisa y botón «Probar aviso». El iPhone se vincula en Ajustes › Bluetooth › DeepPulse y no necesita app. Android necesita la app para reenviar las notificaciones.

El estado se actualiza cada 3 s. Los interruptores, deslizadores y selectores se guardan al momento; el editor de cada app, el WiFi, el token y la contraseña del portal tienen su propio botón. Todo queda en NVS y sobrevive a reinicios.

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
