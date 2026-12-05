#include "display.h"
#include "cyd_board_config.h"

#include "esp_log.h"
#include <LovyanGFX.hpp>

static const char *const TAG = "display";

class CydDisplay : public lgfx::LGFX_Device
{
    lgfx::Panel_ILI9341_2 panel;
    lgfx::Bus_SPI bus;
    lgfx::Light_PWM backlight;
    lgfx::Touch_XPT2046 touch;

  public:
    CydDisplay()
    {
        {
            auto cfg = bus.config();
            cfg.spi_host = CYD_DISP_SPI_HOST;
            cfg.spi_mode = 0;
            cfg.freq_write = CYD_DISP_SPI_FREQ_WRITE;
            cfg.freq_read = CYD_DISP_SPI_FREQ_READ;
            cfg.pin_sclk = CYD_DISP_PIN_SCLK;
            cfg.pin_mosi = CYD_DISP_PIN_MOSI;
            cfg.pin_miso = CYD_DISP_PIN_MISO;
            cfg.pin_dc = CYD_DISP_PIN_DC;
            bus.config(cfg);
            panel.setBus(&bus);
        }

        {
            auto cfg = panel.config();
            cfg.pin_cs = CYD_DISP_PIN_CS;
            cfg.pin_rst = CYD_DISP_PIN_RST;
            cfg.pin_busy = -1;
            cfg.panel_width = CYD_PANEL_WIDTH;
            cfg.panel_height = CYD_PANEL_HEIGHT;
            cfg.offset_x = 0;
            cfg.offset_y = 0;
            cfg.offset_rotation = CYD_PANEL_OFFSET_ROTATION;
            cfg.dummy_read_pixel = 8;
            cfg.dummy_read_bits = 1;
            cfg.readable = CYD_PANEL_READABLE;
            cfg.invert = CYD_PANEL_INVERT;
            cfg.rgb_order = CYD_PANEL_RGB_ORDER;
            cfg.dlen_16bit = false;
            cfg.bus_shared = CYD_PANEL_BUS_SHARED;
            panel.config(cfg);
        }

        {
            auto cfg = backlight.config();
            cfg.pin_bl = CYD_BL_PIN;
            cfg.invert = CYD_BL_INVERT;
            cfg.freq = CYD_BL_FREQ;
            cfg.pwm_channel = CYD_BL_PWM_CHANNEL;
            backlight.config(cfg);
            panel.setLight(&backlight);
        }

        {
            auto cfg = touch.config();
            cfg.x_min = CYD_TOUCH_X_MIN;
            cfg.x_max = CYD_TOUCH_X_MAX;
            cfg.y_min = CYD_TOUCH_Y_MIN;
            cfg.y_max = CYD_TOUCH_Y_MAX;
            cfg.pin_int = CYD_TOUCH_PIN_INT;
            cfg.bus_shared = CYD_TOUCH_BUS_SHARED;
            cfg.offset_rotation = CYD_TOUCH_OFFSET_ROTATION;
            cfg.spi_host = CYD_TOUCH_SPI_HOST;
            cfg.freq = CYD_TOUCH_SPI_FREQ;
            cfg.pin_sclk = CYD_TOUCH_PIN_SCLK;
            cfg.pin_mosi = CYD_TOUCH_PIN_MOSI;
            cfg.pin_miso = CYD_TOUCH_PIN_MISO;
            cfg.pin_cs = CYD_TOUCH_PIN_CS;
            touch.config(cfg);
            panel.setTouch(&touch);
        }

        setPanel(&panel);
    }
};

static CydDisplay &lcd()
{
    static CydDisplay display;
    return display;
}

static bool initialized = false;
static uint8_t current_brightness = CYD_BL_DEFAULT_BRIGHTNESS;
static uint8_t s_text_size = 1;

#if !defined(CONFIG_COS_DISPLAY_LOW_MEMORY_CONSOLE)
static lgfx::LGFX_Sprite &row_sprite()
{
    static lgfx::LGFX_Sprite sprite(&lcd());
    return sprite;
}

static bool row_sprite_ready = false;
#endif

extern "C" esp_err_t display_init(void)
{
    if (initialized)
    {
        ESP_LOGW(TAG, "Display already initialized");
        return ESP_OK;
    }

    lcd().init();
    lcd().setBrightness(CYD_BL_DEFAULT_BRIGHTNESS);
    initialized = true;

    ESP_LOGI(TAG, "Display initialized (%dx%d)", CYD_PANEL_WIDTH, CYD_PANEL_HEIGHT);
    return ESP_OK;
}

extern "C" uint8_t display_get_rotation(void)
{
    return lcd().getRotation();
}

extern "C" esp_err_t display_set_rotation(uint8_t rotation)
{
    if (rotation > 7)
    {
        return ESP_ERR_INVALID_ARG;
    }
    lcd().setRotation(rotation);
#if !defined(CONFIG_COS_DISPLAY_LOW_MEMORY_CONSOLE)
    if (row_sprite_ready)
    {
        row_sprite().deleteSprite();
        row_sprite_ready = false;
    }
#endif
    return ESP_OK;
}

// NOLINTNEXTLINE(readability-non-const-parameter) -- cal_data is an output buffer filled by calibrateTouch()
extern "C" esp_err_t display_calibrate_touch(uint16_t cal_data[DISPLAY_CAL_DATA_LEN])
{
    if (cal_data == NULL)
    {
        return ESP_ERR_INVALID_ARG;
    }

    lcd().fillScreen(TFT_BLACK);
    lcd().setCursor(20, 0);
    lcd().setTextFont(2);
    lcd().setTextSize(1);
    lcd().setTextColor(TFT_WHITE, TFT_BLACK);
    lcd().println("Touch corners as indicated");
    lcd().setTextFont(1);
    lcd().println();
    lcd().printf("Calibrating for rotation: %d", lcd().getRotation());

    lcd().calibrateTouch(cal_data, TFT_MAGENTA, TFT_BLACK, 15);

    lcd().setTextColor(TFT_GREEN, TFT_BLACK);
    lcd().println("\nCalibration complete!");
    lcd().waitDisplay();

    ESP_LOGI(TAG, "Touch calibration complete (rotation %d)", lcd().getRotation());
    return ESP_OK;
}

extern "C" esp_err_t display_set_touch_calibration(const uint16_t cal_data[DISPLAY_CAL_DATA_LEN])
{
    if (cal_data == NULL)
    {
        return ESP_ERR_INVALID_ARG;
    }
    lcd().setTouchCalibrate(const_cast<uint16_t *>(cal_data));
    return ESP_OK;
}

extern "C" esp_err_t display_set_brightness(uint8_t brightness)
{
    lcd().setBrightness(brightness);
    current_brightness = brightness;
    return ESP_OK;
}

extern "C" uint8_t display_get_brightness(void)
{
    return current_brightness;
}

extern "C" bool display_get_touch(int *x, int *y)
{
    if (x == nullptr || y == nullptr)
    {
        return false;
    }

    int32_t touch_x;
    int32_t touch_y;
    if (lcd().getTouch(&touch_x, &touch_y) == 0)
    {
        return false;
    }

    *x = touch_x;
    *y = touch_y;
    return true;
}

extern "C" void display_fill_screen(uint16_t color)
{
    lcd().fillScreen(color);
}

extern "C" void display_fill_rect(int x, int y, int w, int h, uint16_t color)
{
    lcd().fillRect(x, y, w, h, color);
}

extern "C" void display_draw_hline(int x, int y, int width, uint16_t color)
{
    lcd().drawFastHLine(x, y, width, color);
}

extern "C" void display_draw_vline(int x, int y, int height, uint16_t color)
{
    lcd().drawFastVLine(x, y, height, color);
}

extern "C" void display_draw_text(int x, int y, const char *text, uint16_t fg, uint16_t bg)
{
    if (text == nullptr)
    {
        return;
    }
    lcd().setCursor(x, y);
    lcd().setTextColor(fg, bg);
    lcd().setTextSize(s_text_size);
    lcd().print(text);
}

extern "C" void display_draw_char(int x, int y, char c, uint16_t fg, uint16_t bg)
{
    lcd().setCursor(x, y);
    lcd().setTextColor(fg, bg);
    lcd().setTextSize(s_text_size);
    lcd().write(static_cast<uint8_t>(c));
}

extern "C" int display_get_width(void)
{
    return lcd().width();
}

extern "C" int display_get_height(void)
{
    return lcd().height();
}

extern "C" void display_set_text_font(uint8_t font_id)
{
    lcd().setTextFont(font_id);
}

extern "C" void display_set_text_size(uint8_t size)
{
    if (size < 1)
    {
        size = 1;
    }
    else if (size > 3)
    {
        size = 3;
    }
    if (size == s_text_size)
    {
        return;
    }

    s_text_size = size;
#if !defined(CONFIG_COS_DISPLAY_LOW_MEMORY_CONSOLE)
    if (row_sprite_ready)
    {
        row_sprite().deleteSprite();
        row_sprite_ready = false;
    }
#endif
}

extern "C" void display_get_text_cell_size(int *width, int *height)
{
    if (width != nullptr)
    {
        *width = 6 * static_cast<int>(s_text_size);
    }
    if (height != nullptr)
    {
        *height = 8 * static_cast<int>(s_text_size);
    }
}

extern "C" void display_start_write(void)
{
    lcd().startWrite();
}

extern "C" void display_end_write(void)
{
    lcd().endWrite();
}

extern "C" bool display_draw_text_row(int y, const char *chars, const uint16_t *fg, int count, uint16_t bg)
{
    if (chars == NULL || fg == NULL || count <= 0)
    {
        return false;
    }

    const int font_w = 6 * static_cast<int>(s_text_size);
    const int font_h = 8 * static_cast<int>(s_text_size);

#if defined(CONFIG_COS_DISPLAY_LOW_MEMORY_CONSOLE)
    const auto *prev_font = lcd().getFont();
    const float prev_size_x = lcd().getTextSizeX();
    const float prev_size_y = lcd().getTextSizeY();
    const auto prev_datum = lcd().getTextDatum();

    lcd().startWrite();
    lcd().setFont(&lgfx::fonts::Font0);
    lcd().setTextSize(s_text_size);
    lcd().setTextDatum(textdatum_t::top_left);
    lcd().fillRect(0, y, lcd().width(), font_h, bg);
    for (int i = 0; i < count; i++)
    {
        if (chars[i] == ' ' && fg[i] == bg)
        {
            continue;
        }
        lcd().setCursor(i * font_w, y);
        lcd().setTextColor(fg[i]);
        lcd().write(static_cast<uint8_t>(chars[i]));
    }
    lcd().setFont(prev_font);
    lcd().setTextSize(prev_size_x, prev_size_y);
    lcd().setTextDatum(prev_datum);
    lcd().endWrite();
    return true;
#else
    if (!row_sprite_ready)
    {
        row_sprite().setColorDepth(16);
        row_sprite().setFont(&lgfx::fonts::Font0);
        row_sprite().setTextSize(s_text_size);
        if (row_sprite().createSprite(lcd().width(), font_h) == nullptr)
        {
            row_sprite_ready = false;
            ESP_LOGE(TAG, "Failed to create row sprite");
            return false;
        }
        row_sprite_ready = true;
    }

    row_sprite().fillSprite(bg);
    for (int i = 0; i < count; i++)
    {
        row_sprite().setTextColor(fg[i]);
        row_sprite().setCursor(i * font_w, 0);
        row_sprite().write(static_cast<uint8_t>(chars[i]));
    }
    row_sprite().pushSprite(0, y);
    return true;
#endif
}

extern "C" void display_release_text_row_sprite(void)
{
#if !defined(CONFIG_COS_DISPLAY_LOW_MEMORY_CONSOLE)
    if (row_sprite_ready)
    {
        row_sprite().deleteSprite();
        row_sprite_ready = false;
    }
#else
    (void)0;
#endif
}

extern "C" void display_wait(void)
{
    lcd().waitDisplay();
}
