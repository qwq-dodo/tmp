#ifndef MODE_APP_H_
#define MODE_APP_H_

#include <stdbool.h>
#include <stdint.h>

#include "fsp_common_api.h"

FSP_HEADER

#define MODE_APP_H_MAX    (180.0F)

/* Global baseline distance captured in match mode. */
extern float g_mode_app_a_cm;

fsp_err_t mode_app_init(void);
void      mode_app_process_once(void);

bool mode_app_is_match_mode_enabled(void);
bool mode_app_is_anti_collision_mode_enabled(void);
bool mode_app_is_gps_alarm_enabled(void);

FSP_FOOTER

#endif /* MODE_APP_H_ */
