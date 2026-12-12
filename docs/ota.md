# Actualizaciones OTA — DeepPulse (firmware 0.4.0)

La placa se actualiza sola desde los **releases de GitHub** del repositorio público `Rodrigo6282/DeepPulse`.

## Cómo funciona en la placa
- **Requisitos:** el WiFi de casa configurado y «Actualizar automáticamente» activado (lo está por defecto).
- **Comprobación:** 3 minutos después de conectarse al WiFi, y después cada 6 horas, la placa descarga `https://github.com/Rodrigo6282/DeepPulse/releases/latest/download/version.txt`.
- **Instalación automática:** si esa versión es mayor que la instalada, descarga `deeppulse-revA.bin` en el slot OTA libre. Solo lo hace con **alimentación USB** (cargador en CHARGING o COMPLETE), para que una batería agotada no corte la escritura.
- **Sin USB:** queda en «Hay una versión nueva» y vuelve a mirar cada 10 minutos.
- **Validación de la imagen:** antes de escribirla se comprueba que es firmware DeepPulse (`project_name` = `deeppulse_fw`) y que su versión es mayor que la instalada.
- **Reversión:** tras reiniciar, la imagen nueva queda *pendiente de verificar*. Si arranca hasta el final de `app_main`, se marca como válida. Si se cuelga o se reinicia antes, el bootloader vuelve a la versión anterior en el siguiente arranque (`CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE`).
- **Manual:** se puede pedir desde el portal (*Actualizar → Buscar ahora / Instalar*), desde la app o desde la consola (`api ota_check`, `api ota_install`). La instalación manual no exige USB.

## Particiones (`firmware/partitions.csv`)
| Nombre | Offset | Tamaño |
|---|---|---|
| nvs | 0x9000 | 24 KB (emparejamientos y ajustes) |
| otadata | 0xF000 | 8 KB |
| phy_init | 0x11000 | 4 KB |
| ota_0 | 0x20000 | 1,875 MB |
| ota_1 | 0x200000 | 1,875 MB |
| coredump | 0x3E0000 | 64 KB |

El firmware 0.4.0 ocupa el 78 % de un slot.

El paso de la tabla de una sola partición (0.3.x) a la de OTA hay que flashearlo por USB una vez. NVS no se mueve, así que se conservan los emparejamientos y los ajustes.

## Publicar una versión
1. Sube `DP_FW_VERSION` en `firmware/include/version.h` (por ejemplo `0.4.1`). Es la única fuente de la versión: CMake la usa como `PROJECT_VER`, que es la que viaja en la imagen.
2. Haz commit y push a `main`.
3. Crea la etiqueta y súbela: `git tag v0.4.1 && git push origin v0.4.1`.
4. El workflow `.github/workflows/firmware.yml` hace lo siguiente:
   - comprueba que la etiqueta coincide con `version.h`;
   - compila el firmware;
   - publica un release con estos ficheros:
     - `deeppulse-revA.bin`: imagen para OTA;
     - `version.txt`;
     - `deeppulse-revA-full.bin`: imagen completa para flashear en 0x0 una placa nueva.
5. Las placas se actualizan solas en las siguientes horas, o al momento con «Buscar ahora».

**Importante:** no publiques como release normal una versión sin probar. Para pruebas, márcala como *pre-release*: `releases/latest` ignora los pre-releases.

## Seguridad (pendiente para producción)
Ahora la descarga va por HTTPS validado con el paquete de CAs de Mozilla. Las imágenes **no están firmadas**: quien consiga publicar un release en el repositorio podría instalar firmware en las placas. Antes de vender el producto:
- Activar **Secure Boot v2** y la firma de imágenes (`CONFIG_SECURE_SIGNED_APPS_*`), con la clave privada fuera del repositorio y del CI público.
- Activar el **cifrado de flash y de NVS**, para proteger el WiFi, el token de Slack y las claves BLE.
- Proteger la rama `main` y las etiquetas `v*` en GitHub.
