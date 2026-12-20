# Waveshare ESP32-S3-Touch-LCD-2.1: pines y lo que falta

Fuente de todo lo de abajo: la wiki oficial
(https://www.waveshare.com/wiki/ESP32-S3-Touch-LCD-2.1), secciones «Internal Hardware
Connection» e «Interfaces». **No está contrastado con el código del demo ni con el
esquema.** El repositorio de GitHub solo trae un `.bin` de fábrica, sin código.

## Panel RGB (ST7701, solo RGB565)
| Señal | GPIO | | Señal | GPIO |
|---|---|---|---|---|
| PCLK | 41 | | G0…G5 | 14, 13, 12, 11, 10, 9 |
| DE | 40 | | R1…R5 | 46, 3, 8, 18, 17 (R0 no conectado) |
| VSYNC | 39 | | B1…B5 | 5, 45, 48, 47, 21 (B0 no conectado) |
| HSYNC | 38 | | | |

## Otros
| Función | Pin |
|---|---|
| Retroiluminación (LCD_BL) | GPIO6 (la wiki no dice si es PWM) |
| I2C compartido (táctil, IMU, RTC, expansor) | SCL = GPIO7, SDA = GPIO15 |
| Táctil CST820, interrupción | GPIO16 |
| Táctil CST820, reset | EXIO2 del TCA9554 |
| ST7701, SPI de 3 hilos | LCD_SDA = GPIO1, LCD_SCK = GPIO2, LCD_CS = EXIO3, LCD_RST = EXIO1 |
| Zumbador | EXIO8 |
| Batería (ADC) | GPIO4 |

La wiki da GPIO1 y GPIO2 también para la tarjeta TF (SD_CMD y SD_SCK). Habrá que mirar el
esquema para saber si es un error de la tabla.

## Cabecera de 12 pines (la que usará nuestro cable desde J7)
| Pin | Señal | Para nuestro cable |
|---|---|---|
| 1 | GND | GND de J7 |
| 2 | VBus / 5 V («USB power supply») | **+5 V de J7. Falta confirmar que es una entrada.** |
| 9 | TXD, GPIO43 | RX de la placa (J7 pin 4) |
| 10 | RXD, GPIO44 | TX de la placa (J7 pin 3) |

La UART de la cabecera de 4 pines (3V3, GND, TXD, RXD) solo funciona con el USB-UART
desconectado. Los pines 7 y 8 (SCL y SDA) no se pueden usar como GPIO.

Es una buena noticia para el cable: el 5 V y la UART están en el mismo conector, así que un
solo cable de J7 podría alimentar la pantalla y hablar con ella. **No lo des por bueno hasta
medirlo en la unidad real**, sobre todo que el pin 2 acepte alimentación externa.

## Lo que no está en ninguna fuente que haya podido leer
1. **Temporización del panel RGB** (frecuencia de píxel, anchos y porches de sincronismo).
2. **Secuencia de inicialización del ST7701** de este panel concreto. Sin ella el panel no
   muestra imagen o sale con colores mal. No se puede inventar.
3. Dirección I2C del táctil CST820 y qué driver usa el demo (la FAQ de la wiki solo lista las
   direcciones ocupadas: 0x15, 0x20, 0x51, 0x6B y 0x7E).
4. Modo de la PSRAM y búfer de pantalla.

Todo eso está en el **demo oficial**: `ESP32-S3-Touch-LCD-2.1-Demo.zip`, que enlaza la wiki y
está en `files.waveshare.com`. Pesa más de 10 MB. Hasta tenerlo, el firmware de la pantalla
puede avanzar en la parte de aplicación (interfaz y protocolo), no en el controlador del panel.
