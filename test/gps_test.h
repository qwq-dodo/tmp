#ifndef GPS_TEST_H_
#define GPS_TEST_H_

#include <stdint.h>

#include "fsp_common_api.h"

FSP_HEADER

fsp_err_t gps_test_init(void);
fsp_err_t gps_test_run_once(void);
void      gps_test_run_loop(uint32_t period_ms);
void      gps_test_report_init_error(fsp_err_t err);

FSP_FOOTER

#endif /* GPS_TEST_H_ */