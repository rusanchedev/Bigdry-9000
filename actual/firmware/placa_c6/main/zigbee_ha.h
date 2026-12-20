/* Zigbee (ESP Zigbee SDK 2.x): dispositivo final alimentado de la red Zigbee de casa (Home Assistant: ZHA / Zigbee2MQTT). */
#pragma once
#include <stdint.h>

void zb_iniciar(void);
void zb_vincular(void);      /* busca una red Zigbee abierta (steering) y se une */
uint8_t zb_estado(void);     /* PAIR_STATE: 0 sin red, 1 vinculando, 2 vinculado, 3 fallo */
