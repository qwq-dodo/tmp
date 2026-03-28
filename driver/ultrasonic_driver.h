#ifndef ULTRASONIC_DRIVER_H_
#define ULTRASONIC_DRIVER_H_

#include <stdint.h>
#include "fsp_common_api.h"

FSP_HEADER

fsp_err_t ultrasonic_driver_init(void);
fsp_err_t ultrasonic_driver_measure_cm(float * p_distance_cm, uint32_t timeout_us);

FSP_FOOTER

#endif /* ULTRASONIC_DRIVER_H_ */
