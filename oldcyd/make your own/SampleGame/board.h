#pragma once
#define BOARD_NICEMCU 0
#define OLD_STD 0
#define PANEL_ST7789 0
#define LCD_HZ LCD_HZ_DEF
// The old board the R18 build ran on ("ESP32-024 / HW-950"): backlight 27, ILI9341 at 10 MHz (20 MHz did not light it on 12/12),
// touch chip XPT2046 on the screen's own wires (CLK 14, MOSI 13, MISO 12) with its own CS 33 and IRQ 36.
#define PIN_BL   27
#define BL_INVERT false
#define PIN_DC   2
#define PIN_RST  -1
#define PIN_LR   4
#define PIN_LG   17
#define PIN_LB   16
#define PIN_KEY  -1
#define PIN_VBAT -1
#define PIN_LDR  -1
#define PIN_SPK  -1
#define T_CLK    14
#define T_MOSI   13
#define T_MISO   12
#define T_CS     33
#define T_IRQ    36
#define LCD_HZ_DEF 10000000
#define SD_CS    5
#define SD_SCK   18
#define SD_MISO  19
#define SD_MOSI  23
class LGFX : public lgfx::LGFX_Device {
#if PANEL_ST7789
  lgfx::Panel_ST7789 _panel;
#else
  lgfx::Panel_ILI9341 _panel;
#endif
  lgfx::Bus_SPI _bus;
  lgfx::Light_PWM _light;
#if 1
  lgfx::Touch_XPT2046 _touch;
#endif
public:
  LGFX() {
    {
      auto cfg = _bus.config();
      cfg.spi_host = SPI2_HOST;
      cfg.spi_mode = 0;
      cfg.freq_write = LCD_HZ;
      cfg.freq_read = 8000000;
      cfg.spi_3wire = false;
      cfg.use_lock = true;
      cfg.dma_channel = SPI_DMA_CH_AUTO;
      cfg.pin_sclk = 14;
      cfg.pin_mosi = 13;
      cfg.pin_miso = BOARD_NICEMCU ? -1 : 12;   // the NiceMCU panel is write only
      cfg.pin_dc = PIN_DC;
      _bus.config(cfg);
      _panel.setBus(&_bus);
    }
    {
      auto cfg = _panel.config();
      cfg.pin_cs = 15;
      cfg.pin_rst = PIN_RST;
      cfg.pin_busy = -1;
      cfg.panel_width = 240;
      cfg.panel_height = 320;
      cfg.memory_width = 240;
      cfg.memory_height = 320;
      cfg.offset_x = 0;
      cfg.offset_y = 0;
      cfg.offset_rotation = 0;
      cfg.readable = false;
#if PANEL_ST7789
      cfg.invert = true;
#else
      cfg.invert = false;
#endif
      cfg.rgb_order = false;
      cfg.bus_shared = !BOARD_NICEMCU && !OLD_STD;     // HW-950: the touch chip shares the screen's wires
      _panel.config(cfg);
    }
    {
      auto cfg = _light.config();
      cfg.pin_bl = PIN_BL;
      cfg.invert = BL_INVERT;
      cfg.freq = BOARD_NICEMCU ? 12000 : 44100;
      cfg.pwm_channel = 7;
      _light.config(cfg);
      _panel.setLight(&_light);
    }
#if 1
    {
      auto cfg = _touch.config();
      cfg.x_min = 0;  cfg.x_max = 4095;
      cfg.y_min = 0;  cfg.y_max = 4095;
      cfg.pin_int = -1;
      cfg.bus_shared = true;
      cfg.offset_rotation = 0;
      cfg.spi_host = SPI2_HOST;
      cfg.freq = 1000000;
      cfg.pin_sclk = T_CLK;
      cfg.pin_mosi = T_MOSI;
      cfg.pin_miso = T_MISO;
      cfg.pin_cs = T_CS;
      _touch.config(cfg);
      _panel.setTouch(&_touch);
    }
#endif
    setPanel(&_panel);
  }
};
LGFX lcd;
