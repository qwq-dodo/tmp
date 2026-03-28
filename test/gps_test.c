#include "gps_test.h"

#include "bsp_api.h"
#include "r_ioport.h"

#include "../driver/gps_driver.h"

#define GPS_TEST_UART7_SCI_CHANNEL       (7U)
#define GPS_TEST_UART7_BAUDRATE          (115200U)
#define GPS_TEST_GPS_BAUDRATE            (115200U)
#define GPS_TEST_DEFAULT_PERIOD_MS       (20U)

/* P613 as TXD7, P614 as RXD7 */
#define GPS_TEST_TXD7_PIN                BSP_IO_PORT_06_PIN_13
#define GPS_TEST_RXD7_PIN                BSP_IO_PORT_06_PIN_14

static bool g_gps_test_uart_ready = false;

typedef struct st_gps_test_uart_timing
{
    uint8_t brr;
    uint8_t cks;
} gps_test_uart_timing_t;

static gps_test_uart_timing_t gps_test_uart_calc_timing(uint32_t baudrate)
{
    gps_test_uart_timing_t timing = {0xFFU, 0U};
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

static void gps_test_uart_write_byte(uint8_t tx_byte)
{
    if (!g_gps_test_uart_ready)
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

static void gps_test_uart_write_string(const char * p_str)
{
    uint32_t index = 0U;

    if ((NULL == p_str) || (!g_gps_test_uart_ready))
    {
        return;
    }

    while ('\0' != p_str[index])
    {
        gps_test_uart_write_byte((uint8_t) p_str[index]);
        index++;
    }
}

static void gps_test_uart_write_u32(uint32_t value)
{
    char digits[10];
    uint32_t count = 0U;

    if (!g_gps_test_uart_ready)
    {
        return;
    }

    if (0U == value)
    {
        gps_test_uart_write_byte((uint8_t) '0');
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
        gps_test_uart_write_byte((uint8_t) digits[count]);
    }
}

static fsp_err_t gps_test_uart7_init(void)
{
    gps_test_uart_timing_t timing = gps_test_uart_calc_timing(GPS_TEST_UART7_BAUDRATE);

    if (0xFFU == timing.brr)
    {
        return FSP_ERR_INVALID_ARGUMENT;
    }

    R_BSP_MODULE_START(FSP_IP_SCI, GPS_TEST_UART7_SCI_CHANNEL);

    R_BSP_PinAccessEnable();
    R_BSP_PinCfg(GPS_TEST_TXD7_PIN,
                 (uint32_t) IOPORT_CFG_PERIPHERAL_PIN | (uint32_t) IOPORT_PERIPHERAL_SCI1_3_5_7_9);
    R_BSP_PinCfg(GPS_TEST_RXD7_PIN,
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
    R_SCI7->SCR = (uint8_t) (R_SCI0_SCR_TE_Msk);

    g_gps_test_uart_ready = true;

    return FSP_SUCCESS;
}

fsp_err_t gps_test_init(void)
{
    fsp_err_t err = FSP_SUCCESS;

    err = gps_driver_init(GPS_TEST_GPS_BAUDRATE);
    if (FSP_SUCCESS != err)
    {
        return err;
    }

    err = gps_test_uart7_init();
    if (FSP_SUCCESS != err)
    {
        return err;
    }

    gps_test_uart_write_string("UART7 GPS output ready\r\n");

    return FSP_SUCCESS;
}

fsp_err_t gps_test_run_once(void)
{
    const gps_data_t * p_data = NULL;

    if (!g_gps_test_uart_ready)
    {
        return FSP_ERR_NOT_OPEN;
    }

    gps_driver_poll();

    if (!gps_driver_parse_latest_rmc())
    {
        return FSP_SUCCESS;
    }

    p_data = gps_driver_data_get();
    if (NULL == p_data)
    {
        return FSP_ERR_ASSERTION;
    }

    gps_test_uart_write_string("RMC: ");
    gps_test_uart_write_string(p_data->gps_buffer);

    gps_test_uart_write_string("UTC=");
    gps_test_uart_write_string(p_data->utc_time);
    gps_test_uart_write_string(" LAT=");
    gps_test_uart_write_string(p_data->latitude);
    gps_test_uart_write_string(p_data->n_s);
    gps_test_uart_write_string(" LON=");
    gps_test_uart_write_string(p_data->longitude);
    gps_test_uart_write_string(p_data->e_w);
    gps_test_uart_write_string(" VALID=");
    gps_test_uart_write_string(p_data->is_useful ? "A" : "V");
    gps_test_uart_write_string("\r\n");

    return FSP_SUCCESS;
}

void gps_test_run_loop(uint32_t period_ms)
{
    if (0U == period_ms)
    {
        period_ms = GPS_TEST_DEFAULT_PERIOD_MS;
    }

    while (1)
    {
        (void) gps_test_run_once();
        R_BSP_SoftwareDelay(period_ms, BSP_DELAY_UNITS_MILLISECONDS);
    }
}

void gps_test_report_init_error(fsp_err_t err)
{
    if (!g_gps_test_uart_ready)
    {
        if (FSP_SUCCESS != gps_test_uart7_init())
        {
            return;
        }
    }

    gps_test_uart_write_string("GPS INIT ERR=");
    gps_test_uart_write_u32((uint32_t) err);
    gps_test_uart_write_string("\r\n");
}
