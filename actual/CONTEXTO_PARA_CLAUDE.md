# BigDry 9000: contexto del proyecto (para seguir en local)

Lee esto antes de tocar nada. Resume lo hecho y decidido en la sesión en la nube.

## Qué es

Placa controladora de repuesto para el deshumidificador BigDry 9000.

- ESP32-C6-WROOM-1-N8.
- Relés: K1 Omron G2RL-1-E DC5 (**compresor**), K2 Omron G5Q-14 DC5 (encendido del
  ventilador) y K3 Omron G5Q-14 DC5 (velocidad del ventilador). Comprobado en el esquema y en
  las redes de la placa el 20 de diciembre de 2026. Detalle en «Cómo está construida la placa».
- Fuente Mean Well IRM-10-5 (PS1).
- Placa de 118 × 63 mm, 2 caras, 1,6 mm, cobre de 1 oz.
- 8 mm de aislamiento entre los 230 V y la baja tensión.

Diseño actual: `kicad_v7/` (KiCad 9/10). Abre `BigDry_ESP32C6.kicad_pro`.

## Cómo está construida la placa (v7)

Sacado del esquema y de las redes de `kicad_v7/BigDry_ESP32C6.kicad_pcb` (20 de diciembre de
2026). Lista completa de pines en `kicad_v7/PERIFERICOS_BigDry.md`.

### 230 V
- **Entrada:** J1 fase (ACL) y J2 neutro (ACN), faston de 6,3 mm.
  - F1 T4A en la fase: protege toda la placa, compresor incluido.
  - RV1 10D431K (varistor) y CX1 100 nF X2 entre fase y neutro.
- **Compresor (K1, G2RL-1-E, 16 A):**
  - Común (pata 11) = fase AC_L; NA (pata 14) = AC_COMP → J3 (COMP). Pata 12 (NC) sin usar.
  - Neutro del compresor: J14 (COM2), unido a AC_N.
- **Ventilador (K2 + K3, G5Q-14):**
  - K2 enciende: pata 2 = AC_L, pata 3 (NA) = K2_NO.
  - K3 elige la velocidad: común = K2_NO; NC → FAN_LOW (baja, sin activar); NA → FAN_HIGH (alta).
  - Camino: fase → K2 → K3 → baja o alta. Nunca reciben corriente las dos a la vez.
  - J4 (JST VH de 4): 1 = HF (alta), 2 = LF (baja), 3 vacío, 4 = COM (neutro AC_N).
  - El firmware abre K2 antes de mover K3, para que K3 no conmute con carga.
- **Fuente:** F2 T1A desde la fase → PS1 Mean Well IRM-10-5 (5 V, 2 A).
- Franja de aislamiento de 8 mm entre 230 V y baja tensión. Ninguna vía lleva 230 V.

### Mando de los relés (igual en los tres)
- Bobina por el lado bajo: +5V → bobina → red Kx_COIL → drenador del MOSFET AO3400A → GND.
- Diodo 1N4148W de rueda libre entre +5V y Kx_COIL.
- Puerta: GPIO → 100 Ω → puerta, con 10 k a masa (el relé queda abierto si el ESP32 no manda).

| Relé | Carga | GPIO | MOSFET | R puerta / R a masa | Diodo | Punto de test |
|---|---|---|---|---|---|---|
| K1 | Compresor | GPIO18 (RELAY_K1) | Q1 | R6 / R7 | D2 | TP5 |
| K2 | Encendido ventilador | GPIO19 (RELAY_K2) | Q2 | R8 / R9 | D3 | TP6 |
| K3 | Velocidad ventilador | GPIO20 (RELAY_K3) | Q3 | R10 / R11 | D4 | TP7 |

### Alimentación de baja tensión
- 5 V de PS1 → D1 (SS34) → U7 AP2112K-3.3 → 3,3 V para el ESP32 y los sensores.
- USB-C (J11) → D5 (SS14) → solo al regulador: **no** alimenta relés ni pantalla.
- Pantalla (J7): +5 V a través del fusible rearmable F3 de 1 A.

### Baja tensión
- **U1:** ESP32-C6-WROOM-1-N8 (8 MB). USB nativo en GPIO12/13 (J11, protegido con U2 USBLC6-2SC6).
- **J7, pantalla** (JST XH 4): 5 V, GND, TX = GPIO2 y RX = GPIO3, con 100 Ω en serie (R25, R26).
  La pantalla en uso es la Waveshare ESP32-S3-Touch-LCD-2.1.
- **J6, SHT40** (XH 4): I2C en GPIO6 (SDA) y GPIO7 (SCL), con 4,7 k a 3,3 V. Dirección 0x44.
- **J8 / J9, DS18B20** (XH 3): evaporador y condensador, mismo bus 1-Wire en GPIO23 (4,7 k).
- **J10, ultrasonidos A02YYUW** (XH 4): 5 V; TX del sensor → divisor 10 k/20 k → GPIO5; GPIO4 → RX.
- **J5, boya** (VH 2): contacto → R21 1 k → GPIO10 (red WATER), con R22 10 k a 3,3 V y C11 100 nF.
  Contacto seco a GND. **Hoy solo la lee el firmware.**
- **BZ1, zumbador** CST-931RP-A: +5V → BZ1 → R27 22 Ω → Q5, con D6. PWM a ~2,7 kHz y 50 % en GPIO11.
- **SW4 BOOT** (GPIO9) y **SW5 RESET** (EN, con R1 10 k y C6 1 µF).
- GPIO libres: 0, 1, 15, 16, 17, 21 y 22 (16 y 17 son la UART0 de programación).

### Boya medida (20 de diciembre de 2026)
Contacto **cerrado** con el depósito puesto y sin llenar; **abierto** con el depósito lleno y
también cuando se quita el depósito. El aparato original pita al llenarse y después se para.
El firmware ya hace lo mismo: estado «Depósito lleno», K1 y K2 abiertos y 3 pitidos.

### Corte de la boya por hardware (v8, dibujado en `kicad_v8`)
**Cambio respecto al diseño de abajo al dibujarlo:** la puerta de Q6 no va a WATER (esa red
solo pasa bajo el ESP32 y no hay sitio), sino a **WATER_RAW a través de R28 10 k, con C13
100 nF de la puerta a GND** (el mismo filtro que tiene GPIO10; protege la puerta de las
descargas que entren por el cable de la boya). Q6, R28 y C13 van en la **cara superior**,
entre J5 y Q1, y el drenador baja con una vía a la pista Q1_G que sale de Q1.1.
ERC: 0 errores. DRC: 0 infracciones, 0 sin conectar, 0 diferencias con el esquema.

Diseño original (sigue valiendo lo demás):
Redes de la v7 que intervienen: RELAY_K1 (GPIO18) → R6 100 Ω → **Q1_G** (R7 10 k a GND);
J5 pata 1 = **WATER_RAW** → R21 1 k → **WATER** (GPIO10, R22 10 k a 3,3 V, C11 100 nF).

Diseño elegido (20 de diciembre de 2026): la boya bloquea la puerta de Q1.
- **Añadir Q6** AO3400A (la misma pieza que Q1–Q3, básica en JLCPCB):
  puerta = WATER, fuente = GND, drenador = Q1_G.
- **R6 pasa de 100 Ω a 1 k**, para que Q6 pueda llevar Q1_G a masa sin forzar el GPIO18
  (3,3 mA como mucho).
- Funcionamiento:
  - Contacto cerrado (agua bien): WATER ≈ 0 V, Q6 abierto, K1 manda el firmware.
  - Contacto abierto (depósito lleno), cable suelto o boya desconectada: WATER = 3,3 V,
    Q6 conduce, Q1_G ≈ 0 V y K1 no puede cerrar, haga lo que haga el ESP32.
- Coincide con lo que ya supone el firmware (`BOYA_LLENO_NIVEL 1`: contacto abierto = lleno).
  GPIO10 sigue leyendo la misma red WATER, sin cambios.
- Por los cables de la boya solo pasa la corriente del pull-up (0,3 mA), no la de la bobina.
- Límite: si Q1 se queda en cortocircuito, este corte no actúa. Poner la boya en serie con
  la bobina sí lo cubriría, pero llevaría ~80 mA de 5 V por los cables de la boya y obligaría
  a separar el contacto de lectura. Se descartó por eso.

Pendiente:
- ~~Medir la boya~~: hecho, es como hace falta (cerrada = bien, abierta = lleno o sin
  depósito). Si algún día se cambia por una al revés, casi todas las boyas de varilla se invierten dando la vuelta al
  flotador. Si no se puede, hay que cambiar Q6 por un diodo BAT54 (ánodo en Q1_G, cátodo en
  **WATER_RAW**, no en WATER: los 3 mA por R21 subirían WATER a ~3 V) e invertir
  `BOYA_LLENO_NIVEL`. Esa variante no es a prueba de cable roto: un cable suelto deja
  funcionar el compresor.
- ~~Dibujarlo en KiCad~~: hecho el 20 de diciembre de 2026 (scripts `scripts/v8_boya_sch.py` y
  `scripts/v8_boya_pcb.py`, sobre copias de la v7). KiCad 10.0.8 está en
  `%LOCALAPPDATA%\Programs\KiCad\10.0` (`bin\kicad-cli.exe` y `bin\python.exe` con pcbnew).
- En una placa v7 ya fabricada se puede hacer a mano: R6 por 1 k y un SOT-23 al aire entre
  Q1_G, WATER y GND. Sin eso, la v7 solo tiene el corte por firmware.

## Estado (19 de diciembre de 2026)

- Placa ruteada entera. DRC con todas las severidades y comprobación contra el esquema:
  0 errores, 0 sin conectar, 0 diferencias.
- ERC: solo 4 avisos de `lib_symbol_mismatch` del 1N4148W (no importan).
- Ficheros de JLCPCB generados en `kicad_v7/JLCPCB/`:
  - Gerber y taladros.
  - Montaje completo: `BOM_completo_JLC_BigDry_v7.csv` y `CPL_completo_BigDry_v7.csv`, 72 piezas.
  - Solo SMD: `BOM_SMD_JLC_BigDry_v7.csv` y `CPL_BigDry_v7.csv`, 51 piezas.
  - `LEEME_JLCPCB.md` con las opciones del pedido.
- **Siguiente paso: hacer el pedido en JLCPCB.** El usuario quiere la placa completa montada
  por las dos caras ("Both Sides", tipo Standard). Él inicia sesión y paga.
- Antes de pagar, revisar los giros en la vista 3D de JLCPCB: relés, PS1, JST J4–J10,
  diodos, USB-C J11, C1 y la antena de U1.
- Los fusibles TR5 se piden aparte en LCSC: C3162009 (T4A) y C3164349 (T1A).
  JLCPCB solo suelda los portafusibles (C142909).

- **19 dic 2026 (local):** corregido el USB-C J11, que miraba hacia dentro. Ahora a 0° con la
  boca en el borde. Gerber, taladros y CPL regenerados; DRC limpio. Ver punto 20 de `LEEME_v7.md`.
  Los Gerber anteriores están en `historial/gerber_BigDry_v7_pre_usbfix.zip`: no usarlos.

## Estado (20 de diciembre de 2026): v8 lista para pedir

- `kicad_v8/` = v7 (con el arreglo del USB-C) + corte de la boya (Q6, R28 y C13; R6 = 1 k).
  Detalle en `kicad_v8/LEEME_v8.md`.
- ERC: 0 errores. DRC con todas las severidades, zonas rellenas y comprobación contra el
  esquema: 0 infracciones, 0 sin conectar, 0 diferencias.
- Ficheros de JLCPCB en `kicad_v8/JLCPCB/`: `gerber_BigDry_v8.zip`, `BOM_completo_JLC_BigDry_v8.csv` y
  `CPL_completo_BigDry_v8.csv` (75 piezas), solo SMD `BOM_SMD_JLC_BigDry_v8.csv` y
  `CPL_SMD_BigDry_v8.csv` (54), y `LEEME_JLCPCB.md`. Los Gerber se exportan como en la v7, sin
  restar la máscara a la serigrafía.
- Las 72 piezas de la v7 tienen la misma posición y el mismo giro en la v8 (comprobado).
- La v7 no se ha pedido. **Lo recomendado es pedir la v8.**

## Decisiones del usuario (no cambiar sin preguntar)

- CX1 se monta: 100 nF X2 (C183558, 310 VAC, paso 15 mm).
- Faston de neutro (ACN) en x ≈ 70 mm. En la original está a 68,3 mm; se deja así.
- Cobre de 1 oz.
- Vías de 0,5/0,3 mm en señales y 0,6/0,3 mm en alimentación. JLCPCB no fabrica taladros
  de 0,2 mm en dos capas.
- J9 (sonda del condensador): el conector se queda y la sonda es opcional.
- Agujeros de fijación de 3,0 mm según las medidas de la placa original.
- Zumbador BZ1 = CUI CST-931RP-A (magnético de 3 V, sin oscilador) con R27 de 22 Ω en
  serie (1206, C17958).
  - **Firmware:** PWM a ~2,7 kHz y 50 % en GPIO11. Nunca dejarlo encendido fijo.
- Faston: TE 63849-1 (C86469), taladro redondo de 1,5 mm. El óvalo anterior de 1,2 mm era
  demasiado estrecho para la patilla de 1,27 mm.
- U7: AP2112K-3.3TRG1 con LCSC C23380830 (la C51118 no tenía stock).
- RV1: 10D431K C317794 (la C1527409 no tenía stock).

## Herramientas y trucos

- `scripts/`: scripts de Python con el módulo `pcbnew` de KiCad. Se usaron en Linux con
  rutas absolutas del servidor, así que **revisa y ajusta las rutas antes de usarlos**.
  - `maze.py`: ruteador A* propio en dos capas.
    Uso: `maze.py placa.kicad_pcb red x1 y1 F|B x2 y2 F|B [ancho]`.
  - `gndpour.py`: plano de masa.
  - `hvcheck.py`: comprueba que las pistas de 230 V no cambian entre dos versiones.
  - `plotcu.py`: dibuja el cobre de una zona.
  - `jlc.py`: busca piezas y stock en el buscador de JLCPCB.
- La DRC solo aplica las reglas del proyecto si el `.kicad_pcb` está junto a su
  `.kicad_pro` y `.kicad_dru`.
- Clases de red: HV (1,5 mm de ancho y 1,5 mm de separación), HVF (1,0 / 1,5), Default
  (0,15 / 0,127) y PWR.
- En SWIG: no mezclar `FootprintLoad` y el manejo de la placa en el mismo proceso, porque
  rompe los tipos. Hazlo en dos pasos.

## Otras carpetas

- `historial/`: placas intermedias (v7_final2 a v7_final4; sin plano de masa: r19 y r20),
  el esquema de antes de R27 y el zip de la v6.
- `datasheets/`: planos de TE de los faston.
