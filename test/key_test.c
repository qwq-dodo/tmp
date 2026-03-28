#include "key_test.h"

#include <stdbool.h>

#include "bsp_api.h"

#include "../driver/key_driver.h"

#define KEY_TEST_USER_LED_PIN           BSP_IO_PORT_04_PIN_00
#define KEY_TEST_USER_LED_OFF_LEVEL     BSP_IO_LEVEL_HIGH
#define KEY_TEST_USER_LED_ON_LEVEL      BSP_IO_LEVEL_LOW
#define KEY_TEST_DEFAULT_PERIOD_MS      (20U)
#define KEY_TEST_BLINK_PERIOD_MS        (300U)

typedef enum e_key_test_led_mode
{
    KEY_TEST_LED_MODE_OFF = 0,
    KEY_TEST_LED_MODE_BLINK,
    KEY_TEST_LED_MODE_ON
} key_test_led_mode_t;

static key_test_led_mode_t g_led_mode = KEY_TEST_LED_MODE_BLINK;
static uint32_t            g_blink_elapsed_ms = 0U;
static uint32_t            g_poll_period_ms = KEY_TEST_DEFAULT_PERIOD_MS;
static bool                g_led_on = false;
static bool                g_key_test_ready = false;

static void key_test_led_write(bool on)
{
    R_BSP_PinAccessEnable();
    R_BSP_PinWrite(KEY_TEST_USER_LED_PIN, on ? KEY_TEST_USER_LED_ON_LEVEL : KEY_TEST_USER_LED_OFF_LEVEL);
    R_BSP_PinAccessDisable();
}

static void key_test_update_mode_from_keys(void)
{
    if (key_driver_is_pressed(KEY_DRIVER_ID_1))
    {
        g_led_mode = KEY_TEST_LED_MODE_OFF;
    }
    else if (key_driver_is_pressed(KEY_DRIVER_ID_2))
    {
        g_led_mode = KEY_TEST_LED_MODE_BLINK;
    }
    else if (key_driver_is_pressed(KEY_DRIVER_ID_3))
    {
        g_led_mode = KEY_TEST_LED_MODE_OFF;
    }
    else if (key_driver_is_pressed(KEY_DRIVER_ID_4))
    {
        g_led_mode = KEY_TEST_LED_MODE_ON;
    }
}

fsp_err_t key_test_init(void)
{
    fsp_err_t err = key_driver_init();

    if (FSP_SUCCESS != err)
    {
        return err;
    }

    g_led_mode = KEY_TEST_LED_MODE_BLINK;
    g_blink_elapsed_ms = 0U;
    g_poll_period_ms = KEY_TEST_DEFAULT_PERIOD_MS;
    g_led_on = false;
    g_key_test_ready = true;

    key_test_led_write(g_led_on);

    return FSP_SUCCESS;
}

fsp_err_t key_test_run_once(void)
{
    if (!g_key_test_ready)
    {
        return FSP_ERR_NOT_OPEN;
    }

    key_test_update_mode_from_keys();

    if (KEY_TEST_LED_MODE_OFF == g_led_mode)
    {
        g_led_on = false;
        key_test_led_write(false);
    }
    else if (KEY_TEST_LED_MODE_ON == g_led_mode)
    {
        g_led_on = true;
        key_test_led_write(true);
    }
    else
    {
        g_blink_elapsed_ms += g_poll_period_ms;
        if (g_blink_elapsed_ms >= KEY_TEST_BLINK_PERIOD_MS)
        {
            g_blink_elapsed_ms = 0U;
            g_led_on = !g_led_on;
            key_test_led_write(g_led_on);
        }
    }

    return FSP_SUCCESS;
}

void key_test_run_loop(uint32_t period_ms)
{
    if (0U == period_ms)
    {
        period_ms = KEY_TEST_DEFAULT_PERIOD_MS;
    }

    g_poll_period_ms = period_ms;

    while (1)
    {
        (void) key_test_run_once();
        R_BSP_SoftwareDelay(period_ms, BSP_DELAY_UNITS_MILLISECONDS);
    }
}
