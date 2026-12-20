/* Icono de Zigbee 14x14, solo transparencia (A8), se tiñe con el color de estado.
 * Dibujo: Simple Icons «zigbee.svg» (CC0, dominio público), rasterizado a 14 px. La marca Zigbee es de la
 * Connectivity Standards Alliance; aquí solo indica el estado de la conexión del aparato. */
#pragma once
#include "lvgl.h"
static const uint8_t ICONO_ZIGBEE_MAP[] = {
    0, 0, 0, 20, 139, 185, 232, 232, 185, 139, 20, 0, 0, 0,
    0, 0, 59, 216, 240, 221, 201, 203, 226, 249, 237, 61, 0, 0,
    0, 88, 66, 39, 66, 86, 106, 122, 126, 87, 76, 212, 96, 0,
    28, 255, 255, 255, 255, 255, 255, 255, 91, 0, 0, 108, 244, 32,
    153, 255, 255, 255, 255, 255, 255, 96, 0, 0, 0, 167, 255, 137,
    207, 255, 255, 255, 255, 255, 102, 0, 0, 0, 161, 255, 255, 178,
    239, 255, 255, 255, 255, 107, 0, 0, 0, 154, 255, 255, 255, 229,
    229, 255, 255, 255, 113, 0, 0, 0, 147, 255, 255, 255, 255, 237,
    178, 255, 255, 119, 0, 0, 0, 142, 255, 255, 255, 255, 255, 201,
    137, 255, 126, 0, 0, 0, 137, 255, 255, 255, 255, 255, 255, 128,
    32, 244, 118, 0, 0, 131, 255, 255, 255, 255, 245, 220, 194, 0,
    0, 96, 255, 127, 85, 73, 60, 53, 66, 84, 102, 120, 88, 0,
    0, 0, 61, 237, 255, 255, 255, 255, 255, 255, 206, 49, 0, 0,
    0, 0, 0, 20, 139, 185, 232, 224, 163, 102, 10, 0, 0, 0,
};
static const lv_img_dsc_t ICONO_ZIGBEE = {
    .header = { .cf = LV_IMG_CF_ALPHA_8BIT, .always_zero = 0, .reserved = 0, .w = 14, .h = 14 },
    .data_size = sizeof ICONO_ZIGBEE_MAP,
    .data = ICONO_ZIGBEE_MAP,
};
