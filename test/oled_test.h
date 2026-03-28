#ifndef OLED_TEST_H_
#define OLED_TEST_H_

#include <stdint.h>

#include "fsp_common_api.h"

FSP_HEADER

fsp_err_t oled_test_init(void);
fsp_err_t oled_test_run_once(void);
fsp_err_t oled_test_blink(uint32_t times, uint32_t period_ms);

FSP_FOOTER

#endif /* OLED_TEST_H_ */
