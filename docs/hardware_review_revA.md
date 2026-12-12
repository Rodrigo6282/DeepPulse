# Revisión de hardware — DSD_DeepPulse_ESP v1.0 rev.A

- **Fecha de revisión:** 2026-12-09
- **Fuentes:** esquemático `hardware/SHC-DSD_DeepPulse_ESP_v1.0 rev.A(24-02-2025).pdf` (1 hoja, pág. 1), BOM `hardware/Project Outputs.../BOM-DSD_DeepPulse_ESP_v1.0 rev.A(20-02-2025).xlsx`, DRC del 24-02-2025, Gerbers.
- **Método:** las conexiones se verificaron con la referencia cruzada de nets que Altium embebe en el texto del PDF (p. ej. `PIJ601 PIR1502 PIU103 NLBTN01` = J6.1, R15.2 y U1 pin 3 en la net BTN_1), contrastada con el pinout del módulo dibujado en la misma página.
- Los puntos marcados **[verificar]** dependen de datos de hojas de datos que no se han confirmado todavía.

## 1. Resumen por bloques

| Bloque | Implementación (PDF pág. 1 / fila de BOM) |
|---|---|
| USB | J3 USB4105-GF-A. CC1→R5 5.1k→GND, CC2→R6 5.1k→GND (sink). DP1/DP2→USB_P (IO19), DN1/DN2→USB_N (IO18). C4 10 µF en VBUS. Sin ESD. |
| Cargador | U2 MCP73833T-FCI/MF. VDD(1,2)=VBUS, VBAT(9,10)=VBAT. PROG=R7 1k, THERM=R8 10k fijo. STAT1→CHG (R20 10k a VDD), STAT2→CHG_END (R19 10k a VDD), PG sin conectar. |
| Batería | J4 (pin1 GND, pin2) → JP1 → VBAT. J1 en paralelo con JP1 (medida de corriente). |
| Regulador | IC1 TPS78533QWDRBRQ1 (1 A, BOM fila 7). IN y EN = VBAT, OUT = net **VDD** (3,3 V). C3 10 µF entrada, C1 10 µF tántalo salida (BOM fila 3). |
| MCU | U1 ESP32-C3-WROOM-02-H4. EN: R1 10k + TP1, sin condensador. BOOT (IO9): solo TP6. |
| LED | Externo en J5 (M50-3530442): pin1 VDD (ánodo común), pin2/3/4 ← R2/R3/R4 680 Ω ← LED_G/LED_R/LED_B. Activo bajo. LED previsto: Würth 150141M173100 (BOM fila 5, D1). |
| Buzzer / háptico | J2 (M50-3530242): pin1 VDD, pin2 drenador de Q2 (NTE4153N). Puerta: R9 1k desde HAPTIC, R10 10k a GND. D2 1N4148WS flyback. BOM fila 2: DFRobot FIT0774. |
| Botón | Externo en J6: pin1 BTN_1 (R15 10k a VDD), pin2 GND. Activo bajo. BOM fila 14 lista SW1 EVP-AAM02W. |
| Monitor batería | VBAT→R16 10k→Q1 (D-S)→BAT_MON→R18 1k→GND. Puerta Q1 = BAT_MON_EN con R17 10k a GND. Relación 1:11. |
| Test points | TP1 EN, TP2 VDD, TP3 GND, TP4 DEBUG_RX, TP5 DEBUG_TX, TP6 BOOT, TP7 GND. |
| PCB | 2 capas, 30 × 30 mm, esquinas R3 mm (`.GM`). |

## 2. Mapa de pines de U1 (verificado)

| Pin | GPIO | Net | Función |
|---|---|---|---|
| 1 | 3V3 | VDD | Alimentación |
| 2 | EN | EN | R1 10k pull-up, TP1 |
| 3 | IO4 | BTN_1 | Botón J6, activo bajo |
| 4 | IO5 | HAPTIC | Puerta Q2 → buzzer J2, activo alto |
| 5 | IO6 | BAT_MON_EN | Puerta Q1, activo alto |
| 6 | IO7 | BAT_MON | Divisor 1:11 — **sin ADC** |
| 7 | IO8 | CHG_END | STAT2 de U2 (strapping) |
| 8 | IO9 | BOOT | TP6 (strapping) |
| 10 | IO10 | CHG | STAT1 de U2 |
| 11 | RXD (GPIO20) | DEBUG_RX | TP4 |
| 12 | TXD (GPIO21) | DEBUG_TX | TP5 |
| 13 | IO18 | USB_N | USB D− |
| 14 | IO19 | USB_P | USB D+ |
| 15 | IO3 | LED_B | R4 → J5.4, activo bajo |
| 16 | IO2 | — | Sin conectar (strapping) |
| 17 | IO1 | LED_R | R3 → J5.3, activo bajo |
| 18 | IO0 | LED_G | R2 → J5.2, activo bajo |
| 9, 19–39 | — | GND | |

**Diferencias con el mapa preliminar que circulaba:** BTN_1 es IO4 (no IO3), HAPTIC es IO5 (no IO4), BAT_MON_EN es IO6 (no IO5), LED_B es IO3 (no IO2), IO2 no está conectado. No existe una net "3V3": el riel se llama VDD.

## 3. Hallazgos

### 🔴 Crítico

**C1 — BAT_MON en IO7, que no tiene ADC.** En el ESP32-C3 solo GPIO0–4 (ADC1) y GPIO5 (ADC2) son analógicos. En rev.A no es posible medir la tensión de batería por firmware.
- IO2 (libre) no sirve: es strapping y R18 lo fijaría a nivel bajo en el arranque.
- Rework rev.A: liberar un pin de GPIO0–4 (p. ej. intercambiar BTN_1/IO4 con BAT_MON cortando dos pistas). Requiere revisar el ruteo en el PcbDoc.
- Rev.B: BAT_MON en IO4 (ADC1_CH4), BTN_1 en IO7.

### 🟠 Alto

**A1 — Corriente de carga de 1 A.** MCP73833: I_REG = 1000 V / R_PROG → R7 = 1 kΩ ⇒ 1000 mA (máximo del CI).
- Con solo Rd 5.1k la placa solo tiene garantizados 500 mA de un puerto USB por defecto.
- Disipación ≈ (5 − 3,7) × 1 A ≈ 1,3 W en DFN 3×3 → regulación térmica.
- Requiere batería ≥ 1000 mAh para no superar 1C.
- Propuesta: R_PROG 2,2k–4,7k (≈ 450–210 mA) según la capacidad de la batería.

**A2 — IO2 (strapping) flotante.** El ESP32-C3 requiere GPIO2 = 1 para SPI boot y download boot. **[verificar]** si el módulo WROOM-02 incluye pull-up interno. Rework: 10k del pin 16 a VDD.

**A3 — EN sin condensador.** Espressif recomienda RC 10k + 1 µF en CHIP_EN. Riesgo de arranques fallidos con rampas lentas. Rework: 1 µF entre TP1 y GND (TP3/TP7).

### 🟡 Medio

- **M1 — Pull-ups de STAT a VDD con U2 alimentado de VBUS.** Sin USB, los pines STAT estarían por encima de VDD(U2)+0,3 V. **[verificar]** máximo absoluto del MCP73833 y posible retroalimentación de VBUS (~0,3 mA por pin desde la batería).
- **M2 — LED verde y azul casi apagados.** Vf 3,2 V (BOM fila 5) con 3,3 V y 680 Ω → ~0,15 mA. Rojo ≈ 1,9 mA. Propuesta: R3/R4 de 100–150 Ω o ánodo a VBAT. Relevante porque el color es la forma de identificar cada app.
- **M3 — Sin ESD en USB** (D+/D−, CC, VBUS). Propuesta: USBLC6-2 + TVS en VBUS.
- **M4 — Sin power-path.** El sistema consume de VBAT durante la carga (afecta la terminación); sin batería el 3V3 puede ser inestable.
- **M5 — THERM con 10k fijo, sin protección de polaridad en J4.** Se depende del PCM de la batería.
- **M6 — PG sin conectar.** Sin PG no se distingue "sin USB" de "fallo de temperatura/timer" (ambos STAT1/STAT2 en alta impedancia). **[verificar]** tabla de estados del MCP73833.
- **M7 — BOM (20-02) desactualizado** frente al esquemático (24-02): lista D1 y SW1 (ahora externos vía J5/J6) y no lista J1, J2, J4, J5, J6, JP1.

### 🟢 Bajo / informativo

- **B1 — IO8 (CHG_END) es strapping.** Con IO9 = 0 (download manual vía TP6) y carga completa (STAT2 = L) se produce la combinación inválida IO8 = 0 / IO9 = 0. Flashear por USB nativo no debería verse afectado.
- **B2 — Buzzer alimentado de VDD (salida del LDO).** Ruido en el riel del MCU; D2 limitado a 150 mA. **[verificar]** corriente del FIT0774. Q2 (915 mA) es suficiente.
- **B3 — LDO:** 1 A; disipación en picos (WiFi + buzzer) ≈ (4,2 − 3,3) × 0,45 ≈ 0,4 W, aceptable. Por debajo de VBAT ≈ 3,5 V sale de regulación **[verificar dropout]**.
- **B4 — Divisor 1:11:** 0,27–0,38 V para 3,0–4,2 V. Usa poco rango del ADC. Rev.B: 1:2 con 100k/100k.
- **B5 — DRC (24-02-2025): 10 violaciones, todas de serigrafía.** 2 silk-to-silk (texto "J1" sobre su contorno) y 8 de Board Clearance: textos "+ −" y "B R G" en el borde, contorno del USB-C que sobresale 1,3 mm (intencional) y contorno del módulo en el borde (correcto para la antena). Se pueden dispensar, pero conviene mover los dos textos para que el fabricante no los recorte.
- **B6 — Sin pulsadores BOOT/RESET**, solo TP6/TP1. Flashear por USB nativo no los necesita.
- ✅ **Zona de antena sin cobre** en GTL/GBL (x 6–24 mm, y ≥ 24 mm). Comprobación preliminar sobre los Gerbers.
- ✅ **USB-C** con Rd correctas y D+/D− en IO19/IO18.

## 4. Propuestas para rev.B (resumen)

1. BAT_MON a un pin ADC1 (IO4) y BTN_1 a IO7.
2. Pull-up 10k en IO2 y 1 µF en EN.
3. R_PROG según la batería (≤ 0,5–1C, ≤ 500 mA si se carga desde puertos USB estándar).
4. Pull-ups de STAT/PG a VBUS con divisor, o conectar PG a un GPIO.
5. LED: bajar R3/R4 o alimentar el ánodo desde VBAT.
6. ESD en USB.
7. Buzzer alimentado desde VBAT.
8. Actualizar el BOM.

## Salidas de aviso en el firmware 0.4.0 (buzzer y motor)
El firmware maneja dos salidas, y cada una se configura como `buzzer`, `motor` o `none`. Las dos van con PWM a 20 kHz: el ciclo de trabajo fija el volumen o la intensidad de vibración.

- **J2 (IO5, HAPTIC):** ya está en la placa. Q2 NTE4153N en lado bajo, con D2 1N4148WS como diodo de libre circulación (pág. 1 del esquemático). Sirve tanto para un buzzer **activo** como para un motor de vibración pequeño.
  - Con motor, la corriente pico tiene que quedar por debajo de los 150 mA de D2. **[verificar]** la del motor elegido.
  - Un buzzer **pasivo** no suena a 20 kHz: haría falta generar el tono a su frecuencia de resonancia, cosa que este firmware no hace.
- **TP4 (GPIO20, DEBUG_RX):** segunda salida, solo con una modificación (*rework*) en rev.A, porque el pin no tiene driver en la placa. Montaje propuesto, **sin probar**:
  1. TP4 → resistencia de 1 kΩ → puerta de un NMOS de nivel lógico (p. ej. AO3400A o 2N7002 para cargas de menos de 200 mA). Resistencia de 100 kΩ de puerta a GND.
  2. Carga entre la alimentación y el drenador. Para un motor, un diodo Schottky (p. ej. 1N5819) en antiparalelo con la carga.
  3. Alimentar la carga desde VBAT mejor que desde VDD, para no meter ruido en el riel del MCU (ver B2).
  4. Al usar GPIO20 se pierde DEBUG_RX. La consola sigue disponible por USB.
- Para la próxima revisión, poner en la placa un segundo driver igual al de J2 y llevar el motor a VBAT.
