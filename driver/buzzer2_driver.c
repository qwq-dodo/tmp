#include "buzzer2_driver.h"

#include "bsp_api.h"
#include "r_ioport.h"

#define BUZZER2_PIN    BSP_IO_PORT_04_PIN_12
#define BUZZER2_ACTIVE_LEVEL    BSP_IO_LEVEL_LOW
#define BUZZER2_INACTIVE_LEVEL  BSP_IO_LEVEL_HIGH

fsp_err_t buzzer2_driver_init(void)
{
    uint32_t buzzer2_cfg = IOPORT_CFG_PORT_DIRECTION_OUTPUT | IOPORT_CFG_PORT_OUTPUT_HIGH;

    R_BSP_PinAccessEnable();
    R_BSP_PinCfg(BUZZER2_PIN, buzzer2_cfg);
    R_BSP_PinWrite(BUZZER2_PIN, BUZZER2_INACTIVE_LEVEL);
    R_BSP_PinAccessDisable();

    return FSP_SUCCESS;
}

void buzzer2_driver_on(void)
{
    R_BSP_PinAccessEnable();
    R_BSP_PinWrite(BUZZER2_PIN, BUZZER2_ACTIVE_LEVEL);
    R_BSP_PinAccessDisable();
}

void buzzer2_driver_off(void)
{
    R_BSP_PinAccessEnable();
    R_BSP_PinWrite(BUZZER2_PIN, BUZZER2_INACTIVE_LEVEL);
    R_BSP_PinAccessDisable();
}

void buzzer2_driver_toggle(void)
{
    uint32_t level = R_BSP_PinRead(BUZZER2_PIN);

    R_BSP_PinAccessEnable();
    R_BSP_PinWrite(BUZZER2_PIN,
                   ((uint32_t) BUZZER2_ACTIVE_LEVEL == level) ? BUZZER2_INACTIVE_LEVEL : BUZZER2_ACTIVE_LEVEL);
    R_BSP_PinAccessDisable();
}

fsp_err_t buzzer2_driver_beep_ms(uint32_t duration_ms)
{
    if (0U == duration_ms)
    {
        return FSP_ERR_INVALID_ARGUMENT;
    }

    buzzer2_driver_on();
    R_BSP_SoftwareDelay(duration_ms, BSP_DELAY_UNITS_MILLISECONDS);
    buzzer2_driver_off();

    return FSP_SUCCESS;
}
