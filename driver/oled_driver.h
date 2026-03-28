#ifndef OLED_DRIVER_H_
#define OLED_DRIVER_H_

#include <stdbool.h>
#include <stdint.h>

#include "fsp_common_api.h"

FSP_HEADER

#define OLED_DRIVER_WIDTH         (128U)
#define OLED_DRIVER_HEIGHT        (64U)
#define OLED_DRIVER_PAGE_COUNT    (8U)

fsp_err_t oled_driver_init(void);
fsp_err_t oled_driver_update(void);
fsp_err_t oled_driver_update_area(uint8_t x, uint8_t y, uint8_t width, uint8_t height);

void oled_driver_clear(void);
void oled_driver_clear_area(uint8_t x, uint8_t y, uint8_t width, uint8_t height);
void oled_driver_draw_point(uint8_t x, uint8_t y, bool on);
bool oled_driver_get_point(uint8_t x, uint8_t y);

void oled_driver_show_char(uint8_t x, uint8_t y, char ch);
void oled_driver_show_string(uint8_t x, uint8_t y, const char * p_string);
void oled_driver_show_num(uint8_t x, uint8_t y, uint32_t number, uint8_t length);
fsp_err_t oled_driver_set_entire_display(bool enable);
fsp_err_t oled_driver_set_inverse(bool enable);

FSP_FOOTER

#endif /* OLED_DRIVER_H_ */
