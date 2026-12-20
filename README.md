# BigDry 9000: placa de control de recambio

Placa de control nueva para un deshumidificador Cecotec BigDry 9000 Professional cuya placa
original se estropeó. Sustituye la placa y el panel originales por:

- **Placa principal** con ESP32-C6 (KiCad): relés del compresor y del ventilador (dos
  velocidades), fuente de 230 V a 5 V, sensores de temperatura y humedad, boya del depósito,
  zumbador, WiFi y Zigbee.
- **Pantalla táctil redonda** Waveshare ESP32-S3-Touch-LCD-2.1 (LVGL), unida a la placa por UART.

Proyecto personal de reparación, no relacionado con el fabricante del aparato.

> ⚠️ La placa trabaja con 230 V. Montarla y probarla solo con conocimientos de electricidad y
> con el aparato desenchufado mientras se manipula.

## Carpetas

| Carpeta | Qué hay |
|---|---|
| `actual/kicad_v8/` | **Placa actual (v8)**: esquema, circuito impreso y ficheros para JLCPCB. La boya corta el compresor por hardware. Ver `LEEME_v8.md` |
| `actual/kicad_v7/` | Versión anterior (v7), con su documentación y pruebas |
| `actual/firmware/` | Firmware de la placa (`placa_c6`) y de la pantalla (`pantalla_s3`), código común en C, pruebas en C y modelo de referencia en Python. Ver `LEEME.md` |
| `actual/firmware/zigbee2mqtt/` | Convertidor externo, imagen e instrucciones para Zigbee2MQTT |
| `actual/scripts/` | Scripts de KiCad (pcbnew) usados para generar y comprobar la placa |
| `actual/historial/` | Versiones anteriores de la placa |
| `actual/CONTEXTO_PARA_CLAUDE.md` | Resumen técnico de cómo está construida la placa y de las decisiones tomadas |

## Estado (20 de diciembre de 2026)

- Placa v8: ERC sin errores; DRC sin infracciones, sin pads sin conectar y sin diferencias con
  el esquema. Sin fabricar todavía.
- Firmware de la placa y de la pantalla: compilan sin avisos (ESP-IDF 5.5.7). Pruebas en C y en
  Python, todas correctas. Sin probar todavía en el hardware real.

## Compilar

Firmware: ESP-IDF 5.5.7 (`idf.py build` en `actual/firmware/placa_c6` y en
`actual/firmware/pantalla_s3/firmware`). Las dependencias (`managed_components`) las descarga
ESP-IDF al compilar.
