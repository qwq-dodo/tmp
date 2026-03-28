#include "hal_data.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "../test/ultrasonic_test.h"

#define USER_LED_PIN                 BSP_IO_PORT_04_PIN_00
#define USER_LED_OFF_LEVEL           BSP_IO_LEVEL_HIGH
#define USER_LED_ON_LEVEL            BSP_IO_LEVEL_LOW
#define LED_BLINK_PERIOD_MS          (300U)

#define OLED_WIDTH                   (128U)
#define OLED_HEIGHT                  (64U)
#define OLED_PAGE_COUNT              (8U)
#define OLED_CONTROL_CMD             (0x00U)
#define OLED_CONTROL_DATA            (0x40U)
#define OLED_I2C_CHANNEL             (0U)
#define OLED_I2C_TARGET_BPS          (400000U)
#define OLED_I2C_TIMEOUT_CYCLES      (200000U)
#define OLED_DATA_CHUNK_SIZE         (16U)

static bsp_io_port_pin_t g_oled_scl_pin = BSP_IO_PORT_01_PIN_06;
static bsp_io_port_pin_t g_oled_sda_pin = BSP_IO_PORT_01_PIN_07;
static uint8_t g_oled_i2c_addr_write = 0x78U;

typedef struct st_oled_pin_pair
{
    bsp_io_port_pin_t scl;
    bsp_io_port_pin_t sda;
} oled_pin_pair_t;

static const oled_pin_pair_t g_oled_pin_candidates[] =
{
    {BSP_IO_PORT_01_PIN_06, BSP_IO_PORT_01_PIN_07},
    {BSP_IO_PORT_02_PIN_06, BSP_IO_PORT_02_PIN_07},
    {BSP_IO_PORT_02_PIN_05, BSP_IO_PORT_02_PIN_04}
};

static const uint8_t g_oled_addr_candidates[] =
{
    0x78U,
    0x7AU
};

static bool iic0_write_bytes(uint8_t const * p_data, uint32_t length);

typedef enum e_oled_probe_status
{
    OLED_PROBE_OK = 0,
    OLED_PROBE_PIN_NO_ACK,
    OLED_PROBE_ADDR_NO_ACK,
    OLED_PROBE_INIT_FAIL
} oled_probe_status_t;

static void led_set(bool on)
{
    R_BSP_PinAccessEnable();
    R_BSP_PinWrite(USER_LED_PIN, on ? USER_LED_ON_LEVEL : USER_LED_OFF_LEVEL);
    R_BSP_PinAccessDisable();
}

static void led_blink_code(uint8_t code)
{
    if (0U == code)
    {
        code = 1U;
    }

    for (uint8_t i = 0U; i < code; i++)
    {
        led_set(true);
        R_BSP_SoftwareDelay(120U, BSP_DELAY_UNITS_MILLISECONDS);
        led_set(false);
        R_BSP_SoftwareDelay(180U, BSP_DELAY_UNITS_MILLISECONDS);
    }

    R_BSP_SoftwareDelay(800U, BSP_DELAY_UNITS_MILLISECONDS);
}

static uint8_t g_oled_fb[OLED_PAGE_COUNT][OLED_WIDTH];

/* 6x8 ASCII font table (0x20~0x7E). We scale it to 8x16 at draw time. */
static const uint8_t g_font6x8[][6] =
{
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
    {0x00, 0x00, 0x00, 0x2F, 0x00, 0x00},
    {0x00, 0x00, 0x07, 0x00, 0x07, 0x00},
    {0x00, 0x14, 0x7F, 0x14, 0x7F, 0x14},
    {0x00, 0x24, 0x2A, 0x7F, 0x2A, 0x12},
    {0x00, 0x23, 0x13, 0x08, 0x64, 0x62},
    {0x00, 0x36, 0x49, 0x55, 0x22, 0x50},
    {0x00, 0x00, 0x00, 0x07, 0x00, 0x00},
    {0x00, 0x00, 0x1C, 0x22, 0x41, 0x00},
    {0x00, 0x00, 0x41, 0x22, 0x1C, 0x00},
    {0x00, 0x14, 0x08, 0x3E, 0x08, 0x14},
    {0x00, 0x08, 0x08, 0x3E, 0x08, 0x08},
    {0x00, 0x00, 0x00, 0xA0, 0x60, 0x00},
    {0x00, 0x08, 0x08, 0x08, 0x08, 0x08},
    {0x00, 0x00, 0x60, 0x60, 0x00, 0x00},
    {0x00, 0x20, 0x10, 0x08, 0x04, 0x02},
    {0x00, 0x3E, 0x51, 0x49, 0x45, 0x3E},
    {0x00, 0x00, 0x42, 0x7F, 0x40, 0x00},
    {0x00, 0x42, 0x61, 0x51, 0x49, 0x46},
    {0x00, 0x21, 0x41, 0x45, 0x4B, 0x31},
    {0x00, 0x18, 0x14, 0x12, 0x7F, 0x10},
    {0x00, 0x27, 0x45, 0x45, 0x45, 0x39},
    {0x00, 0x3C, 0x4A, 0x49, 0x49, 0x30},
    {0x00, 0x01, 0x71, 0x09, 0x05, 0x03},
    {0x00, 0x36, 0x49, 0x49, 0x49, 0x36},
    {0x00, 0x06, 0x49, 0x49, 0x29, 0x1E},
    {0x00, 0x00, 0x36, 0x36, 0x00, 0x00},
    {0x00, 0x00, 0x56, 0x36, 0x00, 0x00},
    {0x00, 0x08, 0x14, 0x22, 0x41, 0x00},
    {0x00, 0x14, 0x14, 0x14, 0x14, 0x14},
    {0x00, 0x00, 0x41, 0x22, 0x14, 0x08},
    {0x00, 0x02, 0x01, 0x51, 0x09, 0x06},
    {0x00, 0x3E, 0x49, 0x55, 0x59, 0x2E},
    {0x00, 0x7C, 0x12, 0x11, 0x12, 0x7C},
    {0x00, 0x7F, 0x49, 0x49, 0x49, 0x36},
    {0x00, 0x3E, 0x41, 0x41, 0x41, 0x22},
    {0x00, 0x7F, 0x41, 0x41, 0x22, 0x1C},
    {0x00, 0x7F, 0x49, 0x49, 0x49, 0x41},
    {0x00, 0x7F, 0x09, 0x09, 0x09, 0x01},
    {0x00, 0x3E, 0x41, 0x49, 0x49, 0x7A},
    {0x00, 0x7F, 0x08, 0x08, 0x08, 0x7F},
    {0x00, 0x00, 0x41, 0x7F, 0x41, 0x00},
    {0x00, 0x20, 0x40, 0x41, 0x3F, 0x01},
    {0x00, 0x7F, 0x08, 0x14, 0x22, 0x41},
    {0x00, 0x7F, 0x40, 0x40, 0x40, 0x40},
    {0x00, 0x7F, 0x02, 0x0C, 0x02, 0x7F},
    {0x00, 0x7F, 0x04, 0x08, 0x10, 0x7F},
    {0x00, 0x3E, 0x41, 0x41, 0x41, 0x3E},
    {0x00, 0x7F, 0x09, 0x09, 0x09, 0x06},
    {0x00, 0x3E, 0x41, 0x51, 0x21, 0x5E},
    {0x00, 0x7F, 0x09, 0x19, 0x29, 0x46},
    {0x00, 0x46, 0x49, 0x49, 0x49, 0x31},
    {0x00, 0x01, 0x01, 0x7F, 0x01, 0x01},
    {0x00, 0x3F, 0x40, 0x40, 0x40, 0x3F},
    {0x00, 0x1F, 0x20, 0x40, 0x20, 0x1F},
    {0x00, 0x3F, 0x40, 0x38, 0x40, 0x3F},
    {0x00, 0x63, 0x14, 0x08, 0x14, 0x63},
    {0x00, 0x07, 0x08, 0x70, 0x08, 0x07},
    {0x00, 0x61, 0x51, 0x49, 0x45, 0x43},
    {0x00, 0x00, 0x7F, 0x41, 0x41, 0x00},
    {0x00, 0x02, 0x04, 0x08, 0x10, 0x20},
    {0x00, 0x00, 0x41, 0x41, 0x7F, 0x00},
    {0x00, 0x04, 0x02, 0x01, 0x02, 0x04},
    {0x00, 0x40, 0x40, 0x40, 0x40, 0x40},
    {0x00, 0x00, 0x01, 0x02, 0x04, 0x00},
    {0x00, 0x20, 0x54, 0x54, 0x54, 0x78},
    {0x00, 0x7F, 0x48, 0x44, 0x44, 0x38},
    {0x00, 0x38, 0x44, 0x44, 0x44, 0x20},
    {0x00, 0x38, 0x44, 0x44, 0x48, 0x7F},
    {0x00, 0x38, 0x54, 0x54, 0x54, 0x18},
    {0x00, 0x08, 0x7E, 0x09, 0x01, 0x02},
    {0x00, 0x18, 0xA4, 0xA4, 0xA4, 0x7C},
    {0x00, 0x7F, 0x08, 0x04, 0x04, 0x78},
    {0x00, 0x00, 0x44, 0x7D, 0x40, 0x00},
    {0x00, 0x40, 0x80, 0x84, 0x7D, 0x00},
    {0x00, 0x7F, 0x10, 0x28, 0x44, 0x00},
    {0x00, 0x00, 0x41, 0x7F, 0x40, 0x00},
    {0x00, 0x7C, 0x04, 0x18, 0x04, 0x78},
    {0x00, 0x7C, 0x08, 0x04, 0x04, 0x78},
    {0x00, 0x38, 0x44, 0x44, 0x44, 0x38},
    {0x00, 0xFC, 0x24, 0x24, 0x24, 0x18},
    {0x00, 0x18, 0x24, 0x24, 0x18, 0xFC},
    {0x00, 0x7C, 0x08, 0x04, 0x04, 0x08},
    {0x00, 0x48, 0x54, 0x54, 0x54, 0x20},
    {0x00, 0x04, 0x3F, 0x44, 0x40, 0x20},
    {0x00, 0x3C, 0x40, 0x40, 0x20, 0x7C},
    {0x00, 0x1C, 0x20, 0x40, 0x20, 0x1C},
    {0x00, 0x3C, 0x40, 0x30, 0x40, 0x3C},
    {0x00, 0x44, 0x28, 0x10, 0x28, 0x44},
    {0x00, 0x1C, 0xA0, 0xA0, 0xA0, 0x7C},
    {0x00, 0x44, 0x64, 0x54, 0x4C, 0x44},
    {0x00, 0x00, 0x08, 0x7F, 0x41, 0x00},
    {0x00, 0x00, 0x00, 0x7F, 0x00, 0x00},
    {0x00, 0x00, 0x41, 0x7F, 0x08, 0x00},
    {0x00, 0x08, 0x04, 0x08, 0x10, 0x08}
};

static bool iic0_wait_bus_free(void)
{
    for (uint32_t i = 0U; i < OLED_I2C_TIMEOUT_CYCLES; i++)
    {
        if (0U == R_IIC0->ICCR2_b.BBSY)
        {
            return true;
        }
    }

    return false;
}

static bool iic0_wait_tdre_or_nack(void)
{
    for (uint32_t i = 0U; i < OLED_I2C_TIMEOUT_CYCLES; i++)
    {
        if (0U != R_IIC0->ICSR2_b.NACKF)
        {
            return false;
        }

        if (0U != R_IIC0->ICSR2_b.TDRE)
        {
            return true;
        }
    }

    return false;
}

static bool iic0_wait_tend_or_nack(void)
{
    for (uint32_t i = 0U; i < OLED_I2C_TIMEOUT_CYCLES; i++)
    {
        if (0U != R_IIC0->ICSR2_b.NACKF)
        {
            return false;
        }

        if (0U != R_IIC0->ICSR2_b.TEND)
        {
            return true;
        }
    }

    return false;
}

static bool iic0_wait_stop(void)
{
    for (uint32_t i = 0U; i < OLED_I2C_TIMEOUT_CYCLES; i++)
    {
        if (0U != R_IIC0->ICSR2_b.STOP)
        {
            return true;
        }
    }

    return false;
}

static bool iic0_wait_start(void)
{
    for (uint32_t i = 0U; i < OLED_I2C_TIMEOUT_CYCLES; i++)
    {
        if (0U != R_IIC0->ICSR2_b.START)
        {
            return true;
        }
    }

    return false;
}

static fsp_err_t iic0_init_400k(bsp_io_port_pin_t scl_pin, bsp_io_port_pin_t sda_pin)
{
    uint32_t pin_cfg = IOPORT_CFG_PULLUP_ENABLE |
                       IOPORT_CFG_NMOS_ENABLE |
                       IOPORT_CFG_DRIVE_MID_IIC |
                       IOPORT_CFG_PERIPHERAL_PIN |
                       (uint32_t) IOPORT_PERIPHERAL_IIC;

    R_BSP_PinAccessEnable();
    R_BSP_PinCfg(scl_pin, pin_cfg);
    R_BSP_PinCfg(sda_pin, pin_cfg);
    R_BSP_PinAccessDisable();

    R_BSP_MODULE_START(FSP_IP_IIC, OLED_I2C_CHANNEL);

    R_IIC0->ICCR1 = 0U;
    R_IIC0->ICCR1_b.IICRST = 1U;
    R_IIC0->ICCR1_b.ICE = 1U;

    uint32_t pclkb_hz = R_FSP_SystemClockHzGet(FSP_PRIV_CLOCK_PCLKB);
    uint8_t cks = 0U;
    uint32_t divisor = 1U;
    while ((cks < 7U) && ((pclkb_hz / (divisor * 64U)) > OLED_I2C_TARGET_BPS))
    {
        cks++;
        divisor <<= 1;
    }

    uint32_t scl_cycles = pclkb_hz / (OLED_I2C_TARGET_BPS * divisor);
    if (scl_cycles < 20U)
    {
        scl_cycles = 20U;
    }

    uint32_t br = (scl_cycles / 2U) - 1U;
    if (br < 8U)
    {
        br = 8U;
    }
    if (br > 31U)
    {
        br = 31U;
    }

    R_IIC0->ICMR1 = (uint8_t) ((((uint32_t) cks) << 4) | 0x07U);
    R_IIC0->ICMR2 = 0x00U;
    R_IIC0->ICMR3 = 0x00U;
    R_IIC0->ICFER = 0x60U;
    R_IIC0->ICBRL = (uint8_t) br;
    R_IIC0->ICBRH = (uint8_t) br;
    R_IIC0->ICIER = 0x00U;
    R_IIC0->ICSER = 0x00U;
    R_IIC0->ICSR2 = 0x00U;

    R_IIC0->ICCR1_b.IICRST = 0U;

    return FSP_SUCCESS;
}

static bool iic0_probe_address(uint8_t write_addr)
{
    return iic0_write_bytes(&write_addr, 1U);
}

static bool iic0_write_bytes(uint8_t const * p_data, uint32_t length)
{
    if ((NULL == p_data) || (0U == length))
    {
        return false;
    }

    if (!iic0_wait_bus_free())
    {
        return false;
    }

    R_IIC0->ICSR2 = 0x00U;
    R_IIC0->ICCR2_b.MST = 1U;
    R_IIC0->ICCR2_b.TRS = 1U;
    R_IIC0->ICCR2_b.ST = 1U;

    if (!iic0_wait_start())
    {
        return false;
    }
    R_IIC0->ICSR2_b.START = 0U;

    for (uint32_t i = 0U; i < length; i++)
    {
        if (!iic0_wait_tdre_or_nack())
        {
            R_IIC0->ICCR2_b.SP = 1U;
            return false;
        }

        R_IIC0->ICDRT = p_data[i];
    }

    if (!iic0_wait_tend_or_nack())
    {
        R_IIC0->ICCR2_b.SP = 1U;
        return false;
    }

    R_IIC0->ICCR2_b.SP = 1U;
    if (!iic0_wait_stop())
    {
        return false;
    }

    R_IIC0->ICSR2_b.STOP = 0U;
    R_IIC0->ICSR2_b.NACKF = 0U;

    return true;
}

static bool oled_send_cmd(uint8_t cmd)
{
    uint8_t tx[3] = {g_oled_i2c_addr_write, OLED_CONTROL_CMD, cmd};
    return iic0_write_bytes(tx, sizeof(tx));
}

static bool oled_send_data(uint8_t const * p_data, uint32_t len)
{
    uint8_t tx[2 + OLED_DATA_CHUNK_SIZE];

    if (NULL == p_data)
    {
        return false;
    }

    while (len > 0U)
    {
        uint32_t chunk = (len > OLED_DATA_CHUNK_SIZE) ? OLED_DATA_CHUNK_SIZE : len;
        tx[0] = g_oled_i2c_addr_write;
        tx[1] = OLED_CONTROL_DATA;
        memcpy(&tx[2], p_data, chunk);

        if (!iic0_write_bytes(tx, chunk + 2U))
        {
            return false;
        }

        p_data += chunk;
        len -= chunk;
    }

    return true;
}

static bool oled_set_page_col(uint8_t page, uint8_t col)
{
    return oled_send_cmd((uint8_t) (0xB0U | (page & 0x07U))) &&
           oled_send_cmd((uint8_t) (0x00U | (col & 0x0FU))) &&
           oled_send_cmd((uint8_t) (0x10U | ((col >> 4) & 0x0FU)));
}

static bool oled_refresh_full(void)
{
    for (uint8_t page = 0U; page < OLED_PAGE_COUNT; page++)
    {
        if (!oled_set_page_col(page, 0U))
        {
            return false;
        }

        if (!oled_send_data(g_oled_fb[page], OLED_WIDTH))
        {
            return false;
        }
    }

    return true;
}

static bool oled_init(void)
{
    static const uint8_t init_seq[] =
    {
        0xAE, 0xD5, 0x80, 0xA8, 0x3F, 0xD3, 0x00, 0x40,
        0x8D, 0x14, 0x20, 0x00, 0xA1, 0xC8, 0xDA, 0x12,
        0x81, 0xCF, 0xD9, 0xF1, 0xDB, 0x40, 0xA4, 0xA6,
        0xAF
    };

    R_BSP_SoftwareDelay(100U, BSP_DELAY_UNITS_MILLISECONDS);

    for (uint32_t i = 0U; i < sizeof(init_seq); i++)
    {
        if (!oled_send_cmd(init_seq[i]))
        {
            return false;
        }
    }

    return true;
}

static bool iic0_probe_any_non_target_device(void)
{
    for (uint8_t addr_7bit = 0x08U; addr_7bit <= 0x77U; addr_7bit++)
    {
        uint8_t write_addr = (uint8_t) (addr_7bit << 1);
        bool is_target_addr = false;

        for (uint32_t i = 0U; i < (sizeof(g_oled_addr_candidates) / sizeof(g_oled_addr_candidates[0])); i++)
        {
            if (write_addr == g_oled_addr_candidates[i])
            {
                is_target_addr = true;
                break;
            }
        }

        if (is_target_addr)
        {
            continue;
        }

        if (iic0_probe_address(write_addr))
        {
            return true;
        }
    }

    return false;
}

static oled_probe_status_t oled_try_probe_and_init(void)
{
    bool any_non_target_device_found = false;

    for (uint32_t i = 0U; i < (sizeof(g_oled_pin_candidates) / sizeof(g_oled_pin_candidates[0])); i++)
    {
        bsp_io_port_pin_t test_scl = g_oled_pin_candidates[i].scl;
        bsp_io_port_pin_t test_sda = g_oled_pin_candidates[i].sda;

        if (FSP_SUCCESS != iic0_init_400k(test_scl, test_sda))
        {
            continue;
        }

        for (uint32_t j = 0U; j < (sizeof(g_oled_addr_candidates) / sizeof(g_oled_addr_candidates[0])); j++)
        {
            uint8_t test_addr = g_oled_addr_candidates[j];
            if (!iic0_probe_address(test_addr))
            {
                continue;
            }

            g_oled_scl_pin = test_scl;
            g_oled_sda_pin = test_sda;
            g_oled_i2c_addr_write = test_addr;

            if (oled_init())
            {
                return OLED_PROBE_OK;
            }

            return OLED_PROBE_INIT_FAIL;
        }

        if (iic0_probe_any_non_target_device())
        {
            any_non_target_device_found = true;
        }
    }

    return any_non_target_device_found ? OLED_PROBE_ADDR_NO_ACK : OLED_PROBE_PIN_NO_ACK;
}

static bool oled_clear(void)
{
    memset(g_oled_fb, 0, sizeof(g_oled_fb));
    return oled_refresh_full();
}

static void oled_show_char_8x16(uint8_t x, uint8_t y, char ch)
{
    if ((x > (OLED_WIDTH - 8U)) || (y > (OLED_HEIGHT - 16U)))
    {
        return;
    }

    uint8_t page = (uint8_t) (y / 8U);
    if (page >= (OLED_PAGE_COUNT - 1U))
    {
        return;
    }

    if ((ch < 0x20) || (ch > 0x7E))
    {
        ch = '?';
    }

    uint8_t const * p_glyph = g_font6x8[(uint8_t) ch - 0x20U];

    for (uint8_t col = 0U; col < 8U; col++)
    {
        uint8_t src_col = (col < 6U) ? p_glyph[col] : 0U;
        uint8_t upper = 0U;
        uint8_t lower = 0U;

        for (uint8_t row = 0U; row < 16U; row++)
        {
            uint8_t src_row = (uint8_t) (row >> 1);
            bool pixel_on = (0U != (src_col & (uint8_t) (1U << src_row)));
            if (pixel_on)
            {
                if (row < 8U)
                {
                    upper |= (uint8_t) (1U << row);
                }
                else
                {
                    lower |= (uint8_t) (1U << (row - 8U));
                }
            }
        }

        g_oled_fb[page][x + col] = upper;
        g_oled_fb[page + 1U][x + col] = lower;
    }
}

static void oled_show_string_8x16(uint8_t x, uint8_t y, char const * p_str)
{
    if (NULL == p_str)
    {
        return;
    }

    uint8_t draw_x = x;
    while (*p_str)
    {
        if (draw_x > (OLED_WIDTH - 8U))
        {
            break;
        }

        oled_show_char_8x16(draw_x, y, *p_str);
        draw_x = (uint8_t) (draw_x + 8U);
        p_str++;
    }
}

#if (1 == BSP_MULTICORE_PROJECT) && BSP_TZ_SECURE_BUILD
bsp_ipc_semaphore_handle_t g_core_start_semaphore =
{
    .semaphore_num = 0
};
#endif

/*******************************************************************************************************************//**
 * main() is generated by the RA Configuration editor and is used to generate threads if an RTOS is used.  This function
 * is called by main() when no RTOS is used.
 **********************************************************************************************************************/
void hal_entry(void)
{
    /* User LED on P400 is active-low on this board. */
    R_BSP_PinAccessEnable();
    R_BSP_PinWrite(USER_LED_PIN, USER_LED_OFF_LEVEL);
    R_BSP_PinAccessDisable();

    /* Wake up 2nd core if this is first core and we are inside a multicore project. */
#if (0 == _RA_CORE) && (1 == BSP_MULTICORE_PROJECT) && !BSP_TZ_NONSECURE_BUILD

#if BSP_TZ_SECURE_BUILD
    /* Take semaphore so 2nd core can clear it */
    R_BSP_IpcSemaphoreTake(&g_core_start_semaphore);
#endif

    R_BSP_SecondaryCoreStart();

#if BSP_TZ_SECURE_BUILD
    /* Wait for 2nd core to start and clear semaphore */
    while(FSP_ERR_IN_USE == R_BSP_IpcSemaphoreTake(&g_core_start_semaphore))
    {
        ;
    }
#endif
#endif

#if (1 == _RA_CORE) && (1 == BSP_MULTICORE_PROJECT) && BSP_TZ_SECURE_BUILD
    /* Signal to 1st core that 2nd core has started */
    R_BSP_IpcSemaphoreGive(&g_core_start_semaphore);
#endif

#if BSP_TZ_SECURE_BUILD
    /* Enter non-secure code */
    R_BSP_NonSecureEnter();
#else
    fsp_err_t err = ultrasonic_test_init();

    if (FSP_SUCCESS == err)
    {
        ultrasonic_test_run_loop(500U);
    }

    while (1)
    {
        if (FSP_ERR_NOT_FOUND == err)
        {
            /* 2 blinks: sensor response timeout/absence. */
            led_blink_code(2U);
        }
        else if (FSP_ERR_INVALID_ARGUMENT == err)
        {
            /* 4 blinks: UART timing/pin argument issue. */
            led_blink_code(4U);
        }
        else
        {
            /* 1 blink: generic ultrasonic test init failure. */
            led_blink_code(1U);
        }
    }
#endif
}

#if BSP_TZ_SECURE_BUILD

FSP_CPP_HEADER
BSP_CMSE_NONSECURE_ENTRY void template_nonsecure_callable ();

/* Trustzone Secure Projects require at least one nonsecure callable function in order to build (Remove this if it is not required to build). */
BSP_CMSE_NONSECURE_ENTRY void template_nonsecure_callable ()
{

}
FSP_CPP_FOOTER

#endif
