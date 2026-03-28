#include "ultrasonic_driver.h"

#include "bsp_api.h"
#include "r_ioport.h"

#define ULTRASONIC_TRIG_PIN               BSP_IO_PORT_00_PIN_03
#define ULTRASONIC_ECHO_PIN               BSP_IO_PORT_05_PIN_03
#define ULTRASONIC_DEFAULT_TIMEOUT_US     (30000U)
#define ULTRASONIC_TRIGGER_PULSE_US       (10U)
#define ULTRASONIC_TRIGGER_PREPARE_US     (2U)

static uint32_t ultrasonic_cycles_per_us_get(void)
{
    uint32_t cycles_per_us = SystemCoreClock / 1000000U;

    return (0U == cycles_per_us) ? 1U : cycles_per_us;
}

static void ultrasonic_cycle_counter_enable(void)
{
    if (0U == (CoreDebug->DEMCR & CoreDebug_DEMCR_TRCENA_Msk))
    {
        CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    }

    if (0U == (DWT->CTRL & DWT_CTRL_CYCCNTENA_Msk))
    {
        DWT->CYCCNT = 0U;
        DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    }
}

static uint32_t ultrasonic_micros_now(void)
{
    uint32_t cycles_per_us = ultrasonic_cycles_per_us_get();

    return DWT->CYCCNT / cycles_per_us;
}

fsp_err_t ultrasonic_driver_init(void)
{
    uint32_t trig_cfg = IOPORT_CFG_PORT_DIRECTION_OUTPUT | IOPORT_CFG_PORT_OUTPUT_LOW;
    uint32_t echo_cfg = IOPORT_CFG_PORT_DIRECTION_INPUT;

    ultrasonic_cycle_counter_enable();

    R_BSP_PinAccessEnable();
    R_BSP_PinCfg(ULTRASONIC_TRIG_PIN, trig_cfg);
    R_BSP_PinCfg(ULTRASONIC_ECHO_PIN, echo_cfg);
    R_BSP_PinWrite(ULTRASONIC_TRIG_PIN, BSP_IO_LEVEL_LOW);
    R_BSP_PinAccessDisable();

    return FSP_SUCCESS;
}

fsp_err_t ultrasonic_driver_measure_cm(float * p_distance_cm, uint32_t timeout_us)
{
    uint32_t start_us = 0U;
    uint32_t pulse_start_us = 0U;
    uint32_t pulse_width_us = 0U;

    if (NULL == p_distance_cm)
    {
        return FSP_ERR_ASSERTION;
    }

    if (0U == timeout_us)
    {
        timeout_us = ULTRASONIC_DEFAULT_TIMEOUT_US;
    }

    ultrasonic_cycle_counter_enable();

    R_BSP_PinAccessEnable();
    R_BSP_PinWrite(ULTRASONIC_TRIG_PIN, BSP_IO_LEVEL_LOW);
    R_BSP_SoftwareDelay(ULTRASONIC_TRIGGER_PREPARE_US, BSP_DELAY_UNITS_MICROSECONDS);
    R_BSP_PinWrite(ULTRASONIC_TRIG_PIN, BSP_IO_LEVEL_HIGH);
    R_BSP_SoftwareDelay(ULTRASONIC_TRIGGER_PULSE_US, BSP_DELAY_UNITS_MICROSECONDS);
    R_BSP_PinWrite(ULTRASONIC_TRIG_PIN, BSP_IO_LEVEL_LOW);
    R_BSP_PinAccessDisable();

    start_us = ultrasonic_micros_now();
    while ((uint32_t) BSP_IO_LEVEL_LOW == R_BSP_PinRead(ULTRASONIC_ECHO_PIN))
    {
        if ((ultrasonic_micros_now() - start_us) > timeout_us)
        {
            return FSP_ERR_TIMEOUT;
        }
    }

    pulse_start_us = ultrasonic_micros_now();
    while ((uint32_t) BSP_IO_LEVEL_HIGH == R_BSP_PinRead(ULTRASONIC_ECHO_PIN))
    {
        if ((ultrasonic_micros_now() - pulse_start_us) > timeout_us)
        {
            return FSP_ERR_TIMEOUT;
        }
    }

    pulse_width_us = ultrasonic_micros_now() - pulse_start_us;

    *p_distance_cm = (float) pulse_width_us / 58.0F;

    return FSP_SUCCESS;
}
