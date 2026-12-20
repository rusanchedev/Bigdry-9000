# BigDry 9000, placa v8

La v8 es la v7 (ver `LEEME_v7.md` y `PRUEBAS_BigDry_v7.md`) con un único cambio: **la boya
corta el compresor por hardware**, sin depender del ESP32.

## El cambio

| Pieza | Valor | Dónde | Conexión |
|---|---|---|---|
| Q6 | AO3400A (SOT-23) | Cara de arriba, entre J5 y K1 | Puerta = Q6_G, drenador = Q1_G, fuente = GND |
| R28 | 10 k (0805) | Cara de arriba | WATER_RAW (J5 pata 1) → Q6_G |
| C13 | 100 nF (0805) | Cara de arriba | Q6_G → GND |
| R6 | **1 k** (antes 100 Ω) | La misma de la v7 | GPIO18 → Q1_G |

Funcionamiento:
- La boya está **cerrada** con el depósito puesto y sin llenar (medido el 20 de diciembre de
  2026). WATER_RAW está a 0 V, Q6 queda abierto y el firmware manda en K1.
- La boya se **abre** con el depósito lleno, sin depósito o con el cable suelto. WATER_RAW
  sube a 3,3 V (a través de R22 y R21), Q6 conduce y lleva Q1_G a masa: **K1 (el compresor)
  no puede cerrar**, haga lo que haga el ESP32.
- R6 sube a 1 k para que Q6 pueda llevar la puerta a masa sin forzar GPIO18 (3,3 mA como mucho).
- R28 y C13 filtran y protegen la puerta de Q6 frente a las descargas que entren por el cable
  de la boya.
- El firmware sigue leyendo la boya por GPIO10 como en la v7 (`BOYA_LLENO_NIVEL 1`): pita
  3 veces, pasa a «Depósito lleno» y para el compresor y el ventilador.

Límite: si Q1 se avería en cortocircuito, este corte no actúa.

## Vías fuera de los pads (20 de diciembre de 2026)

PCBWay avisó de 4 vías dentro de pads SMD (heredadas de la v7): U2.1 y U2.6 (USB_DN), R6.1
(RELAY_K1) y R8.1 (RELAY_K2). En un pad, el estaño se cuela por la vía y la soldadura puede quedar
floja. Se sacaron de 0,7 a 1,4 mm fuera del pad con un tramo corto de pista en las dos caras
(`scripts/v8_sacar_vias.py`; comprobación con `scripts/vias_en_pads.py`). Las piezas no se han
movido: BOM y CPL siguen valiendo. Copia anterior en `historial/v8_antes_vias_en_pad.kicad_pcb`.
La v7 sigue teniendo esas 4 vías en pad.

## Comprobaciones

- ERC: 0 errores (solo los 4 avisos de siempre del símbolo 1N4148W).
- DRC con todas las severidades, zonas rellenas y comparación con el esquema: 0 infracciones,
  0 sin conectar y 0 diferencias.
- Generado con `scripts/v8_boya_sch.py` y `scripts/v8_boya_pcb.py` sobre copias de la v7;
  BOM y CPL con `scripts/v8_jlc.py`.

## Prueba en la placa (antes de conectar el compresor)

Sin 230 V en J3, con la placa alimentada:
1. Boya cerrada (o J5 puenteado): poner el aparato a deshumidificar. Tras la espera de 3 min,
   K1 debe cerrar (se oye el clic y en TP5 hay 3,3 V).
2. Abrir la boya (soltar el puente de J5): K1 debe abrir **al momento**, antes de que el firmware
   reaccione (el firmware tarda 2 s). Medir la puerta de Q1 (pad 1 de Q1, o la vía junto a él):
   0 V aunque TP5 siga a 3,3 V durante esos 2 s.
3. Pasados 2 s: 3 pitidos y la pantalla muestra «Depósito lleno».
