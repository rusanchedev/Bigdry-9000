# Firmware BigDry 9000

| Carpeta | Qué es | Estado |
|---|---|---|
| `PROTOCOLO_UART.md` | Tramas y reglas entre placa y pantalla | Escrito |
| `referencia_python/` | Protocolo, lógica de control y simulador (placa + pantalla + habitación + cable con ruido) | **tests de Python pasan** (incluye programación) (control, protocolo, zumbador, modo Ropa, nivel de agua y DS18B20) |
| `comun/` | El mismo protocolo y la misma lógica en C, para los dos ESP | Compilado y probado en PC (zig cc) |
| `test_c/` | Pruebas en C con los mismos vectores que Python | **Todas pasan** (20 dic 2026, gcc en WSL con `-fsanitize=undefined,address`), incluida la vuelta del reloj. En Windows compilan con `zig cc`, pero el control de aplicaciones bloquea el `.exe` |
| `placa_c6/` | Proyecto ESP-IDF de la placa | **Compila** para ESP32-C6 (ESP-IDF 5.5.7). Sin probar en hardware. Con SHT40, zumbador, sondas DS18B20 y **memoria de ajustes** (retoma sola tras un corte de luz; el compresor espera 3 min), **hora y programación semanal** (4 programas guardados), WiFi + web + MQTT, Zigbee (esqueleto) y **OTA por la web local**. Sin probar en placa |
| `pantalla_s3/` | Pantalla redonda Waveshare | Prototipo HTML (referencia visual). **Firmware ESP-IDF + LVGL compila** (ESP32-S3, 1 MB) con todo el diseño: Aro y Vaso, día/noche, cubito de desescarche, reloj, programación, brillo y bloqueo. Sin probar en la pantalla real |

## Seguridad del firmware de la placa (20 de diciembre de 2026)
- **Vigilante (task watchdog):** si el bucle de control deja de pasar 5 s, la placa se reinicia. Al reiniciar, los pines de los relés quedan sin mandar y R7, R9 y R11 (10 k a masa) los abren: el compresor no se queda encendido por un cuelgue.
- **Reloj de 24,8 días:** los tiempos son ms en `int32`, que da la vuelta a los 24,8 días. Todo el código común y la placa se compilan con `-fwrapv`, las cuentas son diferencias y las marcas antiguas se saturan. Antes, al cumplirse ese tiempo el ventilador se quedaba encendido y un fallo de sensor podía borrarse solo. Prueba en `test_c` (`test_vuelta_reloj`).
- **Zigbee → pantalla:** la placa manda `PAIR_STATE` cada 2 s (antes solo al pulsar «Vincular», y la pantalla se quedaba en «vinculando»).

## Placa v8: la boya corta el compresor por hardware
En la v7 solo corta el firmware: si el ESP32 se cuelga, no hay corte. La v8 (`../kicad_v8`) añade Q6, R28 y C13:
con la boya abierta, Q6 lleva a masa la puerta de Q1. R6 pasa a 1 k. La boya ya está medida
(cerrada = bien; abierta = lleno o sin depósito) y coincide con `BOYA_LLENO_NIVEL 1`: el firmware no cambia.
Detalle en `../kicad_v8/LEEME_v8.md`.

## Ejecutar las pruebas de Python
```powershell
cd referencia_python   # luego: -m unittest discover (todas las pruebas)
& "$env:LOCALAPPDATA\Programs\Python\Python314\python.exe" -m unittest -v
```
(El `python` del PATH es solo el acceso directo de la Microsoft Store.)

## Ejecutar las pruebas de C
En Windows, `test_c\ejecutar_tests.ps1` (usa gcc, clang o zig). Si Windows bloquea el `.exe`, en WSL:
```powershell
wsl -e sh -c "cd test_c && gcc -std=c11 -Wall -Wextra -Werror -O2 -fwrapv -fsanitize=undefined,address -o /tmp/bd_test test_main.c ../comun/bigdry_proto.c ../comun/bigdry_control.c ../comun/bigdry_sht40.c ../comun/bigdry_zumbador.c ../comun/bigdry_nivel.c ../comun/bigdry_prog.c && /tmp/bd_test"
```
Si las dos versiones coinciden con los vectores, el C y el Python hacen lo mismo.

## Qué cubre la simulación y qué no
Cubre: tramas y CRC, resincronización con ruido, espera de seguridad del compresor,
histéresis, boya con filtro, fallo de sensor, rangos de temperatura, desescarche por tiempo,
secuencia K2/K3 del ventilador y pantalla desconectada.
No cubre: relés, 230 V, Zigbee, OTA, pantalla y táctil reales, tiempos reales del SHT40.

## Compilar la placa (ESP-IDF 5.5.7 instalado en C:\esp)
```powershell
$env:PATH="$env:LOCALAPPDATA\Programs\Python\Python314;$env:PATH"
$env:IDF_TOOLS_PATH='C:\esp\.espressif'
. C:\esp\esp-idf\export.ps1
cd placa_c6
idf.py build
```

## WiFi, web y MQTT en la placa (compilado, sin probar en hardware)

- `placa_c6/main/red.c`: WiFi estación + punto de acceso temporal para configurar. Ajustes en NVS (`bigdry_red`): WiFi de casa, contraseña de la web, MQTT.
- `web.c`: página local (HTTP, usuario `admin` + la contraseña que se pone al configurar; 5 fallos = bloqueo de 60 s). Solo cambia encendido, objetivo (30–80), modo y ventilador; las protecciones siguen siendo del control. Sin HTTPS: solo para la red de casa, sin abrir puertos ni UPnP; acceso remoto solo por VPN/Home Assistant.
- `mqtt_ha.c`: MQTT con descubrimiento de Home Assistant (deshumidificador, temperatura, depósito, estado, ventilador). Solo se activa si hay servidor configurado. Credenciales MQTT en NVS sin cifrar (la placa no usa flash encryption).
- Flujo: primera vez (o Ajustes → WiFi → Configurar en la pantalla) → red `BigDry-NNNN` con clave aleatoria que se ve en la pantalla → el móvil abre `192.168.4.1` → pone WiFi, contraseña de administrador (≥ 8) y, si quiere, MQTT → la placa se reinicia y se une a la red.
- Particiones: 8 MB, dos ranuras OTA de 3 MB (`partitions.csv`).
- **OTA por la web local** (`web.c`, página `/actualizar`, con usuario y contraseña): se elige `build/bigdry_placa.bin` y la placa lo graba en la ranura libre. Solo acepta firmware de la placa (comprueba el nombre del proyecto, así no se puede grabar por error el de la pantalla). Al terminar se reinicia; los relés se abren y el compresor vuelve a esperar 3 min. **Vuelta atrás automática:** la versión nueva se da por buena tras 60 s funcionando; si se cuelga o reinicia antes, el cargador vuelve a la anterior (`CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE`). La primera grabación y cualquier cambio del cargador van por USB (decidido: la primera carga se hará por USB).
- **Primera carga por USB:** sin 230 V conectados, cable USB-C del PC a J11 de la placa (USB nativo del ESP32-C6, alimenta solo la lógica, no los relés). Con ESP-IDF activado, en `placa_c6`: `idf.py -p COMx flash monitor` (el puerto sale en el Administrador de dispositivos). Si no entra en modo de carga: mantener BOOT (SW4), pulsar y soltar RESET (SW5) y soltar BOOT. La pantalla se carga igual, por su propio USB-C, desde `pantalla_s3/firmware`.
- Bluetooth: sin función todavía (su icono solo saldría conectado). Zigbee real: sin empezar.
- Deseado (pendiente): actualizar el firmware de la placa por Bluetooth LE (el móvil envía el binario por trozos y la placa lo escribe en la ranura OTA libre; las dos ranuras de 3 MB ya están preparadas), además del OTA por WiFi. El Bluetooth serviría también para dar de alta el WiFi y como respaldo si el WiFi falla.
- La web solo acepta conexiones de la misma subred que la placa (comprobación al abrir el socket en `web.c`); con el router en otra subred o VLAN no se podrá entrar.

## Zigbee en la placa (esqueleto compilado, sin probar)

- Descargado con el gestor de componentes: `espressif/esp-zigbee-lib` 2.1.1 (Apache-2.0, ≈205 MB en `placa_c6/managed_components`, solo se enlaza la del C6). Ajustes en `sdkconfig.defaults`: `ZB_ENABLED`, `ZB_ZED` (dispositivo final alimentado), radio nativa.
- `placa_c6/main/zigbee_ha.c`: arranca la pila, estado de red (sin red / vinculando / vinculado / fallo) y «Vincular Zigbee» de la pantalla → búsqueda de red abierta (steering). El estado vuelve a la pantalla por `PAIR_STATE`.
- Dispositivo (endpoint 1, perfil HA, tipo «On/Off output»): Basic, Identify, **On/Off** (encendido), **Analog Output** (humedad objetivo en %, limitada a 30–80), **Temperature Measurement** y **Relative Humidity Measurement**. Las órdenes de Home Assistant pasan por `app_orden()` como las de la web y MQTT (las protecciones no se pueden saltar). Cada 5 s se copia el estado de la placa a los atributos.
- Basic lleva fabricante «BigDry» y modelo «BigDry9000» (20 dic 2026), para que el coordinador no lo muestre como desconocido.
- Se queda como **dispositivo final** (no router): en el ESP32-C6 la radio la comparten WiFi y Zigbee, y un router tendría que escuchar sin parar.
- Coordinador del usuario: adaptador de red SMLIGHT (serie SLZB) con **Zigbee2MQTT 2.6.2**.
- Cluster propio **0xFD42** (estado, fallos, modo, ventilador, nivel, espera del compresor, depósito lleno) y versión y fecha del firmware en Basic. Convertidor externo, imagen e instrucciones en `zigbee2mqtt/`.
- **Falta / sin comprobar**: probarlo con un coordinador real (ZHA o Zigbee2MQTT; puede que haya que añadir informes de atributos o un convertidor externo para que se vea como deshumidificador); modo Ropa y ventilador por Zigbee; la **hora desde el coordinador** (cluster Time cliente) y su pantalla «Hora por Zigbee»; comprobar que WiFi y Zigbee conviven en el mismo chip (no confirmado).
- La API del SDK 2.x es nueva (`ezb_*`, con una capa de compatibilidad `esp_zb_*` incompleta); no hay ejemplos en el paquete.

## Gráficas en Home Assistant

Por MQTT la placa publica sensores con `state_class: measurement` (humedad, temperatura, depósito): Home Assistant dibuja su historial sin configurar nada. En la pantalla y en la web de la placa no hay gráficas.
