#include "oled_driver.h"

#include <stdio.h>
#include <string.h>

#include "bsp_api.h"
#include "r_ioport.h"

#define OLED_I2C_SCL_PIN_PRIMARY     BSP_IO_PORT_01_PIN_06
#define OLED_I2C_SDA_PIN_PRIMARY     BSP_IO_PORT_01_PIN_07

#define OLED_I2C_ADDRESS_WRITE_3C    (0x78U)
#define OLED_I2C_ADDRESS_WRITE_3D    (0x7AU)
#define OLED_DATA_CONTROL_BYTE       (0x40U)
#define OLED_COMMAND_CONTROL_BYTE    (0x00U)

#define OLED_CHAR_WIDTH              (6U)
#define OLED_CHAR_HEIGHT             (8U)

#define OLED_I2C_PIN_CFG_OUTPUT      (IOPORT_CFG_PORT_DIRECTION_OUTPUT | \
                                      IOPORT_CFG_PORT_OUTPUT_HIGH | \
                                      IOPORT_CFG_PULLUP_ENABLE | \
                                      IOPORT_CFG_NMOS_ENABLE | \
                                      IOPORT_CFG_DRIVE_MID_IIC)

#define OLED_I2C_PIN_CFG_INPUT       (IOPORT_CFG_PORT_DIRECTION_INPUT | \
                                      IOPORT_CFG_PULLUP_ENABLE | \
                                      IOPORT_CFG_PIM_TTL)

static uint8_t g_oled_display_buf[OLED_DRIVER_PAGE_COUNT][OLED_DRIVER_WIDTH];
static bool    g_oled_inited = false;
static bsp_io_port_pin_t g_oled_scl_pin = OLED_I2C_SCL_PIN_PRIMARY;
static bsp_io_port_pin_t g_oled_sda_pin = OLED_I2C_SDA_PIN_PRIMARY;
static uint8_t g_oled_i2c_addr_write = OLED_I2C_ADDRESS_WRITE_3C;

static const uint8_t g_oled_font6x8[][OLED_CHAR_WIDTH] =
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

static void oled_i2c_delay(void)
{
    R_BSP_SoftwareDelay(10U, BSP_DELAY_UNITS_MICROSECONDS);
}

static void oled_i2c_scl_write(uint8_t level)
{
    R_BSP_PinWrite(g_oled_scl_pin, (0U == level) ? BSP_IO_LEVEL_LOW : BSP_IO_LEVEL_HIGH);
    oled_i2c_delay();
}

static void oled_i2c_sda_write(uint8_t level)
{
    R_BSP_PinWrite(g_oled_sda_pin, (0U == level) ? BSP_IO_LEVEL_LOW : BSP_IO_LEVEL_HIGH);
    oled_i2c_delay();
}

static void oled_i2c_sda_mode_output(void)
{
    R_BSP_PinAccessEnable();
    R_BSP_PinCfg(g_oled_sda_pin, OLED_I2C_PIN_CFG_OUTPUT);
    R_BSP_PinWrite(g_oled_sda_pin, BSP_IO_LEVEL_HIGH);
    R_BSP_PinAccessDisable();
}

static void oled_i2c_sda_mode_input(void)
{
    R_BSP_PinAccessEnable();
    R_BSP_PinCfg(g_oled_sda_pin, OLED_I2C_PIN_CFG_INPUT);
    R_BSP_PinAccessDisable();
}

static uint8_t oled_i2c_sda_read(void)
{
    return ((uint32_t) BSP_IO_LEVEL_HIGH == R_BSP_PinRead(g_oled_sda_pin)) ? 1U : 0U;
}

static void oled_i2c_start(void)
{
    oled_i2c_sda_write(1U);
    oled_i2c_scl_write(1U);
    oled_i2c_sda_write(0U);
    oled_i2c_scl_write(0U);
}

static void oled_i2c_stop(void)
{
    oled_i2c_sda_write(0U);
    oled_i2c_scl_write(1U);
    oled_i2c_sda_write(1U);
}

static bool oled_i2c_send_byte(uint8_t data)
{
    bool ack = false;

    for (uint8_t i = 0U; i < 8U; i++)
    {
        oled_i2c_sda_write((0U != (data & (uint8_t) (0x80U >> i))) ? 1U : 0U);
        oled_i2c_scl_write(1U);
        oled_i2c_scl_write(0U);
    }

    oled_i2c_sda_write(1U);
    oled_i2c_sda_mode_input();
    oled_i2c_scl_write(1U);
    ack = (0U == oled_i2c_sda_read());
    oled_i2c_scl_write(0U);
    oled_i2c_sda_mode_output();

    return ack;
}

static bool oled_write_command(uint8_t command)
{
    bool ack = true;

    oled_i2c_start();
    ack &= oled_i2c_send_byte(g_oled_i2c_addr_write);
    ack &= oled_i2c_send_byte(OLED_COMMAND_CONTROL_BYTE);
    ack &= oled_i2c_send_byte(command);
    oled_i2c_stop();

    return ack;
}

static bool oled_write_data(const uint8_t * p_data, uint8_t count)
{
    bool ack = true;

    if ((NULL == p_data) || (0U == count))
    {
        return false;
    }

    oled_i2c_start();
    ack &= oled_i2c_send_byte(g_oled_i2c_addr_write);
    ack &= oled_i2c_send_byte(OLED_DATA_CONTROL_BYTE);

    for (uint8_t i = 0U; i < count; i++)
    {
        ack &= oled_i2c_send_byte(p_data[i]);
    }

    oled_i2c_stop();

    return ack;
}

static bool oled_set_cursor(uint8_t page, uint8_t x)
{
    bool ok = true;

    ok &= oled_write_command((uint8_t) (0xB0U | page));
    ok &= oled_write_command((uint8_t) (0x10U | ((x & 0xF0U) >> 4U)));
    ok &= oled_write_command((uint8_t) (0x00U | (x & 0x0FU)));

    return ok;
}

static void oled_gpio_init(bsp_io_port_pin_t scl_pin, bsp_io_port_pin_t sda_pin)
{
    g_oled_scl_pin = scl_pin;
    g_oled_sda_pin = sda_pin;

    R_BSP_PinAccessEnable();
    R_BSP_PinCfg(g_oled_scl_pin, OLED_I2C_PIN_CFG_OUTPUT);
    R_BSP_PinCfg(g_oled_sda_pin, OLED_I2C_PIN_CFG_OUTPUT);
    R_BSP_PinWrite(g_oled_scl_pin, BSP_IO_LEVEL_HIGH);
    R_BSP_PinWrite(g_oled_sda_pin, BSP_IO_LEVEL_HIGH);
    R_BSP_PinAccessDisable();

    /* Try to release a stuck slave by clocking SCL while SDA stays released. */
    for (uint32_t i = 0U; i < 9U; i++)
    {
        oled_i2c_scl_write(0U);
        oled_i2c_scl_write(1U);
    }
}

static bool oled_probe_on_current_pins(void)
{
    bool ack = false;
    uint8_t addr_candidates[] = {OLED_I2C_ADDRESS_WRITE_3C, OLED_I2C_ADDRESS_WRITE_3D};

    for (uint32_t i = 0U; i < (sizeof(addr_candidates) / sizeof(addr_candidates[0])); i++)
    {
        g_oled_i2c_addr_write = addr_candidates[i];

        oled_i2c_start();
        ack = oled_i2c_send_byte(g_oled_i2c_addr_write);
        oled_i2c_stop();

        if (ack)
        {
            return true;
        }
    }

    return false;
}

static bool oled_probe_any_non_oled_address(void)
{
    for (uint8_t addr_7bit = 0x08U; addr_7bit <= 0x77U; addr_7bit++)
    {
        uint8_t write_addr = (uint8_t) (addr_7bit << 1U);

        if ((write_addr == OLED_I2C_ADDRESS_WRITE_3C) || (write_addr == OLED_I2C_ADDRESS_WRITE_3D))
        {
            continue;
        }

        oled_i2c_start();
        bool ack = oled_i2c_send_byte(write_addr);
        oled_i2c_stop();

        if (ack)
        {
            return true;
        }
    }

    return false;
}

static bool oled_send_init_sequence(void)
{
    static const uint8_t init_cmds[] =
    {
        0xAEU, 0xD5U, 0x80U, 0xA8U, 0x3FU, 0xD3U, 0x00U, 0x40U,
        0xA1U, 0xC8U, 0xDAU, 0x12U, 0x81U, 0xCFU, 0xD9U, 0xF1U,
        0xDBU, 0x30U, 0xA4U, 0xA6U, 0x8DU, 0x14U, 0xAFU
    };

    for (uint32_t i = 0U; i < (sizeof(init_cmds) / sizeof(init_cmds[0])); i++)
    {
        if (!oled_write_command(init_cmds[i]))
        {
            return false;
        }
    }

    return true;
}

fsp_err_t oled_driver_init(void)
{
    bool found = false;
    uint8_t addr_candidates[] = {OLED_I2C_ADDRESS_WRITE_3C, OLED_I2C_ADDRESS_WRITE_3D};

    g_oled_inited = false;
    oled_gpio_init(OLED_I2C_SCL_PIN_PRIMARY, OLED_I2C_SDA_PIN_PRIMARY);
    R_BSP_SoftwareDelay(5U, BSP_DELAY_UNITS_MILLISECONDS);

    for (uint32_t j = 0U; j < (sizeof(addr_candidates) / sizeof(addr_candidates[0])); j++)
    {
        g_oled_i2c_addr_write = addr_candidates[j];

        if (oled_probe_on_current_pins())
        {
            found = true;
            break;
        }
    }

    if (!found)
    {
        if (oled_probe_any_non_oled_address())
        {
            return FSP_ERR_INVALID_ARGUMENT;
        }

        return FSP_ERR_NOT_FOUND;
    }

    R_BSP_SoftwareDelay(20U, BSP_DELAY_UNITS_MILLISECONDS);
    if (!oled_send_init_sequence())
    {
        return FSP_ERR_ABORTED;
    }

    oled_driver_clear();
    g_oled_inited = true;
    FSP_ERROR_RETURN(FSP_SUCCESS == oled_driver_update(), FSP_ERR_ABORTED);

    return FSP_SUCCESS;
}

fsp_err_t oled_driver_update(void)
{
    if (!g_oled_inited)
    {
        return FSP_ERR_NOT_OPEN;
    }

    for (uint8_t page = 0U; page < OLED_DRIVER_PAGE_COUNT; page++)
    {
        FSP_ERROR_RETURN(oled_set_cursor(page, 0U), FSP_ERR_ABORTED);
        FSP_ERROR_RETURN(oled_write_data(g_oled_display_buf[page], OLED_DRIVER_WIDTH), FSP_ERR_ABORTED);
    }

    return FSP_SUCCESS;
}

fsp_err_t oled_driver_update_area(uint8_t x, uint8_t y, uint8_t width, uint8_t height)
{
    uint8_t x_end = 0U;
    uint8_t y_end = 0U;
    uint8_t page_start = 0U;
    uint8_t page_end = 0U;

    if (!g_oled_inited)
    {
        return FSP_ERR_NOT_OPEN;
    }

    if ((x >= OLED_DRIVER_WIDTH) || (y >= OLED_DRIVER_HEIGHT) || (0U == width) || (0U == height))
    {
        return FSP_ERR_INVALID_ARGUMENT;
    }

    x_end = (uint8_t) (x + width - 1U);
    if (x_end >= OLED_DRIVER_WIDTH)
    {
        x_end = OLED_DRIVER_WIDTH - 1U;
    }

    y_end = (uint8_t) (y + height - 1U);
    if (y_end >= OLED_DRIVER_HEIGHT)
    {
        y_end = OLED_DRIVER_HEIGHT - 1U;
    }

    page_start = (uint8_t) (y / 8U);
    page_end = (uint8_t) (y_end / 8U);

    for (uint8_t page = page_start; page <= page_end; page++)
    {
        uint8_t count = (uint8_t) (x_end - x + 1U);
        FSP_ERROR_RETURN(oled_set_cursor(page, x), FSP_ERR_ABORTED);
        FSP_ERROR_RETURN(oled_write_data(&g_oled_display_buf[page][x], count), FSP_ERR_ABORTED);
    }

    return FSP_SUCCESS;
}

void oled_driver_clear(void)
{
    memset(g_oled_display_buf, 0, sizeof(g_oled_display_buf));
}

void oled_driver_clear_area(uint8_t x, uint8_t y, uint8_t width, uint8_t height)
{
    if ((x >= OLED_DRIVER_WIDTH) || (y >= OLED_DRIVER_HEIGHT) || (0U == width) || (0U == height))
    {
        return;
    }

    for (uint16_t yy = y; yy < (uint16_t) (y + height) && yy < OLED_DRIVER_HEIGHT; yy++)
    {
        for (uint16_t xx = x; xx < (uint16_t) (x + width) && xx < OLED_DRIVER_WIDTH; xx++)
        {
            oled_driver_draw_point((uint8_t) xx, (uint8_t) yy, false);
        }
    }
}

void oled_driver_draw_point(uint8_t x, uint8_t y, bool on)
{
    uint8_t page = 0U;
    uint8_t bit = 0U;

    if ((x >= OLED_DRIVER_WIDTH) || (y >= OLED_DRIVER_HEIGHT))
    {
        return;
    }

    page = (uint8_t) (y / 8U);
    bit = (uint8_t) (y % 8U);

    if (on)
    {
        g_oled_display_buf[page][x] |= (uint8_t) (1U << bit);
    }
    else
    {
        g_oled_display_buf[page][x] &= (uint8_t) ~(1U << bit);
    }
}

bool oled_driver_get_point(uint8_t x, uint8_t y)
{
    uint8_t page = 0U;
    uint8_t bit = 0U;

    if ((x >= OLED_DRIVER_WIDTH) || (y >= OLED_DRIVER_HEIGHT))
    {
        return false;
    }

    page = (uint8_t) (y / 8U);
    bit = (uint8_t) (y % 8U);

    return (0U != (g_oled_display_buf[page][x] & (uint8_t) (1U << bit)));
}

void oled_driver_show_char(uint8_t x, uint8_t y, char ch)
{
    uint8_t index = 0U;

    if ((x >= OLED_DRIVER_WIDTH) || (y >= OLED_DRIVER_HEIGHT))
    {
        return;
    }

    if ((ch < ' ') || (ch > '~'))
    {
        ch = '?';
    }

    index = (uint8_t) (ch - ' ');

    for (uint8_t col = 0U; col < OLED_CHAR_WIDTH; col++)
    {
        uint8_t font_col = g_oled_font6x8[index][col];

        for (uint8_t row = 0U; row < OLED_CHAR_HEIGHT; row++)
        {
            bool pixel_on = (0U != (font_col & (uint8_t) (1U << row)));

            if ((x + col) < OLED_DRIVER_WIDTH && (y + row) < OLED_DRIVER_HEIGHT)
            {
                oled_driver_draw_point((uint8_t) (x + col), (uint8_t) (y + row), pixel_on);
            }
        }
    }
}

void oled_driver_show_string(uint8_t x, uint8_t y, const char * p_string)
{
    uint8_t cursor_x = x;

    if (NULL == p_string)
    {
        return;
    }

    while ('\0' != *p_string)
    {
        if ((cursor_x + OLED_CHAR_WIDTH) > OLED_DRIVER_WIDTH)
        {
            break;
        }

        oled_driver_show_char(cursor_x, y, *p_string);
        cursor_x = (uint8_t) (cursor_x + OLED_CHAR_WIDTH);
        p_string++;
    }
}

void oled_driver_show_num(uint8_t x, uint8_t y, uint32_t number, uint8_t length)
{
    char buf[16] = {0};

    if ((0U == length) || (length >= sizeof(buf)))
    {
        return;
    }

    snprintf(buf, sizeof(buf), "%0*lu", (int) length, (unsigned long) number);
    oled_driver_show_string(x, y, buf);
}

fsp_err_t oled_driver_set_entire_display(bool enable)
{
    if (!g_oled_inited)
    {
        return FSP_ERR_NOT_OPEN;
    }

    FSP_ERROR_RETURN(oled_write_command(enable ? 0xA5U : 0xA4U), FSP_ERR_ABORTED);

    return FSP_SUCCESS;
}

fsp_err_t oled_driver_set_inverse(bool enable)
{
    if (!g_oled_inited)
    {
        return FSP_ERR_NOT_OPEN;
    }

    FSP_ERROR_RETURN(oled_write_command(enable ? 0xA7U : 0xA6U), FSP_ERR_ABORTED);

    return FSP_SUCCESS;
}
