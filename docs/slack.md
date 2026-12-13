# Slack directo — DeepPulse (firmware 0.4.0)

Es **opcional y viene desactivado**. Con Slack directo, la placa recibe los mensajes por el WiFi de casa mediante **Socket Mode**, aunque el teléfono no esté cerca. No hace falta abrir ningún puerto ni tener un servidor: la placa abre la conexión hacia Slack.

Sin Slack directo, los avisos de Slack siguen llegando desde el teléfono por BLE, igual que los de cualquier otra app.

## 1. Crear la app de Slack (una sola vez, desde un ordenador)

### Opción rápida: con un manifiesto
1. En https://api.slack.com/apps, pulsa **Create an App** → **Paste a manifest** (o *From a manifest*), elige tu espacio de trabajo y pega este JSON:
   ```json
   {
     "display_information": { "name": "DeepPulse" },
     "oauth_config": {
       "scopes": { "user": ["im:history", "mpim:history"] }
     },
     "settings": {
       "event_subscriptions": { "user_events": ["message.im", "message.mpim"] },
       "socket_mode_enabled": true,
       "org_deploy_enabled": false,
       "token_rotation_enabled": false
     }
   }
   ```
2. **Install App** → *Install to Workspace* y acepta. **Sin este paso la placa se conecta, pero Slack no le envía ningún mensaje.**
3. **Basic Information** → **App-Level Tokens** → *Generate Token and Scopes*, con el permiso `connections:write`. Copia el token `xapp-…`. Deja *Token rotation* apagado: con rotación el token caduca y la placa deja de conectar.

No confundas este token con otros que da Slack: el *User OAuth Token* (`xoxp-…`) y los *App Configuration Tokens* (`xoxe.xoxp-…`) no sirven para la placa.

### Opción manual
1. Entra en https://api.slack.com/apps → **Create New App** → **From scratch**. Ponle un nombre (por ejemplo «DeepPulse») y elige tu espacio de trabajo.
2. **Socket Mode** → actívalo. Slack pide crear un *App-Level Token*: llámalo «deeppulse», dale el permiso `connections:write` y genéralo. Copia el token, que empieza por **`xapp-`**.
3. **OAuth & Permissions** → *User Token Scopes*. Añade:
   - `im:history` (mensajes directos)
   - `mpim:history` (mensajes directos en grupo)
   - opcional: `channels:history` y `groups:history` si quieres avisos de canales (pueden ser muchos)
4. **Event Subscriptions** → actívalo → *Subscribe to events on behalf of users*. Añade:
   - `message.im`
   - `message.mpim`
   - opcional: `message.channels` y `message.groups`
5. **Install App** → *Install to Workspace* y acepta los permisos. La placa no necesita el *User OAuth Token* que aparece; solo el `xapp-`.

Si tu espacio de trabajo exige la aprobación de un administrador para instalar apps, pídesela.

## 2. Configurar la placa
1. Abre el portal (botón 3 s) → **WiFi y Slack**.
2. **WiFi de casa**: busca la red, escribe la contraseña y pulsa *Guardar WiFi*. Solo se admiten redes de 2,4 GHz.
3. **Slack directo**: activa el interruptor, pega el token `xapp-…` y pulsa *Guardar Slack*.
4. En unos segundos el estado debe pasar a **Conectado** y el indicador «Slack» se pone verde.

Desde la consola: `api set wifi_ssid=Casa&wifi_pass=clave`, después `api set slack_en=1&slack_token=xapp-...` y para comprobarlo `api get`.

## Qué avisa
- Cada evento `message` o `app_mention` que Slack entrega activa la regla **slack** (color y patrón configurables).
- No avisan:
  - tus propios mensajes enviados desde otro dispositivo;
  - los mensajes de bots;
  - las ediciones, los borrados y las entradas o salidas de canal.
- Mientras Slack directo está conectado, las notificaciones de Slack que llegan del teléfono se ignoran, para que el mismo mensaje no avise dos veces.

## Privacidad
El firmware solo lee del evento su tipo, el usuario que lo envía, si viene de un bot y el tipo de canal. El texto del mensaje llega en la memoria RAM porque Slack lo incluye en el evento, pero **nunca se muestra en los registros, no se guarda y se descarta al instante**. El token se guarda en NVS sin cifrar (ver la nota de seguridad en `docs/config_api.md`).

## Problemas
| Estado | Causa probable |
|---|---|
| `Token no válido` (`invalid_auth`, `not_allowed_token_type`) | El token no es el de nivel de app (`xapp-`) o se revocó. Genera otro en *Basic Information → App-Level Tokens*. |
| `Token no válido` (`missing_scope`) | Es un token `xapp-`, pero le falta el permiso `connections:write`. En *Basic Information → App-Level Tokens*, genera otro token con ese permiso. |
| Conectado, pero no llega ningún aviso | La app no está instalada (*Install App* → *Install to Workspace*), faltan las suscripciones de usuario o no se reinstaló la app tras añadirlas. En la consola no aparece ninguna línea `slack: envelope`. |
| `Error, reintentando` | No hay internet, o Slack no responde. La placa reintenta sola, esperando de 5 s a 5 min. |
| WiFi `No conecta` | La contraseña es incorrecta o la red es de 5 GHz. |

## Consumo
Mantener el WiFi conectado gasta bastante más batería que solo el BLE. Slack directo tiene sentido cuando DeepPulse está enchufado por USB.
