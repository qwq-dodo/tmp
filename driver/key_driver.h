#ifndef KEY_DRIVER_H_
#define KEY_DRIVER_H_

#include <stdbool.h>
#include <stdint.h>

#include "fsp_common_api.h"

FSP_HEADER

#define KEY_DRIVER_COUNT    (4U)

typedef enum e_key_driver_id
{
    KEY_DRIVER_ID_1 = 0,
    KEY_DRIVER_ID_2,
    KEY_DRIVER_ID_3,
    KEY_DRIVER_ID_4,
    KEY_DRIVER_ID_MAX
} key_driver_id_t;

fsp_err_t key_driver_init(void);
bool      key_driver_is_pressed(key_driver_id_t key_id);
fsp_err_t key_driver_read_all(bool * p_state, uint32_t state_count);
uint8_t   key_driver_get_pressed_mask(void);

FSP_FOOTER

#endif /* KEY_DRIVER_H_ */
