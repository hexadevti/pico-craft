// ST7365P (ILI9488-compatible) 320x320 SPI panel on the PicoCalc.
#ifndef LCD_H_
#define LCD_H_

#include <stdbool.h>
#include <stdint.h>

void lcd_init(void);

// Start sending a FB_W x FB_H RGB565 framebuffer, scaled 2x, to the top
// VIEW_H rows. Returns immediately; the buffer must stay untouched until
// lcd_busy() is false.
void lcd_start_frame(const uint16_t *fb);
bool lcd_busy(void);
void lcd_wait(void);

// Draw the HUD_H rows below the view, one LCD_W-pixel RGB565 line at a time.
// Blocks until done.
void lcd_draw_panel(void (*render_line)(int y, uint16_t *out));

void lcd_clear(void);

// Switch between 16-bit (RGB565) and 18-bit (RGB666) pixels on the wire.
// 16-bit is a third less SPI traffic but not every panel accepts it.
void lcd_set_565(bool on);

// SPI clock actually achieved (the requested one is rounded down).
uint32_t lcd_actual_spi_hz(void);

#endif
