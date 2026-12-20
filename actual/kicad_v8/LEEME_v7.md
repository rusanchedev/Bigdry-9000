# BigDry 9000: controlador ESP32-C6, versión 7

Proyecto de KiCad 10. Placa de 118 × 63 mm a dos caras. Ábrelo con `BigDry_ESP32C6.kicad_pro`.

## Estado

- Placa **ruteada entera**. Revisión de KiCad (DRC) con todas las severidades:
  0 conexiones pendientes, 0 errores, 0 avisos y 0 diferencias con el esquema.
- ERC del esquema: 0 errores (4 avisos de librería en los 1N4148W, ya presentes antes).

## Cambios respecto a la v6

1. **Ventilador (J4):** pin 1 = HF (alta), pin 2 = LF (baja), pin 3 vacío, pin 4 = COM
   (neutro). Es el orden serigrafiado en la placa original. En la v6, alta y baja estaban
   cruzadas.
2. **Fuente PS1 en horizontal.** Así queda abajo un pasillo de baja tensión por las dos
   caras, que es lo que impedía rutear la v6.
   - Entrada de red (pines 1 y 2) a la izquierda, en x = 70.
   - Salida de 5 V a la derecha, en x = 108,5.
3. **Conectores de baja tensión junto al borde inferior**, de izquierda a derecha:
   - J8: sonda del evaporador
   - J9: sonda del condensador
   - J10: sensor de ultrasonidos
   - J7: pantalla, en una segunda fila encima de J10 (pin 1 en x = 101,2), porque el
     agujero de abajo a la derecha ocupaba su sitio anterior. Así deja libres las
     etiquetas de los puntos de test.
4. **Puntos de test TP1 a TP12 en columna en el borde derecho**, con su nombre serigrafiado.
5. **Recolocadas en la cara inferior:**
   - La alimentación (D1, D5, U7, C2, C4, C9, F3 y C12), bajo la salida de la fuente.
   - El driver del zumbador (Q5, R16, R17 y D6), junto a BZ1.
   - D4, entre las patillas de la bobina de K3.
6. **Pistas de 230 V trazadas a mano y bloqueadas.**
   - 1,5 mm de ancho en fase y neutro; 1,0 mm en PSU_L, K2_NO y las dos velocidades del
     ventilador.
   - 1,5 mm de separación entre ellas.
7. **Franja de aislamiento AISLAMIENTO_8mm redibujada** alrededor de la nueva zona de red.
   Ninguna pista, vía ni plano de baja tensión puede entrar en ella. Además, la regla del
   `.kicad_dru` comprueba los 8 mm.
8. **USB-C trazado a mano**, por el paso de 0,5 mm entre patillas.
9. **Planos de masa (GND) en las dos caras.** Comprobado que quedan a más de 8 mm de todas las
   patillas de red, incluidas las que no tienen red asignada en KiCad (segunda pata de los
   faston y contactos NC de los relés).
10. **Separación mínima cobre-borde:** de 0,01 a **0,3 mm**, lo que pide JLCPCB.
11. **Agujeros de fijación según las medidas de la placa original** (taladro de 3,0 mm, sin
    anillo; centros medidos desde la esquina de arriba a la izquierda):
    - Arriba izquierda: (4,9, 4,8)
    - Abajo izquierda: (4,9, 55,6)
    - Arriba derecha: (105,0, 5,0)
    - Abajo derecha: (95,1, 55,6)
12. **Varistor RV1:** 10D431K, disco de 12 mm (antes 14D431K de 14 mm), recolocado para
    dejar sitio al agujero de arriba a la derecha.
13. **USB_VBUS trazado a mano** desde el USB-C hasta D5, por debajo de la franja de
    aislamiento. El pin 3 de U7 (EN) se une a VIN_3V3 por la cara superior.
14. **Todas las vías con taladro de 0,3 mm**: 0,5/0,3 mm en señales y 0,6/0,3 mm en
    alimentación. Es el mínimo de JLCPCB para placas de dos capas (las de 0,2 mm no las
    fabrican en dos capas). Ninguna vía lleva 230 V.
15. **Serigrafía limpia:** quitadas las líneas que pisaban pads o se salían del borde
    (recuadros de los faston J1, J2, J3 y J14, lateral derecho de PS1, trozos de U1, J5 y J6).
    Las referencias siguen todas.
16. **Pistas de K1 y K2 hacia TP5 y TP6, y cierre de U7**, trazadas con un ruteador propio
    porque Freerouting no las cerraba con vías de 0,3 mm. Son largas (unos 100 mm) pero
    solo llevan la señal de mando de los relés.
17. **Zumbador: resistencia R27 de 22 Ω (1206) en serie.** BZ1 es un CUI CST-931RP-A: un
    transductor magnético de 3 V (bobina de unos 15 Ω) que **no suena solo**, necesita una
    onda cuadrada. El circuito queda +5V → BZ1 → R27 → Q5 (drenador, red Q5_D), con D6 de
    rueda libre sobre BZ1. R27 va en la cara inferior, entre el ESP32 y BZ1. En el esquema
    el valor de BZ1 pasa de "5V active" a "CST-931RP-A".
    **Firmware:** excitar la puerta de Q5 con PWM a unos **2,7 kHz y 50 %** (LEDC del
    ESP32). Así pasan unos 120 mA de pico y 60 mA de media, y R27 disipa unos 0,16 W.
    **Nunca dejar Q5 encendido fijo:** pasarían unos 145 mA en continua, el zumbador no
    sonaría y R27 se calentaría (unos 0,46 W, más de lo que aguanta).

18. **Faston: taladro redondo de 1,5 mm** (antes ovalado de 1,2 × 2,2 mm). Según el plano de
    TE del 63849-1 (LCSC C86469), las patillas miden 1,14–1,27 × 0,8 mm y van a 5,08 mm,
    con agujero recomendado de 1,4 mm. El óvalo de 1,2 mm quedaba más estrecho que la
    patilla y no habría entrado. Los pads de cobre no cambian.
19. **Montaje completo en JLCPCB:** BOM y CPL con las 72 piezas en la carpeta JLCPCB
    (ver su LEEME). Los fusibles TR5 van aparte: JLCPCB solo suelda los portafusibles.

20. **USB-C corregido (19 de diciembre de 2026).** J11 estaba girado 180° y la boca del
    conector miraba hacia dentro de la placa. Ahora está a 0°, en (47,95; 59,4), con la boca
    al ras del borde inferior. U2 sigue en la cara inferior; las pistas de D+, D-, CC1, CC2 y
    VBUS se rutearon de nuevo, y se desviaron del camino una pista de +3V3 y una de A02_TX.
    Las pistas de 230 V no se han tocado (60 de 60 iguales). DRC: 0 errores, 0 sin conectar y
    0 diferencias con el esquema. Los Gerber, los taladros y el CPL (J11 a 0°) están
    regenerados. La copia anterior está en `historial/v7_pre_usbfix.kicad_pcb`.

## Decisiones tomadas

- **Cobre de 1 oz.** Una pista de 1,5 mm aguanta unos 3,5–4 A calentándose unos 10 °C, y el
  compresor va protegido por F1 (T4A).
- **CX1 se monta:** 100 nF X2 de 275 VAC o más. Tiene que ser de clase X2.
- **Faston de neutro (ACN):** se queda donde está. En la original está a 68,3 mm del borde
  izquierdo y en esta placa a unos 70 mm; 1,7 mm no afectan al cable.
- **J9 (sonda del condensador):** el conector se queda; la sonda es opcional.

## Antes de fabricar
- **Modelos 3D:** faltan los de los relés, la fuente, el ESP32, el USB-C, los VH y los faston.
  En el render 3D salen vacíos, pero las huellas son correctas.
