#include "bigdry_sht40.h"

uint8_t sht40_crc8(const uint8_t *d, int n)
{
    uint8_t crc = 0xFF;
    for (int i = 0; i < n; i++) {
        crc ^= d[i];
        for (int k = 0; k < 8; k++)
            crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x31) : (uint8_t)(crc << 1);
    }
    return crc;
}

bool sht40_convertir(const uint8_t buf[6], int32_t *rh_x10, int32_t *temp_x10)
{
    if (sht40_crc8(&buf[0], 2) != buf[2] || sht40_crc8(&buf[3], 2) != buf[5]) return false;
    int32_t rt = (int32_t)((buf[0] << 8) | buf[1]);
    int32_t rr = (int32_t)((buf[3] << 8) | buf[4]);
    /* T = -45 + 175 * raw / 65535 ;  RH = -6 + 125 * raw / 65535  (en décimas) */
    *temp_x10 = (1750 * rt + 32767) / 65535 - 450;
    int32_t h = (1250 * rr + 32767) / 65535 - 60;
    *rh_x10 = h < 0 ? 0 : (h > 1000 ? 1000 : h);
    return true;
}
