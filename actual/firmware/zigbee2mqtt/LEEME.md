# BigDry 9000 en Zigbee2MQTT

Para el Zigbee2MQTT de casa: versión 2.6.2, zigbee-herdsman-converters 25.35.1, adaptador
SMLIGHT con Z-Stack (comprobado el 20 de diciembre de 2026).

| Fichero | Qué es |
|---|---|
| `bigdry9000.mjs` | Convertidor externo: dice a Zigbee2MQTT qué datos y mandos tiene el BigDry |
| `bigdry9000.png` | Imagen del aparato (512 × 512) para el panel |
| `bigdry9000.svg` | La misma imagen en vectorial, por si se quiere retocar |

## Qué se verá en Zigbee2MQTT (y en Home Assistant)

| Nombre | Tipo | Se puede cambiar |
|---|---|---|
| Encendido (`state`) | interruptor | sí |
| Humedad objetivo | número 30–80 % | sí |
| Temperatura y humedad | sensores | no |
| Estado | apagado, humedad alcanzada, espera de seguridad, deshumidificando, desescarche, depósito lleno, fallo | no |
| Depósito lleno | sí/no | no |
| Modo | auto / ropa | sí |
| Ventilador | baja / alta | sí |
| Nivel del depósito | % (255 = sin sensor de ultrasonidos) | no |
| Espera del compresor, Fallos (código) | diagnóstico | no |

Las protecciones (boya, sensor, espera de 3 min del compresor) las impone siempre la placa:
desde Zigbee no se pueden saltar.

## Instalar el convertidor (una vez)

Opción A, desde el panel de Zigbee2MQTT: *Ajustes → Consola de desarrollo → External converters*,
crear uno llamado `bigdry9000.mjs` y pegar el contenido del fichero.

Opción B, a mano: copiar `bigdry9000.mjs` en la carpeta `external_converters/` que está junto a
`configuration.yaml` de Zigbee2MQTT (crearla si no existe) y reiniciar Zigbee2MQTT.

En el registro de Zigbee2MQTT debe salir que ha cargado el convertidor, sin errores.

## Poner la imagen

1. Copiar `bigdry9000.png` en la carpeta `device_icons/` junto a `configuration.yaml`
   (crearla si no existe).
2. Cuando el aparato ya esté vinculado: en el panel, abrir el dispositivo → *Ajustes* →
   campo **icon** = `device_icons/bigdry9000.png`. También vale una dirección web a una imagen.

**Con la foto del aparato real**, en vez del dibujo: en el campo **icon** poner directamente la
dirección de una foto en internet, por ejemplo esta de una tienda (800 × 800):

```
https://www.lacasadeloutlet.es/wp-content/uploads/2023/10/deshumidificador-cecotec-bigdry-9000-professional-connected-blanco.jpg
```

Así no hay que copiar la foto, que no es nuestra (por eso no está en este repositorio). Si la
tienda la quita, el panel vuelve a mostrar el icono genérico: se cambia por otra dirección o por
`device_icons/bigdry9000.png`. Con una foto propia, basta con guardarla como
`device_icons/bigdry9000.png`.

## Vincular el aparato

1. En Zigbee2MQTT, pulsar *Permitir unirse* (Permit join).
2. En la pantalla del BigDry: Ajustes → *Vincular Zigbee*. La pantalla pasa a «vinculando»
   y luego a «vinculado».
3. En Zigbee2MQTT debe salir como **BigDry 9000** (fabricante BigDry, modelo BigDry9000) y no
   como «no soportado». Si sale como no soportado, el convertidor no está cargado.

## Datos técnicos (deben coincidir con `placa_c6/main/zigbee_ha.c`)

Endpoint 1. Clusters estándar: Basic (fabricante, modelo, versión y fecha del firmware),
Identify, On/Off, Analog Output (humedad objetivo), Temperature, Relative Humidity.

Cluster propio **0xFD42**, sin código de fabricante:

| Atributo | ID | Tipo | Acceso |
|---|---|---|---|
| estado | 0x0000 | enum8 (0–6) | lectura, informe |
| fallos | 0x0001 | map8 (1 sensor, 2 depósito, 4 calor, 8 frío) | lectura, informe |
| modo | 0x0002 | enum8 (0 auto, 1 ropa) | lectura, escritura, informe |
| ventilador | 0x0003 | enum8 (0 baja, 1 alta) | lectura, escritura, informe |
| nivel | 0x0004 | uint8 (%; 255 = sin dato) | lectura, informe |
| espera | 0x0005 | uint16 (s) | lectura, informe |
| lleno | 0x0006 | bool | lectura, informe |

## Qué está comprobado y qué no

- Comprobado: el firmware compila; la sintaxis del convertidor es válida; los nombres y
  opciones de las funciones se han sacado del código de zigbee-herdsman-converters 25.35.1.
- Sin comprobar hasta tener la placa: que se vincule, que lleguen los informes y que las
  órdenes (modo, ventilador, objetivo) lleguen a la placa.
