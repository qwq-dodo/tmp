#include "key_driver.h"

#include "bsp_api.h"
#include "r_ioport.h"

#define KEY1_PIN    BSP_IO_PORT_01_PIN_11
#define KEY2_PIN    BSP_IO_PORT_02_PIN_10
#define KEY3_PIN    BSP_IO_PORT_09_PIN_06
#define KEY4_PIN    BSP_IO_PORT_02_PIN_08

static const bsp_io_port_pin_t g_key_pins[KEY_DRIVER_COUNT] =
{
    KEY1_PIN,
    KEY2_PIN,
    KEY3_PIN,
    KEY4_PIN
};

static uint32_t key_driver_pin_cfg_get(void)
{
    return IOPORT_CFG_PORT_DIRECTION_INPUT | IOPORT_CFG_PULLUP_ENABLE;
}

fsp_err_t key_driver_init(void)
{
    uint32_t cfg = key_driver_pin_cfg_get();

    R_BSP_PinAccessEnable();

    for (uint32_t i = 0U; i < KEY_DRIVER_COUNT; i++)
    {
        R_BSP_PinCfg(g_key_pins[i], cfg);
    }

    R_BSP_PinAccessDisable();

    return FSP_SUCCESS;
}

bool key_driver_is_pressed(key_driver_id_t key_id)
{
    if ((uint32_t) key_id >= KEY_DRIVER_COUNT)
    {
        return false;
    }

    return ((uint32_t) BSP_IO_LEVEL_LOW == R_BSP_PinRead(g_key_pins[key_id]));
}

fsp_err_t key_driver_read_all(bool * p_state, uint32_t state_count)
{
    if ((NULL == p_state) || (state_count < KEY_DRIVER_COUNT))
    {
        return FSP_ERR_ASSERTION;
    }

    for (uint32_t i = 0U; i < KEY_DRIVER_COUNT; i++)
    {
        p_state[i] = key_driver_is_pressed((key_driver_id_t) i);
    }

    return FSP_SUCCESS;
}

uint8_t key_driver_get_pressed_mask(void)
{
    uint8_t mask = 0U;

    for (uint32_t i = 0U; i < KEY_DRIVER_COUNT; i++)
    {
        if (key_driver_is_pressed((key_driver_id_t) i))
        {
            mask |= (uint8_t) (1U << i);
        }
    }

    return mask;
}
