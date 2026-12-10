# Procedimiento de bring-up — DeepPulse rev.A (fase 1)

Firmware: `firmware/` (PlatformIO + ESP-IDF). La consola va por el USB nativo del ESP32-C3 (conector J3).

## 0. Antes de alimentar
1. Inspección visual: orientación de U2, IC1, D2, Q1/Q2; puente JP1 cerrado (o amperímetro en J1).
2. Con multímetro y sin alimentar: VDD–GND, VBAT–GND y VBUS–GND no deben estar en corto.
3. **Rework recomendado antes de probar** (ver `hardware_review_revA.md`):
   - A2: 10k de U1 pin 16 (IO2) a VDD, si el módulo no lo trae interno.
   - A3: 1 µF entre TP1 (EN) y GND.

## 1. Alimentación
| Paso | Medida | Esperado |
|---|---|---|
| USB sin batería | VBUS (C4) | ≈ 5 V |
| Batería sin USB | VBAT | tensión de la batería |
| Batería sin USB | VDD (TP2) | 3,3 V ± 3 % |
| Batería sin USB | Consumo en J1 (JP1 abierto) | anotar en reposo y con la consola abierta |

## 2. Flasheo y consola
```
cd firmware
pio run -t upload        # COM6 configurado en platformio.ini
pio device monitor
```
Si el puerto no aparece: mantener TP6 (BOOT) a GND, pulsar TP1 (EN) a GND y soltar, y volver a flashear.

Al arrancar se ejecuta `selftest` automáticamente. `help` lista los comandos.

## 3. Pruebas

| Prueba | Comando | Criterio de aceptación |
|---|---|---|
| Información | `info` | Muestra chip ESP32-C3 y el mapa de pines |
| LED | `ledtest` | Rojo, verde, azul y blanco visibles en ese orden. Anotar brillo de verde/azul (se esperan tenues, M2). |
| LED manual | `led 255 0 0` … `led 0 0 0` | Color correcto en cada canal |
| Botón | `btn 10` | Cada pulsación imprime PRESS/release, sin rebotes dobles |
| Buzzer activo | `buzzmode active`, `buzztest` | 3 pitidos |
| Buzzer pasivo | `buzzmode passive`, `buzztest` | Barrido 1–5 kHz; anotar la frecuencia más fuerte |
| Batería (ADC) | `bat` | rev.A: informa que IO7 no tiene ADC (esperado, C1) |
| Batería (divisor) | `baten on` + multímetro en BAT_MON (R18) | VBAT/11 (±5 %). Después `baten off` → ≈ 0 V |
| Cargador | `chgmon 60` | Ver tabla abajo |

### Estados del cargador (`chgmon`)
| Situación | STAT1 | STAT2 | Esperado |
|---|---|---|---|
| Batería, sin USB | 1 | 1 | NO USB / STANDBY / FAULT. **Anotar si lee otra cosa (M1).** |
| USB + batería descargada | 0 | 1 | CHARGING |
| USB + batería llena | 1 | 0 | COMPLETE |
| USB sin batería | ? | ? | Anotar; sin power-path puede oscilar (M4) |

Medir también la corriente de carga en J1: con R7 = 1k debería acercarse a 1 A si la fuente lo permite (A1). Vigilar la temperatura de U2.

## 4. Registro de resultados
Anotar por placa: número de serie, fecha, resultado de cada prueba, consumos y reworks aplicados.

| Fecha | Placa | Resultado |
|---|---|---|
| 2026-12-09 | Placa de desarrollo (COM6), sin reworks | Flasheo OK (ESP-IDF 6.1.1). `selftest` ×3 OK, confirmado visualmente por el usuario. Cargador lee STAT1=0/STAT2=1 (CHARGING) con USB conectado. Batería no medible (C1). `btn 20` OK: 17 pulsaciones (90 ms a 1,9 s), cada una con su liberación, sin rebotes. Pendiente: brillo de verde/azul, tipo de buzzer, medida manual del divisor. Flash original guardada en `firmware/backup/`. |
