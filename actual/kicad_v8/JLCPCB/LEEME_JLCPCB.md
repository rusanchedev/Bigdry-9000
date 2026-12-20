# BigDry v8: ficheros para JLCPCB

**Qué cambia respecto a la v7:** la boya corta el compresor por hardware.
- Piezas nuevas: Q6 (AO3400A), R28 (10 k) y C13 (100 nF), las tres SMD en la cara de **arriba**, entre J5 y el relé K1.
- R6 pasa de 100 Ω a 1 k.
- El resto de la placa es igual que la v7: mismas piezas, mismas posiciones y mismas pistas.

DRC (20 de diciembre de 2026): 0 infracciones, 0 sin conectar y 0 diferencias con el esquema.
Gerber regenerados ese mismo día tras sacar 4 vías de dentro de pads SMD (ver `LEEME_v8.md`):
no hace falta rellenar vías con resina.

## Placa desnuda

Sube `gerber_BigDry_v8.zip` en jlcpcb.com. Lleva los Gerber y los dos ficheros de taladros
(PTH y NPTH). Opciones:

- Capas: 2
- Medidas: 118 × 63 mm (las detecta solas)
- Grosor: 1,6 mm
- Cobre exterior: 1 oz
- Vías: taladro mínimo 0,3 mm, diámetro mínimo 0,5 mm (cumple lo estándar de dos capas)
- Acabado: HASL con plomo o sin plomo, o ENIG si lo prefieres
- El resto, por defecto

## Montaje completo (lo que vas a pedir)

Ficheros que se suben en el paso de montaje ("PCB Assembly"):

- `BOM_completo_JLC_BigDry_v8.csv`: lista de materiales en el formato de JLCPCB, con las
  75 piezas (54 SMD y 21 de inserción). Todas llevan su referencia LCSC.
- `CPL_completo_BigDry_v8.csv`: posición, cara y giro de esas 75 piezas.

Opciones del montaje:

- **Tipo:** "Standard" (el "Economic" solo monta SMD y en una cara).
- **Caras:** las dos ("Both sides"). Arriba van el ESP32 (U1), los pulsadores BOOT y RESET
  (SW4 y SW5), el USB-C (J11), el corte de la boya (Q6, R28 y C13) y todas las piezas de
  inserción; abajo, las otras 47 SMD.
- **Piezas de inserción:** JLCPCB las suelda a mano o por ola y cobra por punto de
  soldadura. Es lo que más encarece el montaje. Los relés, la fuente y los faston son piezas
  "Extended".

Las piezas nuevas y el nuevo valor de R6 son "Basic" y ya se usaban en la v7 (AO3400A C20917,
10 k C17414, 100 nF C49678 y 1 k C17513). El stock se comprobó el 18 de diciembre de 2026 para la v7; todo tenía
stock, aunque el zumbador (C6888765) solo tenía 93 unidades.

### Piezas que conviene saber

| Ref. | Pieza | LCSC | Nota |
|---|---|---|---|
| J1, J2, J3, J14 | Faston 6,35 mm TE 63849-1 | C86469 | Taladro de la huella cambiado a 1,5 mm redondo según el plano de TE |
| F1, F2 | Portafusibles TR5 Littelfuse 56000001009 | C142909 | **Solo el zócalo**: el fusible va aparte |
| K1 | Omron G2RL-1-E DC5 | C1524515 | |
| K2, K3 | Omron G5Q-14 DC5 | C397241 | |
| PS1 | Mean Well IRM-10-5 | C2857903 | |
| RV1 | Varistor 10D431K, 65 J | C317794 | Se cambia la C1527409 porque no tenía stock |
| CX1 | 100 nF X2 310 VAC, paso 15 mm (Kemet R46) | C183558 | |
| C1 | 470 µF 16 V, Ø 8 mm | C432444 | |
| BZ1 | CUI CST-931RP-A | C6888765 | Necesita PWM a ~2,7 kHz (ver LEEME_v7) |
| U7 | AP2112K-3.3TRG1 | C23380830 | Se cambia la C51118 porque no tenía stock |
| R27 | 22 Ω 1 % 1206 | C17958 | Basic |
| Q6 | AO3400A | C20917 | **Nuevo en la v8.** Cara de arriba |

### Los fusibles van aparte

JLCPCB suelda los portafusibles, pero no mete los fusibles. Pídelos a LCSC en el mismo
pedido (o cómpralos fuera) y ponlos a mano:

- F1: TR5 T4A 250 V, Littelfuse 37214000431, **C3162009** (solo 4 en stock).
- F2: TR5 T1A 250 V, Littelfuse 37211000431, **C3164349** (16 en stock).

Si se agotan, vale cualquier TR5 de acción lenta ("T") de la misma corriente y 250 V.

### Antes de pagar

1. **Revisa los giros en la vista previa 3D de JLCPCB**, pieza a pieza. KiCad y JLCPCB no
   siempre usan el mismo cero, sobre todo en diodos, SOT-23, el USB-C, los relés, los JST y la
   fuente. Si alguna sale girada, se corrige allí mismo con el botón de rotar. En los SOT-23
   (Q1, Q2, Q3, Q5 y Q6), la pata sola (drenador, pata 3) tiene que caer en el pad solo.
2. Comprueba que el pin 1 de los conectores JST, los relés y C1 (el polo negativo)
   coinciden con la serigrafía.
3. Revisa el stock: puede cambiar entre hoy y el día del pedido.

## Opción elegida (20 de diciembre de 2026): montar solo la cara de arriba

JLCPCB monta solo lo difícil, que está todo arriba: el ESP32 (U1), el USB-C (J11), los pulsadores
(SW4, SW5), Q6, R28 y C13. El resto se suelda a mano con piezas de LCSC.

- Ficheros: `BOM_cara_superior_JLC_BigDry_v8.csv` y `CPL_cara_superior_BigDry_v8.csv`.
- Opciones: **Economic**, cara **Top**, 2 placas montadas (el mínimo) de 5. Economic solo se
  puede elegir con acabado **HASL sin plomo**; con OSP aparece desactivado.
- Activar «Confirm Parts Placement» para que un técnico revise los giros antes de montar.
- Quedan para soldar a mano 68 piezas: 47 SMD de abajo (0805, SOD-123, SMA, SOT-23; las más
  delicadas son U2 SOT-23-6 y U7 SOT-23-5) y 21 de inserción.
- El zumbador BZ1 JLCPCB no lo monta en ningún caso (lo trata como «montaje mecánico»).
- Coste estimado (sin presupuesto cerrado): 85–110 € con piezas de LCSC, envíos e IVA.

Comprobación de stock (20 dic 2026): todas las piezas con stock; el zumbador C6888765 solo tenía
93 unidades y el fusible T4A C3162009 solo 4. Script: `scripts/jlc_stock.py`.

## Solo SMD (alternativa más barata)

- `BOM_SMD_JLC_BigDry_v8.csv` y `CPL_SMD_BigDry_v8.csv`: las 54 piezas SMD. Con esto te
  montan solo las SMD y tú sueldas las de inserción.
