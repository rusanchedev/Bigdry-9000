# BigDry 9000: periféricos de la placa v6

Datos sacados del esquema real de la v6 (`BigDry_ESP32C6.kicad_sch`), no de memoria.
Microcontrolador: **ESP32-C6-WROOM-1-N8 (U1)**. En la tabla, "Pin U1" es el número de
patilla del módulo y "GPIO" es el nombre que se usa en el firmware.

## Resumen de GPIO

| GPIO | Pin U1 | Red | Periférico | Sentido |
|---|---|---|---|---|
| GPIO2 | 27 | DISP_TX | Pantalla, TX | Salida |
| GPIO3 | 26 | DISP_RX | Pantalla, RX | Entrada |
| GPIO4 | 4 | A02_TX | A02YYUW, orden al sensor | Salida |
| GPIO5 | 5 | A02_RX | A02YYUW, datos del sensor | Entrada |
| GPIO6 | 6 | I2C_SDA | SHT40 | E/S |
| GPIO7 | 7 | I2C_SCL | SHT40 | Salida |
| GPIO8 | 10 | GPIO8 | Pin de arranque, con 10 k a 3,3 V (R3) | No se usa |
| GPIO9 | 15 | BOOT | Pulsador SW4 (BOOT) | Entrada |
| GPIO10 | 11 | WATER | Boya del depósito | Entrada |
| GPIO11 | 12 | GPIO11 | Zumbador | Salida |
| GPIO12 | 13 | USB_DN | USB-C, D− | USB |
| GPIO13 | 14 | USB_DP | USB-C, D+ | USB |
| GPIO18 | 16 | RELAY_K1 | Relé del compresor | Salida |
| GPIO19 | 17 | RELAY_K2 | Relé de encendido del ventilador | Salida |
| GPIO20 | 18 | RELAY_K3 | Relé de velocidad del ventilador | Salida |
| GPIO23 | 21 | TEMP_1W | Bus 1-Wire de las sondas DS18B20 | E/S |
| EN | 3 | EN | Pulsador SW5 (RESET) | Entrada |

**GPIO libres:** 0, 1, 15, 16, 17, 21 y 22. GPIO16 y GPIO17 son la UART0 de programación.

---

## Red de 230 V

> Peligro: estos conectores y todo lo que hay por encima de la franja de aislamiento
> están a tensión de red con el aparato enchufado.

### Entrada de red
| Conector | Tipo | Señal |
|---|---|---|
| J1 | Faston 6,3 | Fase de entrada (AC_L_IN). Rótulo original: ACL |
| J2 | Faston 6,3 | Neutro de entrada (AC_N). Rótulo original: ACN |

- **F1 T4A 250 V**, fusible lento en la fase. Protege toda la placa, compresor incluido.
- **RV1 10D431K** (disco de 12 mm desde la v7), varistor entre fase y neutro contra picos de tensión.
- **CX1 100 nF X2**, condensador de filtro entre fase y neutro. **Se monta** (decidido:
  C183558, 310 VAC).

### Compresor
| Conector | Tipo | Señal |
|---|---|---|
| J3 | Faston 6,3 | Fase al compresor (AC_COMP). Rótulo original: COMP |
| J14 | Faston 6,3 | Neutro al compresor. Rótulo original: COM2 |

- **K1 Omron G2RL-1-E DC5** (16 A). El común (patilla 11) va a la fase y el contacto NA
  (patilla 14) va a J3.
- Lo maneja **GPIO18**: R6 de 100 Ω a la puerta de Q1 (AO3400A), R7 de 10 k a masa, y D2
  (1N4148W) como diodo de rueda libre en la bobina.

### Ventilador (dos velocidades)
| Conector | Tipo | Pin 1 | Pin 2 | Pin 3 | Pin 4 |
|---|---|---|---|---|---|
| J4 | JST VH 4 | HF, velocidad alta | LF, velocidad baja | Vacío (sin pin) | COM, neutro |

- **K2 Omron G5Q-14 DC5**, que enciende y apaga el ventilador. Lo maneja **GPIO19**
  (R8, Q2, R9 y D3).
- **K3 Omron G5Q-14 DC5**, que elige la velocidad: sin activar da baja y activado da alta.
  Lo maneja **GPIO20** (R10, Q3, R11 y D4).
- Camino de la corriente: fase → K2 → K3 → baja (contacto NC) o alta (contacto NA). Con un
  conmutador nunca pueden recibir corriente las dos velocidades a la vez.
- El firmware abre K2 antes de mover K3 y solo lo cierra después. Así K3 nunca conmuta con
  carga.
- **Confirmado** con la serigrafía de la placa original (HF, LF, hueco, COM, de izquierda a
  derecha mirando por el lado de los componentes). La pestaña de bloqueo del conector debe
  quedar hacia el mismo lado que en la original.

### Fuente de alimentación
- **PS1 Mean Well IRM-10-5**, 5 V y 2 A, alimentada por **F2 T1A** desde la fase.
- 5 V → D1 (SS34) → regulador **U7 AP2112K-3.3** → 3,3 V para el ESP32 y los sensores.
- El USB-C entra por D5 (SS14) solo al regulador. **No** alimenta los relés ni la pantalla.

---

## Baja tensión

### Pantalla táctil (J7)
| Pin | Señal | Notas |
|---|---|---|
| 1 | +5 V pantalla | Pasa por el fusible rearmable F3 de 1 A, con C12 de desacoplo |
| 2 | GND | |
| 3 | TX (del ESP32 a la pantalla) | GPIO2 a través de R25 de 100 Ω |
| 4 | RX (de la pantalla al ESP32) | GPIO3 a través de R26 de 100 Ω |

- Conector **JST XH de 4 vías**. Pantalla Waveshare ESP32-S3-Touch-LCD-2.1 (redonda; la que usa
  el firmware de `firmware/pantalla_s3`).
- UART a 3,3 V con protocolo propio. La pantalla envía las pulsaciones y la placa le
  devuelve el estado.
- **Vinculación Zigbee:** la opción «Vincular» de Ajustes envía `PAIR_START` y la placa
  responde con `PAIR_STATE`. Las protecciones siempre las ejecuta el ESP32-C6.
- **Pendiente:** medir el consumo real de la pantalla y comprobar el cable adaptador hacia
  la Waveshare.

### Sensor de humedad SHT40 (J6)
| Pin | Señal |
|---|---|
| 1 | +3,3 V |
| 2 | GND |
| 3 | SDA (GPIO6, con R18 de 4,7 k a 3,3 V) |
| 4 | SCL (GPIO7, con R19 de 4,7 k a 3,3 V) |

- Conector **JST XH de 4 vías**, el original. Bus I2C. Dirección del SHT40: 0x44.

### Sondas de temperatura DS18B20 (J8 y J9)
| Pin | Señal |
|---|---|
| 1 | +3,3 V |
| 2 | GND |
| 3 | Datos 1-Wire (GPIO23, con R20 de 4,7 k a 3,3 V) |

- **J8:** evaporador. **J9:** condensador. Los dos son **JST XH de 3 vías**.
- Comparten el mismo bus y cada sonda se distingue por su dirección única de 64 bits.

### Sensor de nivel ultrasónico A02YYUW (J10)
| Pin | Señal |
|---|---|
| 1 | +5 V |
| 2 | GND |
| 3 | TX del sensor → divisor R23 (10 k) / R24 (20 k) → GPIO5 |
| 4 | RX del sensor ← GPIO4 (selecciona el modo de salida) |

- Conector **JST XH de 4 vías**. UART a 9600 baudios.
- El divisor baja la salida de 5 V del sensor a unos 3,3 V para el ESP32.
- **Pendiente:** confirmar a qué nivel funciona la salida del sensor.

### Boya del depósito (J5)
| Pin | Señal |
|---|---|
| 1 | Contacto de la boya → R21 (1 k) → GPIO10 |
| 2 | GND |

- Conector **JST VH de 2 vías**, el original. Contacto seco.
- R22 (10 k) es la resistencia a 3,3 V y C11 (100 nF) filtra rebotes y ruido.

### Zumbador (BZ1)
- CUI CST-931RP-A: transductor magnético de 3 V, **no lleva oscilador**. Lo maneja
  **GPIO11** a través de R16, Q5 y R17, con R27 (22 Ω) en serie y D6 en paralelo con BZ1.
- GPIO11 tiene que dar **PWM a unos 2,7 kHz al 50 %**. Si se deja fijo en alto no suena y
  R27 se calienta.

### USB-C (J11)
- Para programar y depurar con el USB nativo del ESP32-C6 (GPIO12 y GPIO13).
- U2 (USBLC6-2SC6) protege contra descargas. R4 y R5 (5,1 k) en CC hacen que el cargador
  dé 5 V.

### Pulsadores
- **SW4 BOOT (GPIO9):** respaldo para la vinculación Zigbee con una pulsación larga y la tapa
  abierta. Nunca lo mantengas pulsado al dar corriente.
- **SW5 RESET (EN):** reinicia el ESP32. R1 (10 k) y C6 (1 µF) dan el retardo de arranque.

### Puntos de test (borde derecho, de arriba abajo)
| TP | Señal |
|---|---|
| TP1 | GND |
| TP2 | RX de la pantalla (J7.4) |
| TP3 | TX de la pantalla (J7.3) |
| TP4 | +5 V |
| TP5 | Orden de K1 (GPIO18) |
| TP6 | Orden de K2 (GPIO19) |
| TP7 | Orden de K3 (GPIO20) |
| TP8 | Bus 1-Wire (GPIO23) |
| TP9 | I2C SDA (GPIO6) |
| TP10 | I2C SCL (GPIO7) |
| TP11 | +3,3 V |
| TP12 | GND |
