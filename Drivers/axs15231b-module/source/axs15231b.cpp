// SPDX-License-Identifier: Apache-2.0
#include <drivers/axs15231b.h>

#include <tactility/device.h>
#include <tactility/driver.h>
#include <tactility/drivers/display.h>
#include <tactility/log.h>
#include <tactility/error.h>

#include <driver/gpio.h>
#include <driver/spi_master.h>
#include <esp_err.h>
#include <esp_lcd_panel_io.h>
#include <esp_lcd_panel_ops.h>
#include <esp_lcd_axs15231b.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include <cstdlib>
#include <climits>

#define TAG "AXS15231B"
#define GET_CONFIG(d) (static_cast<const Axs15231bConfig*>((d)->config))

struct Axs15231bInternal {
    esp_lcd_panel_io_handle_t io;
    esp_lcd_panel_handle_t panel;
    SemaphoreHandle_t transfer_done;
    bool bus_initialized;
};

static bool IRAM_ATTR color_transfer_done(esp_lcd_panel_io_handle_t, esp_lcd_panel_io_event_data_t*, void* context) {
    auto* state = static_cast<Axs15231bInternal*>(context);
    BaseType_t wake = pdFALSE;
    xSemaphoreGiveFromISR(state->transfer_done, &wake);
    return wake == pdTRUE;
}

static error_t start(Device* device) {
    const auto* cfg = GET_CONFIG(device);
    auto* state = static_cast<Axs15231bInternal*>(calloc(1, sizeof(Axs15231bInternal)));
    if (!state) return ERROR_OUT_OF_MEMORY;
    state->transfer_done = xSemaphoreCreateBinary();
    if (!state->transfer_done) { free(state); return ERROR_OUT_OF_MEMORY; }

    // Build the QSPI bus config field-by-field. The component's bus macro
    // uses C designated initializers whose order is rejected by the C++ mode
    // used by this ESP-IDF toolchain.
    const size_t max_transfer_size =
        static_cast<size_t>(cfg->horizontal_resolution) * cfg->vertical_resolution * sizeof(uint16_t);
    if (max_transfer_size > INT_MAX) {
        vSemaphoreDelete(state->transfer_done);
        free(state);
        return ERROR_INVALID_ARGUMENT;
    }

    spi_bus_config_t bus = {};
    bus.sclk_io_num = static_cast<gpio_num_t>(cfg->pin_sclk);
    bus.data0_io_num = static_cast<gpio_num_t>(cfg->pin_data0);
    bus.data1_io_num = static_cast<gpio_num_t>(cfg->pin_data1);
    bus.data2_io_num = static_cast<gpio_num_t>(cfg->pin_data2);
    bus.data3_io_num = static_cast<gpio_num_t>(cfg->pin_data3);
    bus.max_transfer_sz = static_cast<int>(max_transfer_size);
    bus.quadwp_io_num = GPIO_NUM_NC;
    bus.quadhd_io_num = GPIO_NUM_NC;

    esp_err_t err = spi_bus_initialize(static_cast<spi_host_device_t>(cfg->spi_host), &bus, SPI_DMA_CH_AUTO);
    if (err != ESP_OK) {
        LOG_E(TAG, "QSPI bus init failed: %s", esp_err_to_name(err));
        vSemaphoreDelete(state->transfer_done); free(state); return ERROR_RESOURCE;
    }
    state->bus_initialized = true;

    // The component's QSPI IO macro assigns -1 to dc_gpio_num. In this
    // ESP-IDF C++ build that integer literal is not implicitly convertible
    // to gpio_num_t, so initialize the equivalent fields explicitly.
    esp_lcd_panel_io_spi_config_t io_cfg = {};
    io_cfg.cs_gpio_num = static_cast<gpio_num_t>(cfg->pin_cs);
    io_cfg.dc_gpio_num = GPIO_NUM_NC;
    io_cfg.spi_mode = 3;
    io_cfg.pclk_hz = cfg->pixel_clock_hz;
    io_cfg.trans_queue_depth = 10;
    io_cfg.on_color_trans_done = color_transfer_done;
    io_cfg.user_ctx = state;
    io_cfg.lcd_cmd_bits = 32;
    io_cfg.lcd_param_bits = 8;
    io_cfg.flags.quad_mode = true;
    err = esp_lcd_new_panel_io_spi(static_cast<esp_lcd_spi_bus_handle_t>(cfg->spi_host), &io_cfg, &state->io);
    if (err != ESP_OK) {
        LOG_E(TAG, "QSPI panel IO init failed: %s", esp_err_to_name(err));
        spi_bus_free(static_cast<spi_host_device_t>(cfg->spi_host));
        vSemaphoreDelete(state->transfer_done); free(state); return ERROR_RESOURCE;
    }

    axs15231b_vendor_config_t vendor = {};
    vendor.flags.use_qspi_interface = 1;
    esp_lcd_panel_dev_config_t panel_cfg = {
        .rgb_ele_order = cfg->bgr_order ? LCD_RGB_ELEMENT_ORDER_BGR : LCD_RGB_ELEMENT_ORDER_RGB,
        .data_endian = LCD_RGB_DATA_ENDIAN_LITTLE,
        .bits_per_pixel = 16,
        .reset_gpio_num = GPIO_NUM_NC,
        .vendor_config = &vendor,
        .flags = { .reset_active_high = false },
    };
    err = esp_lcd_new_panel_axs15231b(state->io, &panel_cfg, &state->panel);
    if (err == ESP_OK) err = esp_lcd_panel_reset(state->panel);
    if (err == ESP_OK) err = esp_lcd_panel_init(state->panel);
    if (err == ESP_OK) err = esp_lcd_panel_disp_on_off(state->panel, true);
    if (err != ESP_OK) {
        LOG_E(TAG, "Panel initialization failed: %s", esp_err_to_name(err));
        if (state->panel) esp_lcd_panel_del(state->panel);
        esp_lcd_panel_io_del(state->io);
        spi_bus_free(static_cast<spi_host_device_t>(cfg->spi_host));
        vSemaphoreDelete(state->transfer_done); free(state); return ERROR_RESOURCE;
    }

    if (cfg->pin_backlight >= 0) {
        gpio_config_t bl = {};
        bl.pin_bit_mask = 1ULL << cfg->pin_backlight;
        bl.mode = GPIO_MODE_OUTPUT;
        if (gpio_config(&bl) == ESP_OK) gpio_set_level(static_cast<gpio_num_t>(cfg->pin_backlight), 1);
    }
    device_set_driver_data(device, state);
    return ERROR_NONE;
}

static error_t stop(Device* device) {
    auto* state = static_cast<Axs15231bInternal*>(device_get_driver_data(device));
    if (!state) return ERROR_NONE;
    // Tear resources down in dependency order. Keep the state alive whenever
    // a lower-level object still exists, so callbacks never reference freed data.
    if (state->panel) {
        if (esp_lcd_panel_del(state->panel) != ESP_OK) return ERROR_RESOURCE;
        state->panel = nullptr;
    }
    if (state->io) {
        if (esp_lcd_panel_io_del(state->io) != ESP_OK) return ERROR_RESOURCE;
        state->io = nullptr;
    }
    if (state->bus_initialized) {
        if (spi_bus_free(static_cast<spi_host_device_t>(GET_CONFIG(device)->spi_host)) != ESP_OK) return ERROR_RESOURCE;
        state->bus_initialized = false;
    }
    if (state->transfer_done) {
        vSemaphoreDelete(state->transfer_done);
        state->transfer_done = nullptr;
    }
    free(state);
    device_set_driver_data(device, nullptr);
    return ERROR_NONE;
}

static error_t reset(Device* device) {
    auto* s = static_cast<Axs15231bInternal*>(device_get_driver_data(device));
    return esp_lcd_panel_reset(s->panel) == ESP_OK ? ERROR_NONE : ERROR_RESOURCE;
}
static error_t init(Device* device) {
    auto* s = static_cast<Axs15231bInternal*>(device_get_driver_data(device));
    if (esp_lcd_panel_reset(s->panel) != ESP_OK || esp_lcd_panel_init(s->panel) != ESP_OK) return ERROR_RESOURCE;
    return esp_lcd_panel_disp_on_off(s->panel, true) == ESP_OK ? ERROR_NONE : ERROR_RESOURCE;
}

static error_t draw(Device* device, int32_t xs, int32_t ys, int32_t xe, int32_t ye, const void* pixels) {
    const auto* cfg = GET_CONFIG(device);
    if (xs != 0 || ys != 0 || xe != cfg->horizontal_resolution || ye != cfg->vertical_resolution || pixels == nullptr) {
        LOG_E(TAG, "AXS15231B QSPI requires one complete frame per refresh");
        return ERROR_INVALID_ARGUMENT;
    }

    // Keep each QSPI color transaction small. ESP-IDF may need an internal DMA-capable
    // staging buffer when LVGL's full-frame source resides in PSRAM. A single 320x480
    // RGB565 transfer is 307200 bytes and can fail to allocate that staging buffer on
    // ESP32-S3. Sending the frame in short row bands bounds the temporary DMA allocation.
    auto* s = static_cast<Axs15231bInternal*>(device_get_driver_data(device));
    constexpr int32_t rows_per_chunk = 16;
    constexpr TickType_t transfer_timeout = pdMS_TO_TICKS(1000);
    const auto* frame = static_cast<const uint8_t*>(pixels);
    const size_t row_bytes = static_cast<size_t>(cfg->horizontal_resolution) * sizeof(uint16_t);

    for (int32_t y = 0; y < ye; y += rows_per_chunk) {
        const int32_t chunk_end = (y + rows_per_chunk < ye) ? y + rows_per_chunk : ye;
        const uint8_t* chunk_pixels = frame + static_cast<size_t>(y) * row_bytes;

        // Drain any stale completion before submitting the next transaction.
        xSemaphoreTake(s->transfer_done, 0);
        esp_err_t err = esp_lcd_panel_draw_bitmap(s->panel, 0, y, xe, chunk_end, chunk_pixels);
        if (err != ESP_OK) {
            LOG_E(TAG, "QSPI color chunk submission failed at row %ld: %s", (long)y, esp_err_to_name(err));
            return ERROR_RESOURCE;
        }
        if (xSemaphoreTake(s->transfer_done, transfer_timeout) != pdTRUE) {
            LOG_E(TAG, "Timed out waiting for QSPI color chunk at row %ld", (long)y);
            return ERROR_TIMEOUT;
        }
    }
    return ERROR_NONE;
}
static error_t power(Device* d, bool on) {
    auto* s = static_cast<Axs15231bInternal*>(device_get_driver_data(d));
    return esp_lcd_panel_disp_on_off(s->panel, on) == ESP_OK ? ERROR_NONE : ERROR_RESOURCE;
}
static enum DisplayColorFormat format(Device*) { return DISPLAY_COLOR_FORMAT_RGB565; }
static uint16_t width(Device* d) { return GET_CONFIG(d)->horizontal_resolution; }
static uint16_t height(Device* d) { return GET_CONFIG(d)->vertical_resolution; }

static const DisplayApi api = {
    .capabilities = DISPLAY_CAPABILITY_REQUIRES_FULL_FRAME | DISPLAY_CAPABILITY_ON_OFF,
    .reset = reset, .init = init, .draw_bitmap = draw,
    .clear = nullptr, .refresh = nullptr, .mirror = nullptr, .swap_xy = nullptr,
    .get_swap_xy = nullptr, .get_mirror_x = nullptr, .get_mirror_y = nullptr,
    .set_gap = nullptr, .get_gap_x = nullptr, .get_gap_y = nullptr,
    .invert_color = nullptr, .disp_on_off = power, .disp_sleep = nullptr,
    .get_color_format = format, .get_resolution_x = width, .get_resolution_y = height,
    .get_frame_buffer = nullptr, .get_frame_buffer_count = nullptr,
    .get_backlight = nullptr, .has_capability = nullptr, .get_shape = nullptr,
};

Driver axs15231b_driver = {
    .name = "axs15231b-display",
    .compatible = (const char*[]) { "esp,axs15231b-display", nullptr },
    .start_device = start, .stop_device = stop, .probe = nullptr,
    .api = &api, .device_type = &DISPLAY_TYPE, .internal = nullptr
};
