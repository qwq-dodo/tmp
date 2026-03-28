#include "buzzer_driver.h"

#include "bsp_api.h"
#include "r_ioport.h"

#define BUZZER_PIN    BSP_IO_PORT_04_PIN_11
#define BUZZER_ACTIVE_LEVEL    BSP_IO_LEVEL_LOW
#define BUZZER_INACTIVE_LEVEL  BSP_IO_LEVEL_HIGH

fsp_err_t buzzer_driver_init(void)
{
    uint32_t buzzer_cfg = IOPORT_CFG_PORT_DIRECTION_OUTPUT | IOPORT_CFG_PORT_OUTPUT_HIGH;

    R_BSP_PinAccessEnable();
    R_BSP_PinCfg(BUZZER_PIN, buzzer_cfg);
    R_BSP_PinWrite(BUZZER_PIN, BUZZER_INACTIVE_LEVEL);
    R_BSP_PinAccessDisable();

    return FSP_SUCCESS;
}

void buzzer_driver_on(void)
{
    R_BSP_PinAccessEnable();
    R_BSP_PinWrite(BUZZER_PIN, BUZZER_ACTIVE_LEVEL);
    R_BSP_PinAccessDisable();
}

void buzzer_driver_off(void)
{
    R_BSP_PinAccessEnable();
    R_BSP_PinWrite(BUZZER_PIN, BUZZER_INACTIVE_LEVEL);
    R_BSP_PinAccessDisable();
}

void buzzer_driver_toggle(void)
{
    uint32_t level = R_BSP_PinRead(BUZZER_PIN);

    R_BSP_PinAccessEnable();
    R_BSP_PinWrite(BUZZER_PIN,
                   ((uint32_t) BUZZER_ACTIVE_LEVEL == level) ? BUZZER_INACTIVE_LEVEL : BUZZER_ACTIVE_LEVEL);
    R_BSP_PinAccessDisable();
}

fsp_err_t buzzer_driver_beep_ms(uint32_t duration_ms)
{
    if (0U == duration_ms)
    {
        return FSP_ERR_INVALID_ARGUMENT;
    }

    buzzer_driver_on();
    R_BSP_SoftwareDelay(duration_ms, BSP_DELAY_UNITS_MILLISECONDS);
    buzzer_driver_off();

    return FSP_SUCCESS;
}
