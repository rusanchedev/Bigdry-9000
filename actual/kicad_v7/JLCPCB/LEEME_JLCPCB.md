# BigDry v7: ficheros para JLCPCB

## Placa desnuda

Sube `gerber_BigDry_v7.zip` en jlcpcb.com. Lleva los Gerber y los dos ficheros de taladros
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

- `BOM_completo_JLC_BigDry_v7.csv`: lista de materiales en el formato de JLCPCB, con las
  72 piezas (51 SMD y 21 de inserción). Todas llevan su referencia LCSC.
- `CPL_completo_BigDry_v7.csv`: posición, cara y giro de esas 72 piezas.

Opciones del montaje:

- **Tipo:** "Standard" (el "Economic" solo monta SMD y en una cara).
- **Caras:** las dos ("Both sides"). Arriba van el ESP32 (U1), los pulsadores BOOT y RESET
  (SW4 y SW5), el USB-C (J11) y todas las piezas de inserción; abajo, las otras 47 SMD.
- **Piezas de inserción:** JLCPCB las suelda a mano o por ola y cobra por punto de
  soldadura. Es lo que más encarece el montaje. Los relés, la fuente y los faston son piezas
  "Extended".

Stock comprobado en la web de JLCPCB el 18 de diciembre de 2026. Todo tenía stock, aunque el
zumbador (C6888765) solo tenía 93 unidades.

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

### Los fusibles van aparte

JLCPCB suelda los portafusibles, pero no mete los fusibles. Pídelos a LCSC en el mismo
pedido (o cómpralos fuera) y ponlos a mano:

- F1: TR5 T4A 250 V, Littelfuse 37214000431, **C3162009** (solo 4 en stock).
- F2: TR5 T1A 250 V, Littelfuse 37211000431, **C3164349** (16 en stock).

Si se agotan, vale cualquier TR5 de acción lenta ("T") de la misma corriente y 250 V.

### Antes de pagar

1. **Revisa los giros en la vista previa 3D de JLCPCB**, pieza a pieza. KiCad y JLCPCB no
   siempre usan el mismo cero, sobre todo en diodos, SOT-23, el USB-C, los relés, los JST y la
   fuente. Si alguna sale girada, se corrige allí mismo con el botón de rotar.
2. Comprueba que el pin 1 de los conectores JST, los relés y C1 (el polo negativo)
   coinciden con la serigrafía.
3. Revisa el stock: puede cambiar entre hoy y el día del pedido.

## Solo SMD (alternativa más barata)

- `BOM_SMD_JLC_BigDry_v7.csv` y `CPL_BigDry_v7.csv`: las 51 piezas SMD. Con esto te
  montan solo las SMD y tú sueldas las de inserción.
