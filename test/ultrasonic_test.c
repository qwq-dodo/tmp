#include "ultrasonic_test.h"

#include "bsp_api.h"
#include "r_ioport.h"

#include "../driver/buzzer2_driver.h"
#include "../driver/buzzer_driver.h"
#include "../driver/ultrasonic_driver.h"

#define ULTRASONIC_TEST_SCI_CHANNEL        (7U)
#define ULTRASONIC_TEST_BAUDRATE           (115200U)
#define ULTRASONIC_TEST_DEFAULT_PERIOD_MS  (500U)
#define ULTRASONIC_TEST_TIMEOUT_US         (30000U)
#define ULTRASONIC_TEST_ALARM_CM           (110.0F)

#define ULTRASONIC_TEST_TXD7_PIN           BSP_IO_PORT_06_PIN_13
#define ULTRASONIC_TEST_RXD7_PIN           BSP_IO_PORT_06_PIN_14

static bool g_ultrasonic_test_serial_ready = false;

typedef struct st_ultrasonic_uart_timing
{
    uint8_t brr;
    uint8_t cks;
} ultrasonic_uart_timing_t;

static ultrasonic_uart_timing_t ultrasonic_test_calc_timing(uint32_t baudrate)
{
    ultrasonic_uart_timing_t timing = {0xFFU, 0U};
    uint32_t pclka_hz = R_FSP_SystemClockHzGet(FSP_PRIV_CLOCK_PCLKA);
    uint32_t best_error = 0xFFFFFFFFU;

    if ((0U == baudrate) || (0U == pclka_hz))
    {
        return timing;
    }

    for (uint32_t cks = 0U; cks <= 3U; cks++)
    {
        /* BGDM=1 and ABCS=1 -> base clock divider is 8. */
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

static void ultrasonic_test_uart_write_string(const char * p_str)
{
    uint32_t index = 0U;

    if ((NULL == p_str) || (!g_ultrasonic_test_serial_ready))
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

static void ultrasonic_test_uart_write_byte(uint8_t tx_byte)
{
    if (!g_ultrasonic_test_serial_ready)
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

static void ultrasonic_test_uart_write_u32(uint32_t value)
{
    char digits[10];
    uint32_t count = 0U;

    if (0U == value)
    {
        ultrasonic_test_uart_write_byte((uint8_t) '0');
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
        ultrasonic_test_uart_write_byte((uint8_t) digits[count]);
    }
}

static void ultrasonic_test_uart_write_distance(float distance_cm)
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

    ultrasonic_test_uart_write_string("DIST=");
    ultrasonic_test_uart_write_u32(cm_int);
    ultrasonic_test_uart_write_byte((uint8_t) '.');
    ultrasonic_test_uart_write_byte((uint8_t) ('0' + cm_frac_1));
    ultrasonic_test_uart_write_string("cm\r\n");
}

static fsp_err_t ultrasonic_test_uart_init(void)
{
    ultrasonic_uart_timing_t timing = ultrasonic_test_calc_timing(ULTRASONIC_TEST_BAUDRATE);

    if (0xFFU == timing.brr)
    {
        return FSP_ERR_INVALID_ARGUMENT;
    }

    R_BSP_MODULE_START(FSP_IP_SCI, ULTRASONIC_TEST_SCI_CHANNEL);

    R_BSP_PinAccessEnable();
    R_BSP_PinCfg(ULTRASONIC_TEST_TXD7_PIN,
                 (uint32_t) IOPORT_CFG_PERIPHERAL_PIN | (uint32_t) IOPORT_PERIPHERAL_SCI1_3_5_7_9);
    R_BSP_PinCfg(ULTRASONIC_TEST_RXD7_PIN,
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

    g_ultrasonic_test_serial_ready = true;

    return FSP_SUCCESS;
}

fsp_err_t ultrasonic_test_init(void)
{
    fsp_err_t err = FSP_SUCCESS;

    err = ultrasonic_driver_init();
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

    buzzer2_driver_off();
    buzzer_driver_off();

    err = ultrasonic_test_uart_init();
    if (FSP_SUCCESS != err)
    {
        return err;
    }

    ultrasonic_test_uart_write_string("UART7 ultrasonic distance output\r\n");

    return FSP_SUCCESS;
}

fsp_err_t ultrasonic_test_run_once(void)
{
    fsp_err_t err = FSP_SUCCESS;
    float distance_cm = 0.0F;

    if (!g_ultrasonic_test_serial_ready)
    {
        return FSP_ERR_NOT_OPEN;
    }

    err = ultrasonic_driver_measure_cm(&distance_cm, ULTRASONIC_TEST_TIMEOUT_US);
    if (FSP_SUCCESS != err)
    {
        buzzer2_driver_off();
        buzzer_driver_off();
        ultrasonic_test_uart_write_string("DIST=TIMEOUT\r\n");
        return err;
    }

    if (distance_cm > ULTRASONIC_TEST_ALARM_CM)
    {
        buzzer2_driver_off();
        buzzer_driver_on();
    }
    else
    {
        buzzer2_driver_off();
        buzzer_driver_off();
    }

    ultrasonic_test_uart_write_distance(distance_cm);

    return FSP_SUCCESS;
}

void ultrasonic_test_run_loop(uint32_t period_ms)
{
    if (0U == period_ms)
    {
        period_ms = ULTRASONIC_TEST_DEFAULT_PERIOD_MS;
    }

    while (1)
    {
        (void) ultrasonic_test_run_once();
        R_BSP_SoftwareDelay(period_ms, BSP_DELAY_UNITS_MILLISECONDS);
    }
}
