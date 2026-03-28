#include "oled_test.h"

#include <stdio.h>

#include "bsp_api.h"
#include "oled_driver.h"

static uint32_t g_oled_test_counter = 0U;
static bool     g_oled_diag_toggle = false;

static void oled_test_draw_border(void)
{
    for (uint8_t x = 0U; x < OLED_DRIVER_WIDTH; x++)
    {
        oled_driver_draw_point(x, 0U, true);
        oled_driver_draw_point(x, (uint8_t) (OLED_DRIVER_HEIGHT - 1U), true);
    }

    for (uint8_t y = 0U; y < OLED_DRIVER_HEIGHT; y++)
    {
        oled_driver_draw_point(0U, y, true);
        oled_driver_draw_point((uint8_t) (OLED_DRIVER_WIDTH - 1U), y, true);
    }
}

fsp_err_t oled_test_init(void)
{
    fsp_err_t err = oled_driver_init();

    if (FSP_SUCCESS != err)
    {
        return err;
    }

    g_oled_diag_toggle = false;
    (void) oled_driver_set_inverse(false);
    (void) oled_driver_set_entire_display(false);

    oled_driver_clear();
    oled_test_draw_border();
    oled_driver_show_string(6U, 8U, "OLED TEST READY");
    oled_driver_show_string(6U, 24U, "I2C0 P106/P107");

    return oled_driver_update();
}

fsp_err_t oled_test_run_once(void)
{
    char line_buf[22] = {0};

    g_oled_diag_toggle = !g_oled_diag_toggle;
    if (g_oled_diag_toggle)
    {
        (void) oled_driver_set_entire_display(true);
        return FSP_SUCCESS;
    }

    (void) oled_driver_set_entire_display(false);
    g_oled_test_counter++;

    oled_driver_clear();
    oled_test_draw_border();

    oled_driver_show_string(6U, 8U, "OLED MODULE TEST");
    oled_driver_show_string(6U, 24U, "COUNT:");
    oled_driver_show_num(48U, 24U, g_oled_test_counter, 6U);

    (void) snprintf(line_buf, sizeof(line_buf), "HEX:%08lX", (unsigned long) g_oled_test_counter);
    oled_driver_show_string(6U, 40U, line_buf);

    return oled_driver_update();
}

fsp_err_t oled_test_blink(uint32_t times, uint32_t period_ms)
{
    if (0U == period_ms)
    {
        period_ms = 300U;
    }

    for (uint32_t i = 0U; i < times; i++)
    {
        oled_driver_clear();
        oled_driver_show_string(24U, 24U, "OLED ON");
        FSP_ERROR_RETURN(FSP_SUCCESS == oled_driver_update(), FSP_ERR_ABORTED);
        R_BSP_SoftwareDelay(period_ms, BSP_DELAY_UNITS_MILLISECONDS);

        oled_driver_clear();
        FSP_ERROR_RETURN(FSP_SUCCESS == oled_driver_update(), FSP_ERR_ABORTED);
        R_BSP_SoftwareDelay(period_ms, BSP_DELAY_UNITS_MILLISECONDS);
    }

    return FSP_SUCCESS;
}
