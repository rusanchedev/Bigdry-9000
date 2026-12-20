/* Piezas del logo 325x81: chip y 12 letras sueltas. */
#pragma once
#include "lvgl.h"
#define LOGO_W 325
#define LOGO_H 81
#define LOGO_CHIP_X 3
#define LOGO_CHIP_W 81
#define LOGO_CHIP_N 12
#define LOGO_LETRAS_N 12
extern const lv_img_dsc_t *const LOGO_CHIP[LOGO_CHIP_N];     /* media vuelta: 0 (de frente) a casi 90 grados (de canto) */
extern const lv_img_dsc_t *const LOGO_LETRA[LOGO_LETRAS_N];
extern const int16_t LOGO_LETRA_X[LOGO_LETRAS_N];            /* x de cada letra dentro del logo */
