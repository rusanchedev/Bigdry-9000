# Firmware de la pantalla (Waveshare ESP32-S3-Touch-LCD-2.1, redonda 480×480)

Proyecto ESP-IDF 5.5 con LVGL 8.4 en `firmware/`. **No se ha podido probar en la pantalla real.**
Solo se ha comprobado que compila (binario 1,0 MB, 66 % libre en la partición OTA).

## Qué hay
| Fichero | Para qué |
|---|---|
| `firmware/main/hw_pantalla.c` | I2C, expansor TCA9554, panel ST7701 (SPI 3 hilos + RGB), táctil CST820, retroiluminación |
| `firmware/main/st7701_init.h` | Secuencia de inicio del panel, generada a partir del demo oficial de Waveshare |
| `firmware/main/enlace.c` | UART con la placa (115200, GPIO43 TX / GPIO44 RX), usa `../comun/bigdry_proto` |
| `firmware/main/ui.c` | Toda la interfaz: Aro, Vaso, desescarche, reposo, ajustes, hora, brillo, programación, bloqueo |
| `firmware/main/logo_piezas.c` | El logo cortado en el chip (12 fotogramas de giro) y las 12 letras. Generado por `scripts/piezas.py` |
| `firmware/main/montserrat.ttf` | Fuente (licencia libre OFL, la del propio LVGL) para tener acentos y «ñ» |
| `prototipo_interfaz.html` | El diseño interactivo que se aprobó, con la animación del logo |
| `PINES_WAVESHARE_2_1.md` | Pines de la pantalla |

## Comportamiento (traslado del prototipo; el HTML es la referencia visual)
- **Estilos** (Ajustes → Estilo): **Aro** y **Vaso de agua**. En el vaso el agua sube con el nivel del depósito
  (azul <70 %, ámbar ≥70 %, rojo ≥90 %), el aro se arrastra igual y una línea dice «Objetivo N % · Depósito N %».
- **Modo Día / Noche** (Ajustes → Modo): Noche usa grises y baja el brillo. **Apagado** = toda la interfaz en gris y «Apagado».
- **Brillo** (Ajustes → Brillo, 10–100 % de 5 en 5). Estilo, modo y brillo se guardan en la pantalla.
- **Ropa:** aro fijo en 35 % (pomo oscuro), ventilador en ALTA.
- **Desescarche:** pantalla solo con el cubito de hielo 3D derritiéndose y la palabra «Desescarche». Un toque enseña
  la pantalla normal 15 s.
- **Reposo:** solo si el aparato está **apagado**: a los 15 s sin tocar, logo animado + hora + día + aviso de programación;
  a los 5 min se apaga la retroiluminación. Un toque despierta (el primer toque no pulsa nada). Con el aparato
  encendido la pantalla no se apaga. Los menús vuelven solos a la principal a los 15 s sin tocar.
  Depósito lleno o fallo despiertan la pantalla una vez.
- **Hora:** a mano (Ajustes → Hora, con día de la semana) y se guarda en el reloj PCF85063 de la pantalla; se manda a
  la placa cada 10 s. Sin pila de reloj se pierde al cortarse la luz y vuelve «--:--» hasta ponerla otra vez.
  **No se usa internet.** La hora por Zigbee queda para cuando exista el firmware Zigbee.
- **Programación semanal:** hasta 4 programas (días, de/hasta en pasos de 30 min, Auto/Ropa, ventilador, objetivo).
  Se guardan en la **placa** (funciona sin pantalla). Aviso «Programado · apaga a las 22:00» en la principal y el reposo.
- **Bloqueo infantil:** Ajustes → Bloquear pantalla; se quita manteniendo pulsado 5 s (pantalla oscura con aro verde de cuenta atrás).
- **Sin conexión:** si no llega ningún `STATE` en 3 s dice «Sin conexión con la placa».
- La pantalla guarda su orden y la reenvía cada 5 s; al arrancar adopta lo que tenga la placa.

## Diferencias con el prototipo
- La banda de luz del logo es **vertical**, no inclinada; el chip gira con 12 fotogramas ya calculados.
- Hay una sola fuente (Montserrat normal): no hay negritas ni contorno de texto sobre el agua.
- El icono de ajustes es el símbolo de engranaje de LVGL; los iconos «+ − ▲ ▼ ✓ ×» son símbolos de LVGL.
- No está la pantalla «Hora por Zigbee» (aún no hay Zigbee).

## Qué falta comprobar en la pantalla real
1. Que arranca y muestra imagen (la temporización y la secuencia vienen del demo de Waveshare).
2. Que el táctil responde bien y no hay imagen desplazada con el búfer en PSRAM.
3. Que la animación del logo va fluida (puede que haya que simplificar la banda de luz).
4. Que el pin de 5 V de la cabecera de 12 pines acepta alimentación externa, antes de conectar el cable de J7.
5. Que el uso de GPIO43/44 no choca con la consola: se ha movido la consola a USB-Serial-JTAG.
6. Que el cubito 3D y las olas del vaso van fluidos (se dibujan en lienzos por software; si van a tirones, bajar la frecuencia en `anim_paso`).
7. Los iconos del ventilador (lienzo) y que el texto cabe en todas las pantallas con la fuente real.
8. La cabecera «RTC Battery» de la pantalla: tipo de conector y polaridad (pila recargable ML621/ML1220, **no** CR2032).

## Compilar
```powershell
$env:PATH="$env:LOCALAPPDATA\Programs\Python\Python314;$env:PATH"
$env:IDF_TOOLS_PATH='C:\esp\.espressif'
. C:\esp\esp-idf\export.ps1
cd pantalla_s3\firmware
idf.py build
```
La primera vez descarga LVGL 8.4 del registro de componentes de Espressif.

## Cambios recientes en la pantalla principal

- La hora y el día ya no salen en la pantalla principal; solo en reposo (apagado).
- Fila de iconos centrada bajo el borde del aro: calendario (hay programas activos), WiFi, Zigbee y Bluetooth. Solo se dibujan los que están activos; sin conexión no sale nada. (Bluetooth aún no tiene función.) En el estilo «Vaso de agua» la fila sube para no pisar el texto de estado.
- Tocar el calendario abre el resumen de la programación a pantalla completa (estado ahora, próximo cambio y programas activos); se cierra tocando o a los 15 s.
- Ajustes → WiFi: estado, dirección IP, y botón «Configurar» que pide a la placa abrir la red `BigDry-NNNN` (la clave aleatoria se muestra en esa pantalla).
- El icono de Zigbee es el de Simple Icons (CC0); la marca Zigbee pertenece a la Connectivity Standards Alliance y aquí solo indica el estado de la conexión.
