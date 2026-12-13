# DeepPulse — app móvil (Flutter, iOS y Android)

App compañera del DeepPulse. Configura la placa por BLE a través del canal Control/Response (protocolo v2, ver [`docs/config_api.md`](../docs/config_api.md)). En Android, además, reenvía las notificaciones del teléfono.

| Función | iOS | Android |
|---|---|---|
| Colores, patrones y activar o desactivar cada app | ✅ | ✅ |
| Brillo, volumen, vibración, salidas, horario de silencio | ✅ | ✅ |
| WiFi de casa (con búsqueda de redes) y Slack directo | ✅ | ✅ |
| Actualizaciones OTA (buscar, instalar, automáticas) | ✅ | ✅ |
| Notificaciones del teléfono → DeepPulse | Las envía el propio iOS por ANCS, sin la app | Servicio nativo `NotificationForwarder` (Kotlin) |

## Estado
Escrita el 2026-12-12 en un PC **sin el SDK de Flutter**: todavía **no se ha compilado ni probado**. Faltan los ficheros de proyecto que genera `flutter create`.

## Primera vez
Requisitos: Flutter 3.27 o superior. Para Android, Android Studio y su SDK. Para iOS, un Mac con Xcode y una cuenta de Apple Developer.
```bash
cd app
flutter create --org dev.dsd --project-name deeppulse --platforms=android,ios .
flutter pub get
flutter run
```
`flutter create` no sobrescribe los ficheros que ya existen. Se conservan:
- `lib/`
- `android/app/src/main/AndroidManifest.xml`
- los `.kt` de `android/app/src/main/kotlin/dev/dsd/deeppulse/`
- `ios/Runner/Info.plist`

Si `flutter create` genera otro `MainActivity.kt` en otra ruta, bórralo: el bueno es el de `dev/dsd/deeppulse`.

Ajustes que hay que revisar después de `flutter create`:
- **Android:** `minSdk 21` o superior en `android/app/build.gradle(.kts)`; `flutter_blue_plus` lo exige.
- **iOS:** *Deployment target* 13.0 o superior. En Xcode, el equipo de firma en *Signing & Capabilities*.

## Uso
1. Abre la app y pulsa **Buscar**.
   - La placa aparece como «DeepPulse».
   - Si el iPhone ya está conectado a la placa por ANCS, sale como «Ya conectado a este teléfono».
2. La primera vez, el teléfono pide **emparejar**: acéptalo.
3. Pestañas:
   - **Estado**
   - **Apps**: toca el círculo para elegir el color y la fila para ver el patrón.
   - **Aviso**: brillo, sonido, vibración, salidas y silencio.
   - **Red**: WiFi y Slack.
   - **Ajustes**: actualizaciones, reenvío de Android, portal y teléfonos.
4. **Android:** en *Ajustes → Reenviar notificaciones de Android*, concede el **acceso a notificaciones** a DeepPulse y activa el interruptor. Desde ese momento el servicio reenvía las notificaciones nuevas aunque la app esté cerrada.

## Privacidad
El servicio de Android solo lee el **nombre del paquete** y la **categoría** de cada notificación. Nunca accede al título ni al texto, y no guarda nada. iOS envía lo mismo por ANCS y el firmware solo pide el identificador de la app.

## Estructura
```
lib/
  main.dart                         tema y arranque
  ble/deeppulse_device.dart         conexión, órdenes Control/Response, trocea las órdenes set largas
  platform/android_forwarder.dart   canal con el servicio nativo de Android
  screens/connect_screen.dart       búsqueda y conexión
  screens/device_screen.dart        pestañas de configuración
android/app/src/main/kotlin/dev/dsd/deeppulse/
  MainActivity.kt                   MethodChannel "dev.dsd.deeppulse/forwarder"
  NotificationForwarder.kt          NotificationListenerService + escritura BLE (trama v1)
```

## Limitaciones conocidas
- La placa atiende a **un teléfono cada vez**.
- En Android, el servicio de reenvío y la app abren dos conexiones GATT al mismo dispositivo. Android las comparte en un único enlace.
- Ignora las actualizaciones silenciosas de una notificación (`FLAG_ONLY_ALERT_ONCE`) y los resúmenes de grupo, y no reenvía la misma app más de una vez cada 1,5 s.

## Modo demostración y capturas
- La app incluye una placa simulada: en la pantalla de búsqueda, «Ver la app en modo demostración».
- Vista previa web con la placa simulada: `flutter build web -t lib/main_demo.dart` y servir `build/web`.
- Capturas de todas las pantallas (`test/goldens/`): `flutter test --update-goldens test/screens_test.dart`.

## Compilar en Windows
Smart App Control bloquea `dart.exe` (no está firmado). Si está activo, compila en GitHub Actions (workflow `app`, que deja el APK como artefacto) o desactívalo en *Seguridad de Windows → Control de aplicaciones y navegador*.
