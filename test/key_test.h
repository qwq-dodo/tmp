#ifndef KEY_TEST_H_
#define KEY_TEST_H_

#include <stdint.h>

#include "fsp_common_api.h"

FSP_HEADER

fsp_err_t key_test_init(void);
fsp_err_t key_test_run_once(void);
void      key_test_run_loop(uint32_t period_ms);

FSP_FOOTER

#endif /* KEY_TEST_H_ */
