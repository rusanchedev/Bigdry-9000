/* Protocolo UART BigDry. Ver ../PROTOCOLO_UART.md. C puro, sin dependencias de ESP-IDF. */
#ifndef BIGDRY_PROTO_H
#define BIGDRY_PROTO_H

#include <stdint.h>
#include <stddef.h>

#define BD_SOF         0x7E
#define BD_MAX_DATOS   32
#define BD_TRAMA_MAX   (1 + 2 + BD_MAX_DATOS + 2)

enum { BD_T_PING = 0x01, BD_T_SET = 0x02, BD_T_PAIR_START = 0x03,
       BD_T_TIME = 0x04, BD_T_PROG_SET = 0x05, BD_T_PROG_GET = 0x06, BD_T_WIFI_CFG = 0x07,
       BD_T_STATE = 0x81, BD_T_PAIR_STATE = 0x83, BD_T_PROG = 0x84, BD_T_WIFI_STATE = 0x85 };

/* estado del WiFi (campo de WIFI_STATE) */
enum { BD_WIFI_SIN_CONFIG, BD_WIFI_CONECTANDO, BD_WIFI_CONECTADO, BD_WIFI_AP, BD_WIFI_FALLO };

/* fuente de la hora (campo de TIME) */
enum { BD_HORA_MANUAL = 1, BD_HORA_RTC = 2, BD_HORA_ZIGBEE = 3 };

enum { BD_OFF, BD_IDLE, BD_WAIT_RESTART, BD_COOLING, BD_DEFROST, BD_TANK_FULL, BD_FAULT };

enum { BD_F_SENSOR = 0x01, BD_F_TANK = 0x02, BD_F_HOT = 0x04, BD_F_COLD = 0x08 };

typedef struct {
    uint8_t tipo;
    uint8_t len;
    uint8_t datos[BD_MAX_DATOS];
} bd_trama_t;

typedef struct {
    uint8_t buf[BD_TRAMA_MAX];
    uint8_t n;
} bd_analizador_t;

typedef struct {
    uint8_t state, power, target, fan, faults, modo;   /* modo: 0 Auto, 1 Ropa */
    uint8_t nivel;                                      /* depósito 0..100 %, 255 = sin dato */
    uint16_t rh_x10;
    int16_t temp_x10;
    uint16_t wait_s;
} bd_state_t;

/* Programa semanal (ver bigdry_prog.h). En el cable: idx, on, dias, ini u16, fin u16, objetivo, modo, fan. */
typedef struct {
    uint8_t on;          /* 0/1 */
    uint8_t dias;        /* bit0 = lunes ... bit6 = domingo */
    uint16_t ini, fin;   /* minutos desde las 00:00, 0..1440 */
    uint8_t objetivo;    /* 30..80 */
    uint8_t modo;        /* 0 Auto, 1 Ropa */
    uint8_t fan;         /* 0 baja, 1 alta */
} bd_prog_t;

/* WIFI_STATE: estado, IP, y (solo con el punto de acceso abierto) número del nombre «BigDry-NNNN» y clave de 8 caracteres. */
typedef struct {
    uint8_t estado;
    uint8_t ip[4];
    uint16_t ap_n;
    char ap_clave[8];
} bd_wifi_t;

uint16_t bd_crc16(const uint8_t *d, size_t n);

/* Escribe la trama en out (mínimo BD_TRAMA_MAX bytes). Devuelve su longitud, 0 si no cabe. */
size_t bd_codificar(uint8_t tipo, const uint8_t *datos, uint8_t len, uint8_t *out);

void bd_analizador_init(bd_analizador_t *p);
/* Devuelve 1 si con este byte se completó una trama válida (en *t), si no 0. */
int bd_analizador_push(bd_analizador_t *p, uint8_t byte, bd_trama_t *t);

size_t bd_msg_ping(uint8_t seq, uint8_t *out);
size_t bd_msg_set(uint8_t power, uint8_t target, uint8_t fan, uint8_t modo, uint8_t *out);
size_t bd_msg_pair_start(uint8_t *out);
size_t bd_msg_state(const bd_state_t *s, uint8_t *out);
size_t bd_msg_pair_state(uint8_t pair, uint8_t *out);
/* TIME: minutos desde el lunes 00:00 (0..10079) y fuente de la hora. */
size_t bd_msg_time(uint16_t semmin, uint8_t fuente, uint8_t *out);
size_t bd_msg_prog_set(uint8_t idx, const bd_prog_t *p, uint8_t *out);   /* pantalla -> placa */
size_t bd_msg_prog_get(uint8_t *out);                                    /* pantalla -> placa */
size_t bd_msg_prog(uint8_t idx, const bd_prog_t *p, uint8_t *out);       /* placa -> pantalla */
size_t bd_msg_wifi_cfg(uint8_t *out);                                    /* pantalla -> placa: abre el punto de acceso */
size_t bd_msg_wifi_state(const bd_wifi_t *w, uint8_t *out);              /* placa -> pantalla */
int bd_leer_wifi(const bd_trama_t *t, bd_wifi_t *w);
/* Devuelven 0 si la longitud es incorrecta. */
int bd_leer_state(const bd_trama_t *t, bd_state_t *s);
int bd_leer_time(const bd_trama_t *t, uint16_t *semmin, uint8_t *fuente);
/* Sirve para PROG_SET y PROG (mismo formato). Devuelve 0 si no es válido. */
int bd_leer_prog(const bd_trama_t *t, uint8_t *idx, bd_prog_t *p);
int bd_leer_set(const bd_trama_t *t, uint8_t *power, uint8_t *target, uint8_t *fan, uint8_t *modo);

#endif
