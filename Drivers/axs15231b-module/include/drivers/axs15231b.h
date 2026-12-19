// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <tactility/device.h>

struct Axs15231bConfig {
    uint16_t horizontal_resolution;
    uint16_t vertical_resolution;
    int32_t pin_sclk;
    int32_t pin_data0;
    int32_t pin_data1;
    int32_t pin_data2;
    int32_t pin_data3;
    int32_t pin_cs;
    int32_t pin_backlight;
    int32_t spi_host;
    uint32_t pixel_clock_hz;
    bool bgr_order;
};
