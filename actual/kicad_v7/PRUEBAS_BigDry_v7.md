# BigDry 9000 v7: pruebas de la placa con los puntos de test

Sigue el orden. Cada paso solo se hace si el anterior ha salido bien.
**No se conecta a 230 V hasta el paso 6.**

## Puntos de test (borde derecho)

| TP | Señal | Valor esperado en marcha |
|---|---|---|
| TP1 | GND | 0 V (referencia) |
| TP2 | RX de la pantalla (J7.4) | 3,3 V en reposo, pulsos al recibir |
| TP3 | TX de la pantalla (J7.3) | 3,3 V en reposo, pulsos al enviar |
| TP4 | +5 V | 5,0 V ±5 % |
| TP5 | Orden de K1, compresor (GPIO18) | 0 V parado, 3,3 V activado |
| TP6 | Orden de K2, ventilador (GPIO19) | 0 V parado, 3,3 V activado |
| TP7 | Orden de K3, velocidad (GPIO20) | 0 V baja, 3,3 V alta |
| TP8 | Bus 1-Wire (GPIO23) | 3,3 V en reposo, pulsos al leer las sondas |
| TP9 | I2C SDA (GPIO6) | 3,3 V en reposo |
| TP10 | I2C SCL (GPIO7) | 3,3 V en reposo |
| TP11 | +3,3 V | 3,3 V ±3 % |
| TP12 | GND | 0 V (referencia) |

## 1. Inspección visual

- Busca puentes de estaño, sobre todo en el ESP32 (U1), el USB-C (J11) y U2.
- Comprueba la orientación de los diodos (D1 a D6) y la polaridad de C1.
- Comprueba que la pestaña de bloqueo de J4 (ventilador) mira hacia el mismo lado que en la
  placa original.

## 2. Sin alimentar: cortos y aislamiento

Con el polímetro en continuidad:
- TP4–TP1 (+5 V con GND): **no debe pitar.** Puede dar un pitido corto mientras se cargan
  los condensadores; si el pitido se mantiene, hay un corto.
- TP11–TP1 (+3,3 V con GND): no debe pitar.
- TP4–TP11: no debe pitar.

Con el polímetro en la escala de ohmios más alta:
- Entre la fase de entrada (J1) y TP1, y entre el neutro (J2) y TP1: **tiene que dar
  infinito (OL).** Si marca algún valor, no sigas: hay una fuga entre la red y la baja
  tensión.

## 3. Solo USB (sin 230 V)

Conecta el USB-C al ordenador.
- TP11 = 3,3 V. TP4 queda a 0 V: es normal, por USB solo se alimenta la parte de 3,3 V.
- El ordenador debe reconocer el ESP32-C6 como puerto serie USB.
- Graba el firmware de prueba (paso 5).
- Sin 5 V no funcionan ni los relés ni la pantalla. Para probarlos sin red, sigue con el
  paso 4.

## 4. Con 5 V de laboratorio (sin 230 V)

Mete 5,0 V de una fuente de laboratorio entre **TP4 (+)** y **TP1 (−)**, con el límite de
corriente en **300 mA**. Así se prueba todo lo de baja tensión sin tocar la red.
- TP4 = 5,0 V y TP11 = 3,3 V. El consumo en reposo debe ser bajo, del orden de 50 a 100 mA
  con la pantalla apagada. Si la fuente entra en limitación, desconecta y busca el corto.

## 5. Firmware de prueba (con los 5 V del paso 4)

| Prueba | Qué hacer | Resultado correcto |
|---|---|---|
| K1 compresor | Activar GPIO18 | TP5 = 3,3 V, se oye el clic y hay continuidad entre J1 y J3 |
| K2 ventilador | Activar GPIO19 con K3 parado | TP6 = 3,3 V, se oye el clic y hay continuidad entre J1 y J4 pin 2 (LF) |
| K3 velocidad | Activar GPIO19 y GPIO20 | TP7 = 3,3 V y hay continuidad entre J1 y J4 pin 1 (HF) |
| Zumbador | PWM de 2,7 kHz al 50 % en GPIO11 | Suena; R27 apenas templada |
| I2C | Escaneo del bus con el SHT40 en J6 | Aparece la dirección 0x44 y se ven pulsos en TP9 y TP10 |
| 1-Wire | Búsqueda de sondas en J8 y J9 | Aparece una dirección de 64 bits por cada sonda y se ven pulsos en TP8 |
| Pantalla | Enviar y recibir por la UART | Se ven pulsos en TP3 al enviar y en TP2 al tocar la pantalla |
| Boya | Abrir y cerrar la boya de J5 | GPIO10 cambia de estado |
| Ultrasonidos | A02YYUW en J10 | Llegan tramas con la distancia |
| Botones | BOOT (SW4) y EN (SW5) | EN reinicia el ESP32; BOOT mantenido al reiniciar entra en modo de grabación |

La continuidad de los relés se mide **sin 230 V**: el polímetro va entre las pestañas de red
y los 5 V son solo para mover las bobinas.

## 6. Primera conexión a 230 V

- La placa tiene que estar **montada en su caja o sobre una base aislante**. Con la placa
  enchufada no se toca nada: solo se mide en los TPs con puntas aisladas.
- Enchufa a través de un diferencial y, si puedes, con una **bombilla incandescente de
  40–60 W en serie** con la fase. Si hay un corto, la bombilla se enciende a tope y la placa
  se salva.
- Primero sin cargas (compresor y ventilador desconectados): TP4 = 5,0 V y TP11 = 3,3 V.
- Desenchufa, conecta el ventilador y prueba las dos velocidades. Después conecta el
  compresor. El firmware debe dejar **al menos 3 minutos** entre un paro y el siguiente
  arranque del compresor.

## 7. Prueba funcional final

- Deshumidificación con el SHT40 leyendo bien la humedad.
- Corte por depósito lleno (boya o ultrasonidos): tienen que parar el compresor y el
  ventilador.
- Si está montada la sonda del evaporador: el desescarche arranca cuando baja de unos 0 °C.
