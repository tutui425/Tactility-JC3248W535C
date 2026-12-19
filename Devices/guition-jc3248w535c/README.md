# Guition JC3248W535C — Tactility device profile

This profile adds an initial AXS15231B integration for the ESP32-S3 board.

## Current implementation

- AXS15231B QSPI display driver using Espressif's `espressif/esp_lcd_axs15231b` managed component.
- AXS15231B I2C touch driver on I2C0 at address `0x3B`.
- Display advertises `DISPLAY_CAPABILITY_REQUIRES_FULL_FRAME`; the Tactility LVGL bridge maps this to full-frame rendering.
- QSPI uses SPI3_HOST to avoid the common SPI2 expansion/SD bus.

## Important hardware assumptions to verify

The pin assignment below is based on available board information and has not yet been verified on the physical board revision:

| Signal | GPIO |
|---|---:|
| QSPI CS | 45 |
| QSPI SCLK | 47 |
| QSPI D0 / D1 / D2 / D3 | 21 / 48 / 40 / 39 |
| Backlight enable | 1 |
| Touch SDA / SCL | 4 / 8 |
| Touch address | 0x3B |

The panel driver currently assumes 320x480 RGB565 and enables the backlight as a GPIO output. Brightness/PWM control, reset GPIO, panel-specific initialization overrides, rotation/mirroring, and interrupt-driven touch are not implemented yet.

## Build dependency

The driver manifest pins `espressif/esp_lcd_axs15231b==2.1.1~1`, which requires ESP-IDF >=5.3, `esp_lcd_touch ^1`, and `cmake_utilities 0.*`. The actual Tactility build environment must satisfy this dependency.

## First validation

1. Compile the device profile with the Manus build environment.
2. Resolve compile/link issues before flashing.
3. On hardware, verify panel orientation, color order, touch coordinate orientation, backlight polarity, and the GPIO map.
4. Verify full-frame flush stability and touch polling.
5. Only then mark the profile as hardware-validated.
