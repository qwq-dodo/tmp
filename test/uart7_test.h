#ifndef UART7_TEST_H_
#define UART7_TEST_H_

#include <stdint.h>

#include "fsp_common_api.h"

FSP_HEADER

fsp_err_t uart7_test_init(void);
fsp_err_t uart7_test_run_once(void);

FSP_FOOTER

#endif /* UART7_TEST_H_ */
