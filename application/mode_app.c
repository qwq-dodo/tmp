#include "mode_app.h"

#include <stdio.h>
#include <string.h>

#include "bsp_api.h"
#include "r_ioport.h"
#include "../driver/buzzer2_driver.h"
#include "../driver/buzzer_driver.h"
#include "../driver/gps_driver.h"
#include "../driver/key_driver.h"
#include "../driver/ultrasonic_driver.h"

#define MODE_APP_LOOP_INTERVAL_MS       (50U)
#define MODE_APP_MATCH_BEEP_MS          (500U)
#define MODE_APP_ULTRASONIC_TIMEOUT_US  (30000U)
#define MODE_APP_BUZZER_ALARM_CM        (110.0F)
#define MODE_APP_GPS_BAUDRATE           (9600U)
#define MODE_APP_GPS_REPORT_INTERVAL_MS (1000U)
#define MODE_APP_GPS_REPORT_BUF_LEN     (96U)
#define MODE_APP_UART7_BAUDRATE         (115200U)
#define MODE_APP_UART7_SCI_CHANNEL      (7U)
#define MODE_APP_UART7_TXD_PIN          BSP_IO_PORT_06_PIN_13
#define MODE_APP_UART7_RXD_PIN          BSP_IO_PORT_06_PIN_14

float g_mode_app_a_cm = 0.0F;

static bool g_match_mode_enabled = false;
static bool g_anti_collision_mode_enabled = false;
static bool g_gps_alarm_enabled = false;
static uint32_t g_gps_report_elapsed_ms = 0U;
static bool g_uart7_ready = false;

typedef struct st_mode_app_uart7_timing
{
    uint8_t brr;
    uint8_t cks;
} mode_app_uart7_timing_t;

static mode_app_uart7_timing_t mode_app_uart7_calc_timing(uint32_t baudrate)
{
    mode_app_uart7_timing_t timing = {0xFFU, 0U};
    uint32_t pclka_hz = R_FSP_SystemClockHzGet(FSP_PRIV_CLOCK_PCLKA);
    uint32_t best_error = 0xFFFFFFFFU;

    if ((0U == baudrate) || (0U == pclka_hz))
    {
        return timing;
    }

    for (uint32_t cks = 0U; cks <= 3U; cks++)
    {
        uint32_t divider = 8U;
        uint32_t scaled_divider = 0U;
        uint32_t brr = 0U;
        uint32_t actual_baud = 0U;
        uint32_t error = 0U;

        for (uint32_t i = 0U; i < cks; i++)
        {
            divider *= 4U;
        }

        scaled_divider = divider * baudrate;
        if ((0U == scaled_divider) || (pclka_hz <= scaled_divider))
        {
            continue;
        }

        brr = (pclka_hz / scaled_divider) - 1U;
        if (brr > 255U)
        {
            continue;
        }

        actual_baud = pclka_hz / (divider * (brr + 1U));
        error = (actual_baud > baudrate) ? (actual_baud - baudrate) : (baudrate - actual_baud);

        if (error < best_error)
        {
            best_error = error;
            timing.brr = (uint8_t) brr;
            timing.cks = (uint8_t) cks;
        }
    }

    return timing;
}

static fsp_err_t mode_app_uart7_init(void)
{
    mode_app_uart7_timing_t timing = mode_app_uart7_calc_timing(MODE_APP_UART7_BAUDRATE);

    if (0xFFU == timing.brr)
    {
        return FSP_ERR_INVALID_ARGUMENT;
    }

    R_BSP_MODULE_START(FSP_IP_SCI, MODE_APP_UART7_SCI_CHANNEL);

    R_BSP_PinAccessEnable();
    R_BSP_PinCfg(MODE_APP_UART7_TXD_PIN,
                 (uint32_t) IOPORT_CFG_PERIPHERAL_PIN | (uint32_t) IOPORT_PERIPHERAL_SCI1_3_5_7_9);
    R_BSP_PinCfg(MODE_APP_UART7_RXD_PIN,
                 (uint32_t) IOPORT_CFG_PERIPHERAL_PIN | (uint32_t) IOPORT_PERIPHERAL_SCI1_3_5_7_9);
    R_BSP_PinAccessDisable();

    R_SCI7->SCR = 0U;
    R_SCI7->SIMR1 = 0U;
    R_SCI7->SCMR = 0U;
    R_SCI7->SEMR = (uint8_t) (R_SCI0_SEMR_BGDM_Msk | R_SCI0_SEMR_ABCS_Msk);
    R_SCI7->SMR = timing.cks;
    R_SCI7->BRR = timing.brr;

    R_BSP_SoftwareDelay(1U, BSP_DELAY_UNITS_MILLISECONDS);

    R_SCI7->SSR = 0U;
    R_SCI7->SCR = (uint8_t) R_SCI0_SCR_TE_Msk;

    g_uart7_ready = true;

    return FSP_SUCCESS;
}

static bool g_key_prev_state[KEY_DRIVER_COUNT] = {false, false, false, false};

static bool mode_app_is_key_falling_edge(key_driver_id_t key_id)
{
    uint32_t index = (uint32_t) key_id;
    bool current_pressed = key_driver_is_pressed(key_id);
    bool falling_edge = (current_pressed && (!g_key_prev_state[index]));

    g_key_prev_state[index] = current_pressed;

    return falling_edge;
}

static void mode_app_wireless_send_string(const char * p_str)
{
    uint32_t index = 0U;

    if ((NULL == p_str) || (!g_uart7_ready))
    {
        return;
    }

    while ('\0' != p_str[index])
    {
        while (0U == (R_SCI7->SSR & R_SCI0_SSR_TDRE_Msk))
        {
            ;
        }

        R_SCI7->TDR = (uint8_t) p_str[index];
        index++;
    }

    while (0U == (R_SCI7->SSR & R_SCI0_SSR_TEND_Msk))
    {
        ;
    }
}

static void mode_app_wireless_send_byte(uint8_t tx_byte)
{
    if (!g_uart7_ready)
    {
        return;
    }

    while (0U == (R_SCI7->SSR & R_SCI0_SSR_TDRE_Msk))
    {
        ;
    }

    R_SCI7->TDR = tx_byte;

    while (0U == (R_SCI7->SSR & R_SCI0_SSR_TEND_Msk))
    {
        ;
    }
}

static void mode_app_wireless_send_u32(uint32_t value)
{
    char digits[10];
    uint32_t count = 0U;

    if (0U == value)
    {
        mode_app_wireless_send_byte((uint8_t) '0');
        return;
    }

    while ((value > 0U) && (count < (uint32_t) sizeof(digits)))
    {
        digits[count] = (char) ('0' + (value % 10U));
        value /= 10U;
        count++;
    }

    while (count > 0U)
    {
        count--;
        mode_app_wireless_send_byte((uint8_t) digits[count]);
    }
}

static void mode_app_wireless_send_distance(float distance_cm)
{
    uint32_t cm_int = 0U;
    uint32_t cm_frac_1 = 0U;

    if (distance_cm < 0.0F)
    {
        distance_cm = 0.0F;
    }

    cm_int = (uint32_t) distance_cm;
    cm_frac_1 = (uint32_t) ((distance_cm - (float) cm_int) * 10.0F + 0.5F);

    if (cm_frac_1 >= 10U)
    {
        cm_frac_1 = 0U;
        cm_int += 1U;
    }

    mode_app_wireless_send_u32(cm_int);
    mode_app_wireless_send_byte((uint8_t) '.');
    mode_app_wireless_send_byte((uint8_t) ('0' + cm_frac_1));
}

static void mode_app_send_ultrasonic_report(const char * p_tag, float distance_cm)
{
    if (NULL == p_tag)
    {
        return;
    }

    mode_app_wireless_send_string("ULTRA,");
    mode_app_wireless_send_string(p_tag);
    mode_app_wireless_send_string(",CM=");
    mode_app_wireless_send_distance(distance_cm);
    mode_app_wireless_send_string("cm\r\n");
}

static void mode_app_send_gps_alarm_report(void)
{
    const gps_data_t * p_data = NULL;
    char report_buf[MODE_APP_GPS_REPORT_BUF_LEN] = {0};
    int written = 0;

    gps_driver_poll();
    if (!gps_driver_parse_latest_rmc())
    {
        return;
    }

    p_data = gps_driver_data_get();
    if ((NULL == p_data) || (!p_data->is_parse_data) || (!p_data->is_useful))
    {
        return;
    }

    written = snprintf(report_buf,
                       sizeof(report_buf),
                       "ALARM,GPS,LAT=%s%s,LON=%s%s\r\n",
                       p_data->latitude,
                       p_data->n_s,
                       p_data->longitude,
                       p_data->e_w);

    if ((written > 0) && ((uint32_t) written < sizeof(report_buf)))
    {
        mode_app_wireless_send_string(report_buf);
    }
}

static void mode_app_update_gps_alarm(void)
{
    if (!g_gps_alarm_enabled)
    {
        return;
    }

    g_gps_report_elapsed_ms += MODE_APP_LOOP_INTERVAL_MS;
    if (g_gps_report_elapsed_ms < MODE_APP_GPS_REPORT_INTERVAL_MS)
    {
        gps_driver_poll();
        return;
    }

    g_gps_report_elapsed_ms = 0U;
    mode_app_send_gps_alarm_report();
}

static fsp_err_t mode_app_capture_match_distance(void)
{
    float distance_cm = 0.0F;
    fsp_err_t err = ultrasonic_driver_measure_cm(&distance_cm, MODE_APP_ULTRASONIC_TIMEOUT_US);

    if (FSP_SUCCESS != err)
    {
        return err;
    }

    g_mode_app_a_cm = distance_cm;
    g_match_mode_enabled = true;
    mode_app_send_ultrasonic_report("MATCH", distance_cm);

    (void) buzzer_driver_beep_ms(MODE_APP_MATCH_BEEP_MS);

    return FSP_SUCCESS;
}

static void mode_app_update_anti_collision(void)
{
    float y_cm = 0.0F;

    if (!g_anti_collision_mode_enabled)
    {
        buzzer2_driver_off();
        buzzer_driver_off();
        return;
    }

    if (FSP_SUCCESS != ultrasonic_driver_measure_cm(&y_cm, MODE_APP_ULTRASONIC_TIMEOUT_US))
    {
        buzzer2_driver_off();
        buzzer_driver_off();
        return;
    }

    mode_app_send_ultrasonic_report("REALTIME", y_cm);

    if (y_cm > MODE_APP_BUZZER_ALARM_CM)
    {
        buzzer2_driver_off();
        buzzer_driver_on();
    }
    else
    {
        buzzer2_driver_off();
        buzzer_driver_off();
    }
}

fsp_err_t mode_app_init(void)
{
    fsp_err_t err = FSP_SUCCESS;

    err = key_driver_init();
    if (FSP_SUCCESS != err)
    {
        return err;
    }

    err = buzzer_driver_init();
    if (FSP_SUCCESS != err)
    {
        return err;
    }

    err = buzzer2_driver_init();
    if (FSP_SUCCESS != err)
    {
        return err;
    }

    err = ultrasonic_driver_init();
    if (FSP_SUCCESS != err)
    {
        return err;
    }

    err = mode_app_uart7_init();
    if (FSP_SUCCESS != err)
    {
        return err;
    }

    err = gps_driver_init(MODE_APP_GPS_BAUDRATE);
    if (FSP_SUCCESS != err)
    {
        return err;
    }

    for (uint32_t i = 0U; i < KEY_DRIVER_COUNT; i++)
    {
        g_key_prev_state[i] = key_driver_is_pressed((key_driver_id_t) i);
    }

    g_mode_app_a_cm = 0.0F;
    g_match_mode_enabled = false;
    g_anti_collision_mode_enabled = false;
    g_gps_alarm_enabled = false;
    g_gps_report_elapsed_ms = 0U;
    buzzer2_driver_off();
    buzzer_driver_off();

    return FSP_SUCCESS;
}

void mode_app_process_once(void)
{
    if (mode_app_is_key_falling_edge(KEY_DRIVER_ID_1))
    {
        (void) mode_app_capture_match_distance();
    }

    if (mode_app_is_key_falling_edge(KEY_DRIVER_ID_2))
    {
        g_anti_collision_mode_enabled = true;
    }

    if (mode_app_is_key_falling_edge(KEY_DRIVER_ID_3))
    {
        g_gps_alarm_enabled = true;
        g_gps_report_elapsed_ms = MODE_APP_GPS_REPORT_INTERVAL_MS;
    }

    mode_app_update_anti_collision();
    mode_app_update_gps_alarm();

    R_BSP_SoftwareDelay(MODE_APP_LOOP_INTERVAL_MS, BSP_DELAY_UNITS_MILLISECONDS);
}

bool mode_app_is_match_mode_enabled(void)
{
    return g_match_mode_enabled;
}

bool mode_app_is_anti_collision_mode_enabled(void)
{
    return g_anti_collision_mode_enabled;
}

bool mode_app_is_gps_alarm_enabled(void)
{
    return g_gps_alarm_enabled;
}
