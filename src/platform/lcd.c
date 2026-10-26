// Panel init follows clockworkpi/PicoCalc Code/picocalc_helloworld/lcdspi.
// Frames are streamed by DMA from two line buffers: the DMA interrupt sends
// each expanded line twice (2x vertical scale) and expands the next
// framebuffer row (2x horizontal, RGB565 -> panel format) into the free buffer,
// so the transfer overlaps with rendering the next frame.
#include "pico/stdlib.h"
#include "hardware/dma.h"
#include "hardware/spi.h"
#include "../config.h"
#include "lcd.h"

#define LCD_SPI spi1
#define PIN_SCK 10
#define PIN_MOSI 11
#define PIN_MISO 12
#define PIN_CS 13
#define PIN_DC 14
#define PIN_RST 15

// Sized for 3 bytes per pixel; 16-bit mode uses the first two thirds.
static uint8_t line_buf[2][LCD_W * 3];
static bool use_565 = LCD_COLMOD_565;
static int line_bytes = LCD_W * (LCD_COLMOD_565 ? 2 : 3);
static int dma_chan;
static const uint16_t *volatile send_fb;
static volatile int send_row;
static volatile int send_rep;
static volatile int send_buf;
static volatile bool frame_busy;

static void spi_wait_idle(void) {
    while (spi_get_hw(LCD_SPI)->sr & SPI_SSPSR_BSY_BITS) {
        tight_loop_contents();
    }
    while (spi_is_readable(LCD_SPI)) {
        (void)spi_get_hw(LCD_SPI)->dr;
    }
    spi_get_hw(LCD_SPI)->icr = SPI_SSPICR_RORIC_BITS;
}

static void write_command(uint8_t cmd) {
    gpio_put(PIN_DC, 0);
    gpio_put(PIN_CS, 0);
    spi_write_blocking(LCD_SPI, &cmd, 1);
    gpio_put(PIN_CS, 1);
}

static void write_data(const uint8_t *data, size_t len) {
    gpio_put(PIN_DC, 1);
    gpio_put(PIN_CS, 0);
    spi_write_blocking(LCD_SPI, data, len);
    gpio_put(PIN_CS, 1);
}

#define CMD(c, ...) do { \
    static const uint8_t d_[] = {__VA_ARGS__}; \
    write_command(c); \
    if (sizeof(d_)) write_data(d_, sizeof(d_)); \
} while (0)

// Leaves CS low and DC high, ready for pixel data.
static void set_window(int x0, int y0, int x1, int y1) {
    uint8_t c[4];
    gpio_put(PIN_CS, 0);
    gpio_put(PIN_DC, 0);
    spi_write_blocking(LCD_SPI, (const uint8_t[]){0x2A}, 1);
    gpio_put(PIN_DC, 1);
    c[0] = x0 >> 8; c[1] = x0; c[2] = x1 >> 8; c[3] = x1;
    spi_write_blocking(LCD_SPI, c, 4);
    gpio_put(PIN_DC, 0);
    spi_write_blocking(LCD_SPI, (const uint8_t[]){0x2B}, 1);
    gpio_put(PIN_DC, 1);
    c[0] = y0 >> 8; c[1] = y0; c[2] = y1 >> 8; c[3] = y1;
    spi_write_blocking(LCD_SPI, c, 4);
    gpio_put(PIN_DC, 0);
    spi_write_blocking(LCD_SPI, (const uint8_t[]){0x2C}, 1);
    gpio_put(PIN_DC, 1);
}

// Expand n RGB565 pixels into panel bytes, each pixel `rep` times.
static void __not_in_flash_func(expand)(uint8_t *out, const uint16_t *in,
    int n, int rep)
{
    if (use_565) {
        for (int i = 0; i < n; i++) {
            uint16_t c = in[i];
            uint8_t hi = c >> 8, lo = c;
            for (int k = 0; k < rep; k++) {
                *out++ = hi; *out++ = lo;
            }
        }
        return;
    }
    for (int i = 0; i < n; i++) {
        uint16_t c = in[i];
        uint8_t r = (c >> 8) & 0xF8, g = (c >> 3) & 0xFC, b = c << 3;
        for (int k = 0; k < rep; k++) {
            *out++ = r; *out++ = g; *out++ = b;
        }
    }
}

static void __not_in_flash_func(dma_irq_handler)(void) {
    dma_hw->ints0 = 1u << dma_chan;
    if (send_rep == 0) {
        send_rep = 1;
        dma_channel_transfer_from_buffer_now(dma_chan, line_buf[send_buf],
            line_bytes);
        return;
    }
    int row = send_row + 1;
    send_row = row;
    if (row == FB_H) {
        spi_wait_idle();
        gpio_put(PIN_CS, 1);
        frame_busy = false;
        return;
    }
    send_rep = 0;
    send_buf ^= 1;
    dma_channel_transfer_from_buffer_now(dma_chan, line_buf[send_buf],
        line_bytes);
    if (row + 1 < FB_H) {
        expand(line_buf[send_buf ^ 1], send_fb + (row + 1) * FB_W, FB_W, 2);
    }
}

void lcd_start_frame(const uint16_t *fb) {
    lcd_wait();
    set_window(0, 0, LCD_W - 1, VIEW_H - 1);
    send_fb = fb;
    send_row = 0;
    send_rep = 0;
    send_buf = 0;
    expand(line_buf[0], fb, FB_W, 2);
    expand(line_buf[1], fb + FB_W, FB_W, 2);
    frame_busy = true;
    dma_channel_transfer_from_buffer_now(dma_chan, line_buf[0], line_bytes);
}

bool lcd_busy(void) {
    return frame_busy;
}

void lcd_wait(void) {
    while (frame_busy) {
        tight_loop_contents();
    }
}

void lcd_draw_panel(void (*render_line)(int y, uint16_t *out)) {
    static uint16_t px[LCD_W];
    lcd_wait();
    set_window(0, VIEW_H, LCD_W - 1, LCD_H - 1);
    for (int y = 0; y < HUD_H; y++) {
        render_line(y, px);
        expand(line_buf[0], px, LCD_W, 1);
        spi_write_blocking(LCD_SPI, line_buf[0], line_bytes);
    }
    spi_wait_idle();
    gpio_put(PIN_CS, 1);
}

void lcd_clear(void) {
    lcd_wait();
    for (int i = 0; i < (int)sizeof(line_buf[0]); i++) {
        line_buf[0][i] = 0;
    }
    set_window(0, 0, LCD_W - 1, LCD_H - 1);
    for (int y = 0; y < LCD_H; y++) {
        spi_write_blocking(LCD_SPI, line_buf[0], line_bytes);
    }
    spi_wait_idle();
    gpio_put(PIN_CS, 1);
}

static void panel_init(void) {
    gpio_put(PIN_RST, 1);
    sleep_ms(10);
    gpio_put(PIN_RST, 0);
    sleep_ms(10);
    gpio_put(PIN_RST, 1);
    sleep_ms(200);

    CMD(0xE0, 0x00, 0x03, 0x09, 0x08, 0x16, 0x0A, 0x3F, 0x78, 0x4C, 0x09,
        0x0A, 0x08, 0x16, 0x1A, 0x0F);              // positive gamma
    CMD(0xE1, 0x00, 0x16, 0x19, 0x03, 0x0F, 0x05, 0x32, 0x45, 0x46, 0x04,
        0x0E, 0x0D, 0x35, 0x37, 0x0F);              // negative gamma
    CMD(0xC0, 0x17, 0x15);                          // power control 1
    CMD(0xC1, 0x41);                                // power control 2
    CMD(0xC5, 0x00, 0x12, 0x80);                    // VCOM
    CMD(0x36, 0x48);                                // MADCTL: MX, BGR
    write_command(0x3A);                            // pixel format
    write_data((const uint8_t[]){use_565 ? 0x55 : 0x66}, 1);
    CMD(0xB0, 0x00);                                // interface mode
    CMD(0xB1, 0xA0);                                // frame rate
    CMD(0x21);                                      // inversion on
    CMD(0xB4, 0x02);                                // inversion control
    CMD(0xB6, 0x02, 0x02, 0x3B);                    // display function
    CMD(0xB7, 0xC6);                                // entry mode
    CMD(0xE9, 0x00);
    CMD(0xF7, 0xA9, 0x51, 0x2C, 0x82);              // adjust control 3
    CMD(0x11);                                      // sleep out
    sleep_ms(120);
    CMD(0x29);                                      // display on
    sleep_ms(120);
}

void lcd_init(void) {
    gpio_init(PIN_CS);
    gpio_init(PIN_DC);
    gpio_init(PIN_RST);
    gpio_set_dir(PIN_CS, GPIO_OUT);
    gpio_set_dir(PIN_DC, GPIO_OUT);
    gpio_set_dir(PIN_RST, GPIO_OUT);
    gpio_put(PIN_CS, 1);
    gpio_put(PIN_RST, 1);

    // Init at the stock speed, then switch to the fast one for pixel data.
    spi_init(LCD_SPI, 25000000);
    gpio_set_function(PIN_SCK, GPIO_FUNC_SPI);
    gpio_set_function(PIN_MOSI, GPIO_FUNC_SPI);
    gpio_set_function(PIN_MISO, GPIO_FUNC_SPI);
    panel_init();
    spi_set_baudrate(LCD_SPI, LCD_SPI_HZ);

    dma_chan = dma_claim_unused_channel(true);
    dma_channel_config cfg = dma_channel_get_default_config(dma_chan);
    channel_config_set_transfer_data_size(&cfg, DMA_SIZE_8);
    channel_config_set_read_increment(&cfg, true);
    channel_config_set_write_increment(&cfg, false);
    channel_config_set_dreq(&cfg, spi_get_dreq(LCD_SPI, true));
    dma_channel_configure(dma_chan, &cfg, &spi_get_hw(LCD_SPI)->dr, NULL, 0,
        false);
    dma_channel_set_irq0_enabled(dma_chan, true);
    irq_set_exclusive_handler(DMA_IRQ_0, dma_irq_handler);
    irq_set_enabled(DMA_IRQ_0, true);

    lcd_clear();
}

void lcd_set_565(bool on) {
    lcd_wait();
    use_565 = on;
    line_bytes = LCD_W * (on ? 2 : 3);
    write_command(0x3A);
    write_data((const uint8_t[]){on ? 0x55 : 0x66}, 1);
}

uint32_t lcd_actual_spi_hz(void) {
    return spi_get_baudrate(LCD_SPI);
}
