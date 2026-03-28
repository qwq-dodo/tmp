#include "uart7_test.h"

#include "bsp_api.h"
#include "r_ioport.h"

#define UART7_TEST_SCI_CHANNEL      (7U)
#define UART7_TEST_BAUDRATE         (115200U)

/* P613 as TXD7, P614 as RXD7 */
#define UART7_TEST_TXD_PIN          BSP_IO_PORT_06_PIN_13
#define UART7_TEST_RXD_PIN          BSP_IO_PORT_06_PIN_14

static bool g_uart7_ready = false;

typedef struct st_uart7_timing
{
    uint8_t brr;
    uint8_t cks;
} uart7_timing_t;

static uart7_timing_t uart7_calc_timing(uint32_t baudrate)
{
    uart7_timing_t timing = {0xFFU, 0U};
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

static void uart7_write_byte(uint8_t tx_byte)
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

fsp_err_t uart7_test_init(void)
{
    uart7_timing_t timing = uart7_calc_timing(UART7_TEST_BAUDRATE);

    if (0xFFU == timing.brr)
    {
        return FSP_ERR_INVALID_ARGUMENT;
    }

    R_BSP_MODULE_START(FSP_IP_SCI, UART7_TEST_SCI_CHANNEL);

    R_BSP_PinAccessEnable();
    R_BSP_PinCfg(UART7_TEST_TXD_PIN,
                 (uint32_t) IOPORT_CFG_PERIPHERAL_PIN | (uint32_t) IOPORT_PERIPHERAL_SCI1_3_5_7_9);
    R_BSP_PinCfg(UART7_TEST_RXD_PIN,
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

    g_uart7_ready = true;

    return FSP_SUCCESS;
}

fsp_err_t uart7_test_run_once(void)
{
    if (!g_uart7_ready)
    {
        return FSP_ERR_NOT_OPEN;
    }

    uart7_write_byte((uint8_t) '2');

    return FSP_SUCCESS;
}
