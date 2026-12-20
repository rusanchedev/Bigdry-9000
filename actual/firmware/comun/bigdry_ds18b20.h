/* DS18B20: CRC, conversión de la memoria y búsqueda de ROM en el bus 1-Wire. C puro. */
#ifndef BIGDRY_DS18B20_H
#define BIGDRY_DS18B20_H

#include <stdint.h>
#include <stdbool.h>

#define DS18_CMD_BUSCAR_ROM   0xF0
#define DS18_CMD_SALTAR_ROM   0xCC
#define DS18_CMD_ELEGIR_ROM   0x55
#define DS18_CMD_CONVERTIR    0x44
#define DS18_CMD_LEER_MEMORIA 0xBE

uint8_t ds18_crc8(const uint8_t *d, int n);   /* Dallas/Maxim, polinomio 0x8C reflejado */

/* sp = 9 bytes de la memoria. Resolución de 12 bits. Devuelve false si falla el CRC o si es el
 * valor de encendido (85,0 °C), que significa «no ha convertido todavía». */
bool ds18_temp_x10(const uint8_t sp[9], int32_t *temp_x10);

/* Operaciones de bit del bus; las pone el driver (en el PC, un bus simulado). */
typedef struct {
    void *ctx;
    bool (*reset)(void *ctx);          /* true si algún dispositivo responde (presencia) */
    void (*escribir_bit)(void *ctx, int bit);
    int  (*leer_bit)(void *ctx);
} ds18_bus_t;

typedef struct {
    uint8_t rom[8];
    int ultima_discrepancia;
    bool ultimo;
} ds18_busqueda_t;

void ds18_busqueda_init(ds18_busqueda_t *s);
/* 1 = encontrado (en rom_out), 0 = no quedan más, -1 = error (bus roto o CRC de ROM mal) */
int ds18_buscar_siguiente(const ds18_bus_t *bus, ds18_busqueda_t *s, uint8_t rom_out[8]);

void ds18_escribir_byte(const ds18_bus_t *bus, uint8_t b);
uint8_t ds18_leer_byte(const ds18_bus_t *bus);

#endif
