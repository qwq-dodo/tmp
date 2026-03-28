#ifndef BUZZER_DRIVER_H_
#define BUZZER_DRIVER_H_

#include <stdbool.h>
#include <stdint.h>

#include "fsp_common_api.h"

FSP_HEADER

fsp_err_t buzzer_driver_init(void);
void      buzzer_driver_on(void);
void      buzzer_driver_off(void);
void      buzzer_driver_toggle(void);
fsp_err_t buzzer_driver_beep_ms(uint32_t duration_ms);

FSP_FOOTER

#endif /* BUZZER_DRIVER_H_ */
