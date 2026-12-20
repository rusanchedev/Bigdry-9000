/* WiFi (estación + punto de acceso temporal para configurar), ajustes de red guardados en NVS. */
#pragma once
#include <stdbool.h>
#include "bigdry_proto.h"

typedef struct {
    char ssid[33], pass[65];          /* WiFi de casa */
    char web_pass[33];                /* contraseña de la página web (usuario «admin») */
    char mqtt_uri[96], mqtt_user[33], mqtt_pass[65];   /* vacío = MQTT desactivado */
} red_cfg_t;

void red_iniciar(void);
void red_abrir_ap(void);                          /* abre el punto de acceso 10 min con clave aleatoria */
void red_estado(bd_wifi_t *out);
const red_cfg_t *red_cfg(void);
bool red_guardar(const red_cfg_t *c);
void red_id(char out[7]);                         /* 6 hex de la MAC, para nombres únicos */
bool red_conectado(void);

/* implementadas en web.c y mqtt_ha.c */
void web_iniciar(void);
void mqtt_ha_iniciar(void);                       /* se llama al obtener IP; ignora si no hay MQTT configurado */
