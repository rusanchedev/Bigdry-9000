/* SHT40: CRC y conversión de la lectura. C puro, se prueba en el PC. */
#ifndef BIGDRY_SHT40_H
#define BIGDRY_SHT40_H

#include <stdint.h>
#include <stdbool.h>

#define SHT40_DIR_I2C   0x44
#define SHT40_CMD_ALTA  0xFD    /* medida de alta precisión, tarda unos 8,3 ms */

uint8_t sht40_crc8(const uint8_t *d, int n);   /* polinomio 0x31, inicio 0xFF */

/* buf = 6 bytes: T(2) crcT RH(2) crcRH. Devuelve false si falla algún CRC. */
bool sht40_convertir(const uint8_t buf[6], int32_t *rh_x10, int32_t *temp_x10);

#endif
