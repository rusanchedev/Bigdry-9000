#ifndef SHT40_DRV_H
#define SHT40_DRV_H

#include <stdbool.h>
#include <stdint.h>

/* I2C en GPIO6 (SDA) y GPIO7 (SCL), 100 kHz. Los pull-up de 4,7 k están en la placa. */
bool sht40_drv_init(void);
/* Bloquea unos 10 ms. false si no hay respuesta o falla el CRC. */
bool sht40_drv_leer(int32_t *rh_x10, int32_t *temp_x10);

#endif
