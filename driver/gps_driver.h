#ifndef GPS_DRIVER_H_
#define GPS_DRIVER_H_

#include <stdbool.h>
#include <stdint.h>

#include "fsp_common_api.h"

FSP_HEADER

#define GPS_RAW_BUFFER_LENGTH    (128U)
#define GPS_UTC_TIME_LENGTH      (11U)
#define GPS_LATITUDE_LENGTH      (11U)
#define GPS_NS_LENGTH            (2U)
#define GPS_LONGITUDE_LENGTH     (12U)
#define GPS_EW_LENGTH            (2U)

typedef struct st_gps_data
{
    char gps_buffer[GPS_RAW_BUFFER_LENGTH];
    bool is_get_data;
    bool is_parse_data;
    char utc_time[GPS_UTC_TIME_LENGTH];
    char latitude[GPS_LATITUDE_LENGTH];
    char n_s[GPS_NS_LENGTH];
    char longitude[GPS_LONGITUDE_LENGTH];
    char e_w[GPS_EW_LENGTH];
    bool is_useful;
} gps_data_t;

fsp_err_t gps_driver_init(uint32_t baudrate);
void      gps_driver_deinit(void);
void      gps_driver_poll(void);
bool      gps_driver_parse_latest_rmc(void);
void      gps_driver_clear(void);
const gps_data_t * gps_driver_data_get(void);

FSP_FOOTER

#endif /* GPS_DRIVER_H_ */