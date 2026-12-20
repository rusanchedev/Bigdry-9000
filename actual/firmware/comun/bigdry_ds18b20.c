#include "bigdry_ds18b20.h"
#include <string.h>

uint8_t ds18_crc8(const uint8_t *d, int n)
{
    uint8_t crc = 0;
    for (int i = 0; i < n; i++) {
        crc ^= d[i];
        for (int k = 0; k < 8; k++)
            crc = (crc & 1) ? (uint8_t)((crc >> 1) ^ 0x8C) : (uint8_t)(crc >> 1);
    }
    return crc;
}

bool ds18_temp_x10(const uint8_t sp[9], int32_t *temp_x10)
{
    if (ds18_crc8(sp, 8) != sp[8]) return false;
    int32_t raw = (int16_t)(uint16_t)((sp[1] << 8) | sp[0]);   /* 1/16 °C por unidad */
    if (raw == 0x0550) return false;                          /* 85,0 °C = valor de encendido */
    *temp_x10 = (raw * 10 + (raw >= 0 ? 8 : -8)) / 16;
    return true;
}

void ds18_busqueda_init(ds18_busqueda_t *s)
{
    memset(s, 0, sizeof(*s));
}

void ds18_escribir_byte(const ds18_bus_t *bus, uint8_t b)
{
    for (int i = 0; i < 8; i++) bus->escribir_bit(bus->ctx, (b >> i) & 1);
}

uint8_t ds18_leer_byte(const ds18_bus_t *bus)
{
    uint8_t b = 0;
    for (int i = 0; i < 8; i++) b |= (uint8_t)(bus->leer_bit(bus->ctx) << i);
    return b;
}

int ds18_buscar_siguiente(const ds18_bus_t *bus, ds18_busqueda_t *s, uint8_t rom_out[8])
{
    if (s->ultimo) return 0;
    if (!bus->reset(bus->ctx)) {
        ds18_busqueda_init(s);
        return 0;
    }
    ds18_escribir_byte(bus, DS18_CMD_BUSCAR_ROM);

    int num_bit = 1, ultimo_cero = 0, num_byte = 0;
    uint8_t mascara = 1;
    do {
        int bit = bus->leer_bit(bus->ctx);
        int comp = bus->leer_bit(bus->ctx);
        if (bit && comp) return -1;            /* nadie responde */
        int dir;
        if (bit != comp) {
            dir = bit;
        } else {
            if (num_bit < s->ultima_discrepancia)
                dir = (s->rom[num_byte] & mascara) ? 1 : 0;
            else
                dir = (num_bit == s->ultima_discrepancia);
            if (!dir) ultimo_cero = num_bit;
        }
        if (dir) s->rom[num_byte] |= mascara; else s->rom[num_byte] &= (uint8_t)~mascara;
        bus->escribir_bit(bus->ctx, dir);
        num_bit++;
        mascara = (uint8_t)(mascara << 1);
        if (mascara == 0) { num_byte++; mascara = 1; }
    } while (num_byte < 8);

    s->ultima_discrepancia = ultimo_cero;
    if (ultimo_cero == 0) s->ultimo = true;
    if (ds18_crc8(s->rom, 8) != 0) return -1;
    memcpy(rom_out, s->rom, 8);
    return 1;
}
