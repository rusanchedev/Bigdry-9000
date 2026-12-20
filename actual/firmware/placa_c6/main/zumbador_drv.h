#ifndef ZUMBADOR_DRV_H
#define ZUMBADOR_DRV_H

#include <stdbool.h>

/* GPIO11 con PWM a 2,7 kHz y 50 %. El CUI CST-931RP-A no lleva oscilador. */
bool zumbador_drv_init(void);
void zumbador_drv_set(bool sonar);

#endif
