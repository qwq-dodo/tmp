#include "gps_driver.h"

#include <string.h>

#include "bsp_api.h"
#include "r_ioport.h"

#define GPS_SCI_CHANNEL              (9U)
#define GPS_DEFAULT_BAUDRATE         (115200U)
#define GPS_RX_SENTENCE_BUFFER_SIZE  (GPS_RAW_BUFFER_LENGTH)

#define GPS_TXD9_PIN                 BSP_IO_PORT_01_PIN_09
#define GPS_RXD9_PIN                 BSP_IO_PORT_01_PIN_10

static gps_data_t g_gps_data;
static char       g_rx_sentence[GPS_RX_SENTENCE_BUFFER_SIZE];
static uint16_t   g_rx_index = 0U;
static bool       g_gps_initialized = false;

static uint8_t gps_calc_brr(uint32_t baudrate)
{
    uint32_t pclka_hz = R_FSP_SystemClockHzGet(FSP_PRIV_CLOCK_PCLKA);
    uint32_t divider = 16U * baudrate;
    uint32_t brr = 0U;

    if ((0U == baudrate) || (0U == divider))
    {
        return 0xFFU;
    }

    if (pclka_hz <= divider)
    {
        return 0U;
    }

    brr = (pclka_hz / divider) - 1U;

    if (brr > 0xFFU)
    {
        brr = 0xFFU;
    }

    return (uint8_t) brr;
}

static void gps_copy_field(char * p_dest, uint32_t dest_size, const char * p_src, uint32_t src_len)
{
    uint32_t copy_len = src_len;

    if ((NULL == p_dest) || (NULL == p_src) || (0U == dest_size))
    {
        return;
    }

    if (copy_len >= dest_size)
    {
        copy_len = dest_size - 1U;
    }

    memset(p_dest, 0, dest_size);
    memcpy(p_dest, p_src, copy_len);
    p_dest[copy_len] = '\0';
}

static void gps_parse_byte(uint8_t rx_byte)
{
    if ('$' == (char) rx_byte)
    {
        g_rx_index = 0U;
        memset(g_rx_sentence, 0, sizeof(g_rx_sentence));
    }

    if (g_rx_index < (GPS_RX_SENTENCE_BUFFER_SIZE - 1U))
    {
        g_rx_sentence[g_rx_index++] = (char) rx_byte;
    }
    else
    {
        g_rx_index = GPS_RX_SENTENCE_BUFFER_SIZE - 1U;
    }

    if ((g_rx_index >= 6U) &&
        ('$' == g_rx_sentence[0]) &&
        ('M' == g_rx_sentence[4]) &&
        ('C' == g_rx_sentence[5]))
    {
        if ('\n' == (char) rx_byte)
        {
            memset(g_gps_data.gps_buffer, 0, sizeof(g_gps_data.gps_buffer));
            memcpy(g_gps_data.gps_buffer, g_rx_sentence, g_rx_index);
            g_gps_data.is_get_data = true;
            g_rx_index = 0U;
            memset(g_rx_sentence, 0, sizeof(g_rx_sentence));
        }
    }
}

fsp_err_t gps_driver_init(uint32_t baudrate)
{
    uint8_t brr = 0U;

    if (0U == baudrate)
    {
        baudrate = GPS_DEFAULT_BAUDRATE;
    }

    brr = gps_calc_brr(baudrate);

    R_BSP_MODULE_START(FSP_IP_SCI, GPS_SCI_CHANNEL);

    R_BSP_PinAccessEnable();
    R_BSP_PinCfg(GPS_TXD9_PIN, IOPORT_CFG_PERIPHERAL_PIN | IOPORT_PERIPHERAL_SCI1_3_5_7_9);
    R_BSP_PinCfg(GPS_RXD9_PIN, IOPORT_CFG_PERIPHERAL_PIN | IOPORT_PERIPHERAL_SCI1_3_5_7_9);
    R_BSP_PinAccessDisable();

    R_SCI9->SCR = 0U;
    R_SCI9->SIMR1 = 0U;
    R_SCI9->SCMR = 0U;
    R_SCI9->SEMR = (uint8_t) (R_SCI0_SEMR_BGDM_Msk | R_SCI0_SEMR_ABCS_Msk);
    R_SCI9->SMR = 0U;
    R_SCI9->BRR = brr;

    R_BSP_SoftwareDelay(1U, BSP_DELAY_UNITS_MILLISECONDS);

    R_SCI9->SSR = 0U;
    R_SCI9->SCR = (uint8_t) (R_SCI0_SCR_RE_Msk | R_SCI0_SCR_TE_Msk);

    gps_driver_clear();
    g_gps_initialized = true;

    return FSP_SUCCESS;
}

void gps_driver_deinit(void)
{
    R_SCI9->SCR = 0U;
    R_BSP_MODULE_STOP(FSP_IP_SCI, GPS_SCI_CHANNEL);
    g_gps_initialized = false;
}

void gps_driver_poll(void)
{
    uint8_t rx_byte = 0U;

    if (!g_gps_initialized)
    {
        return;
    }

    while (0U != (R_SCI9->SSR & R_SCI0_SSR_RDRF_Msk))
    {
        rx_byte = R_SCI9->RDR;
        gps_parse_byte(rx_byte);

        if (0U != (R_SCI9->SSR & (R_SCI0_SSR_ORER_Msk | R_SCI0_SSR_FER_Msk | R_SCI0_SSR_PER_Msk)))
        {
            R_SCI9->SSR &= (uint8_t) ~(R_SCI0_SSR_ORER_Msk | R_SCI0_SSR_FER_Msk | R_SCI0_SSR_PER_Msk);
        }
    }
}

bool gps_driver_parse_latest_rmc(void)
{
    char * p_sub_string = NULL;
    char * p_sub_string_next = NULL;
    char useful_flag = '\0';

    if (!g_gps_data.is_get_data)
    {
        return false;
    }

    g_gps_data.is_get_data = false;
    g_gps_data.is_parse_data = false;
    g_gps_data.is_useful = false;

    p_sub_string = strchr(g_gps_data.gps_buffer, ',');
    if (NULL == p_sub_string)
    {
        return false;
    }

    for (uint32_t i = 1U; i <= 6U; i++)
    {
        p_sub_string++;
        p_sub_string_next = strchr(p_sub_string, ',');
        if (NULL == p_sub_string_next)
        {
            return false;
        }

        switch (i)
        {
            case 1U:
                gps_copy_field(g_gps_data.utc_time,
                               sizeof(g_gps_data.utc_time),
                               p_sub_string,
                               (uint32_t) (p_sub_string_next - p_sub_string));
                break;

            case 2U:
                useful_flag = *p_sub_string;
                break;

            case 3U:
                gps_copy_field(g_gps_data.latitude,
                               sizeof(g_gps_data.latitude),
                               p_sub_string,
                               (uint32_t) (p_sub_string_next - p_sub_string));
                break;

            case 4U:
                gps_copy_field(g_gps_data.n_s,
                               sizeof(g_gps_data.n_s),
                               p_sub_string,
                               (uint32_t) (p_sub_string_next - p_sub_string));
                break;

            case 5U:
                gps_copy_field(g_gps_data.longitude,
                               sizeof(g_gps_data.longitude),
                               p_sub_string,
                               (uint32_t) (p_sub_string_next - p_sub_string));
                break;

            case 6U:
                gps_copy_field(g_gps_data.e_w,
                               sizeof(g_gps_data.e_w),
                               p_sub_string,
                               (uint32_t) (p_sub_string_next - p_sub_string));
                break;

            default:
                break;
        }

        p_sub_string = p_sub_string_next;
    }

    g_gps_data.is_parse_data = true;
    g_gps_data.is_useful = ('A' == useful_flag);

    return true;
}

void gps_driver_clear(void)
{
    memset(&g_gps_data, 0, sizeof(g_gps_data));
    memset(g_rx_sentence, 0, sizeof(g_rx_sentence));
    g_rx_index = 0U;
}

const gps_data_t * gps_driver_data_get(void)
{
    return &g_gps_data;
}
