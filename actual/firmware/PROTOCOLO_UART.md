# Protocolo UART placa (ESP32-C6) ↔ pantalla (ESP32-S3)

Enlace por el conector J7: **GPIO2 = TX de la placa**, **GPIO3 = RX de la placa**,
3,3 V, **115200 baudios, 8N1**. Las protecciones (compresor, boya, temperaturas) las
ejecuta **siempre la placa**. La pantalla solo pide cosas y muestra el estado.

## Trama

| Byte | Campo | Notas |
|---|---|---|
| 0 | `SOF` = `0x7E` | Inicio de trama |
| 1 | `LEN` | Longitud del campo de datos, 0 a 32 |
| 2 | `TYPE` | Tipo de mensaje |
| 3 … 3+LEN-1 | datos | Enteros de varios bytes en **big-endian** |
| 3+LEN, 4+LEN | `CRC16` | CRC-16/CCITT-FALSE (polinomio 0x1021, inicio 0xFFFF, sin reflejar, sin XOR final) calculado sobre `LEN`, `TYPE` y los datos. Big-endian |

- No hay relleno de bytes. El receptor no se fía de `0x7E` dentro de los datos: valida con
  `LEN` y CRC. Si el CRC falla, descarta ese `SOF` y busca el siguiente. Así se resincroniza
  tras ruido o un byte perdido.
- Valor de comprobación del CRC: `crc16("123456789") = 0x29B1`.

## Mensajes pantalla → placa

| TYPE | Nombre | Datos |
|---|---|---|
| `0x01` | `PING` | `seq` u8. La placa responde con un `STATE` inmediato |
| `0x02` | `SET` | `power` u8 (0/1), `target_rh` u8 (30 a 80 %), `fan` u8 (0 = baja, 1 = alta), `modo` u8 (0 = Auto, 1 = Ropa) |
| `0x03` | `PAIR_START` | sin datos. Pide iniciar la vinculación Zigbee |
| `0x04` | `TIME` | `semmin` u16 (minutos desde el lunes 00:00, 0 a 10079), `fuente` u8 (1 manual, 2 reloj RTC de la pantalla, 3 Zigbee). La pantalla lo manda cada 10 s y al cambiarla |
| `0x05` | `PROG_SET` | `idx` u8 (0 a 3), `on` u8, `dias` u8 (bit0 = lunes … bit6 = domingo), `ini` u16 y `fin` u16 (minutos desde las 00:00, 0 a 1440), `objetivo` u8 (30 a 80), `modo` u8, `fan` u8 (10 bytes). La placa lo guarda y contesta con `PROG` |
| `0x06` | `PROG_GET` | sin datos. La placa envía los 4 programas (`PROG`) |

## Mensajes placa → pantalla

| TYPE | Nombre | Datos |
|---|---|---|
| `0x81` | `STATE` | `state` u8, `power` u8, `target_rh` u8, `fan` u8, `faults` u8, `modo` u8, `nivel` u8, `rh_x10` u16, `temp_x10` i16, `wait_s` u16 (13 bytes). `nivel` es el depósito en 0 a 100 %, o **255 = sin dato** (sin sensor o sin lectura de menos de 5 s). `target_rh` y `fan` son los valores que **se aplican de verdad** (en modo Ropa, 35 y alta) |
| `0x83` | `PAIR_STATE` | `pair` u8: 0 inactivo, 1 vinculando, 2 vinculado, 3 fallo |
| `0x84` | `PROG` | mismo formato que `PROG_SET`: el programa tal como lo tiene guardado la placa |

La placa envía `STATE` cada 1 s y cuando cambia algo. Para la pantalla, **si no llega
ningún `STATE` en 3 s, la placa está caída**. Para la placa, **si no llega ningún mensaje
en 10 s, la pantalla está caída**: sigue con los últimos ajustes, no se apaga.

### `state`
`0` OFF · `1` IDLE (humedad alcanzada) · `2` WAIT_RESTART (espera de seguridad del
compresor, `wait_s` = segundos que faltan) · `3` COOLING · `4` DEFROST · `5` TANK_FULL ·
`6` FAULT

### `faults` (bits)
`0x01` sensor de humedad/temperatura sin lectura · `0x02` depósito lleno ·
`0x04` temperatura ambiente demasiado alta · `0x08` temperatura ambiente demasiado baja

## Reglas de la placa (parámetros por defecto)

- Arranque del compresor con humedad ≥ objetivo + 2 %, paro con humedad ≤ objetivo − 2 %.
- **Modo Ropa** (`modo` = 1): objetivo fijo de **35 %** y ventilador en **alta**, sea lo que sea que pida la pantalla. Es para secar la colada: el compresor trabaja hasta bajar de 33 % y vuelve a arrancar por encima de 37 %. Todas las protecciones siguen igual (depósito, sensor, temperatura, espera del compresor y desescarche).
- Parada mínima del compresor: **180 s** (también tras encender la placa). Marcha mínima: 60 s.
- Desescarche **por tiempo**: tras 45 min acumulados de compresor, paro de 10 min con el
  ventilador funcionando. No usa sonda.
- **Nivel de agua** (sensor A02YYUW en J10, solo informativo): se muestra en la pantalla y avisa cerca del 90 %. **No corta nada**: la protección real es la boya. Calibración provisional (300 mm vacío, 60 mm lleno): hay que medirla en el depósito real.
- Boya de depósito lleno (con 2 s de filtro): compresor y ventilador fuera. La boya además
  debe cortar el compresor por hardware (pendiente de decidir en la placa v8).
- Sin lectura del SHT40 durante 30 s: fallo y compresor fuera.
- Temperatura ambiente fuera de 5 a 40 °C: compresor fuera.
- Cambio de velocidad del ventilador: K2 se abre, K3 cambia 200 ms después y K2 se cierra
  otros 200 ms después. K3 nunca conmuta con carga.
- Tras parar el compresor por humedad alcanzada, el ventilador sigue 30 s.

## Hora y programación semanal

- La **placa no tiene reloj propio**: corre con el reloj interno desde la última `TIME` recibida. Tras un corte de luz no hay hora hasta que la pantalla (RTC PCF85063, o ajuste a mano) o Zigbee la den. **Sin hora la programación no actúa.**
- No se usa NTP ni internet para la hora (decisión: no exponer el aparato).
- 4 huecos de programa. Un hueco con `dias` = 0 está sin usar. Se guardan en la memoria de la placa (3 s después del último cambio).
- Semántica de «periodos»: dentro del periodo (de `ini` a `fin` en los días marcados; si `fin` ≤ `ini` cruza la medianoche) el aparato está **encendido** con el modo, objetivo y ventilador del programa; fuera, **apagado**. Solo actúa **cuando cambia el periodo**, así un cambio manual vale hasta el siguiente cambio. Tras un corte de luz, al recibir la hora aplica lo que toque.
- Las protecciones (boya, sensor, temperatura, esperas del compresor) mandan siempre sobre la programación.
- Código común: `comun/bigdry_prog.c` (referencia en Python: `referencia_python/programacion.py`).

## WiFi (configuración desde la pantalla)

| Tipo | Sentido | Datos |
|---|---|---|
| `0x07 WIFI_CFG` | pantalla → placa | sin datos. La placa abre 10 min el punto de acceso `BigDry-NNNN` con una clave aleatoria nueva. |
| `0x85 WIFI_STATE` | placa → pantalla | 15 bytes: `estado` u8 (0 sin configurar, 1 conectando, 2 conectado, 3 punto de acceso abierto, 4 fallo), `ip[4]`, `ap_n` u16 (número de `BigDry-NNNN`), `ap_clave[8]` ASCII (solo con el punto de acceso abierto; si no, ceros). Se envía cada 2 s y al recibir `WIFI_CFG`. |

Vectores: `wifi_cfg` = `7e00076de8`; `wifi_state(3, 192.168.4.1, 4821, "K7mQ2xRt")` = `7e0f8503c0a8040112d54b376d51327852746d13`.
La clave del punto de acceso no se escribe en el log: solo viaja por este cable hasta la pantalla.
