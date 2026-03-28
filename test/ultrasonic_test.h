#ifndef ULTRASONIC_TEST_H_
#define ULTRASONIC_TEST_H_

#include <stdint.h>

#include "fsp_common_api.h"

FSP_HEADER

fsp_err_t ultrasonic_test_init(void);
fsp_err_t ultrasonic_test_run_once(void);
void      ultrasonic_test_run_loop(uint32_t period_ms);

FSP_FOOTER

#endif /* ULTRASONIC_TEST_H_ */
