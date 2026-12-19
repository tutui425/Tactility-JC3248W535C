// SPDX-License-Identifier: Apache-2.0
#include <drivers/axs15231b_touch.h>
#include <tactility/check.h>
#include <tactility/device.h>
#include <tactility/driver.h>
#include <tactility/drivers/esp32_i2c_master.h>
#include <tactility/drivers/i2c_controller.h>
#include <tactility/drivers/touch.h>
#include <tactility/log.h>
#include <tactility/error.h>

#include <esp_err.h>
#include <esp_lcd_io_i2c.h>
#include <esp_lcd_panel_io.h>
#include <esp_lcd_touch.h>
#include <esp_lcd_axs15231b.h>

#include <cstdlib>

#define TAG "AXS15231B-TOUCH"
#define GET_CONFIG(d) (static_cast<const Axs15231bTouchConfig*>((d)->config))

struct AxsTouchInternal {
    esp_lcd_panel_io_handle_t io;
    esp_lcd_touch_handle_t touch;
};

static error_t start(Device* device) {
    auto* parent = device_get_parent(device);
    check(device_get_type(parent) == &I2C_CONTROLLER_TYPE);
    auto* state = static_cast<AxsTouchInternal*>(calloc(1, sizeof(AxsTouchInternal)));
    if (!state) return ERROR_OUT_OF_MEMORY;
    esp_lcd_panel_io_i2c_config_t io_cfg = {};
    // The devicetree compiler stores the I2C reg value in Device::address.
    io_cfg.dev_addr = static_cast<uint8_t>(device->address);
    io_cfg.scl_speed_hz = esp32_i2c_master_get_clock_frequency(parent);
    io_cfg.control_phase_bytes = 1;
    io_cfg.dc_bit_offset = 0;
    io_cfg.lcd_cmd_bits = 8;
    io_cfg.flags.disable_control_phase = 1;
    esp_err_t err = esp_lcd_new_panel_io_i2c(esp32_i2c_master_get_bus_handle(parent), &io_cfg, &state->io);
    if (err != ESP_OK) { free(state); return ERROR_RESOURCE; }

    const auto* cfg = GET_CONFIG(device);
    esp_lcd_touch_config_t touch_cfg = {
        .x_max = cfg->x_max, .y_max = cfg->y_max,
        .rst_gpio_num = GPIO_NUM_NC, .int_gpio_num = GPIO_NUM_NC,
        .levels = { .reset = 0, .interrupt = 0 },
        .flags = { .swap_xy = cfg->swap_xy, .mirror_x = cfg->mirror_x, .mirror_y = cfg->mirror_y },
        .process_coordinates = nullptr, .interrupt_callback = nullptr,
        .user_data = nullptr, .driver_data = nullptr,
    };
    err = esp_lcd_touch_new_i2c_axs15231b(state->io, &touch_cfg, &state->touch);
    if (err != ESP_OK) {
        LOG_E(TAG, "Touch initialization failed: %s", esp_err_to_name(err));
        esp_lcd_panel_io_del(state->io); free(state); return ERROR_RESOURCE;
    }
    device_set_driver_data(device, state);
    return ERROR_NONE;
}
static error_t stop(Device* device) {
    auto* s = static_cast<AxsTouchInternal*>(device_get_driver_data(device));
    if (!s) return ERROR_NONE;
    if (s->touch) {
        if (esp_lcd_touch_del(s->touch) != ESP_OK) return ERROR_RESOURCE;
        s->touch = nullptr;
    }
    if (s->io) {
        if (esp_lcd_panel_io_del(s->io) != ESP_OK) return ERROR_RESOURCE;
        s->io = nullptr;
    }
    free(s);
    device_set_driver_data(device, nullptr);
    return ERROR_NONE;
}
static error_t read(Device* d, TickType_t) {
    auto* s = static_cast<AxsTouchInternal*>(device_get_driver_data(d));
    return esp_lcd_touch_read_data(s->touch) == ESP_OK ? ERROR_NONE : ERROR_RESOURCE;
}
static bool points(Device* d, uint16_t* x, uint16_t* y, uint16_t* strength, uint8_t* count, uint8_t max) {
    if (!count) return false;
    *count = 0;
    if (!x || !y || max == 0) return false;

    auto* s = static_cast<AxsTouchInternal*>(device_get_driver_data(d));
    if (!s || !s->touch) return false;

    // The Espressif AXS15231B implementation currently supports one touch point.
    esp_lcd_touch_point_data_t p[1] = {};
    uint8_t n = 0;
    if (esp_lcd_touch_get_data(s->touch, p, &n, 1) != ESP_OK) return false;

    *count = n > max ? max : n;
    if (*count > 0) {
        x[0] = p[0].x;
        y[0] = p[0].y;
        if (strength) strength[0] = p[0].strength;
    }
    return *count > 0;
}
static error_t sleep(Device* d) {
    auto* s = static_cast<AxsTouchInternal*>(device_get_driver_data(d));
    return esp_lcd_touch_enter_sleep(s->touch) == ESP_OK ? ERROR_NONE : ERROR_RESOURCE;
}
static error_t wake(Device* d) {
    auto* s = static_cast<AxsTouchInternal*>(device_get_driver_data(d));
    return esp_lcd_touch_exit_sleep(s->touch) == ESP_OK ? ERROR_NONE : ERROR_RESOURCE;
}
static error_t unsupported_set(Device*, bool) { return ERROR_NOT_SUPPORTED; }
static error_t unsupported_get(Device*, bool*) { return ERROR_NOT_SUPPORTED; }
static const TouchApi touch_api = {
    .enter_sleep = sleep, .exit_sleep = wake, .read_data = read, .get_touched_points = points,
    .set_swap_xy = unsupported_set, .get_swap_xy = unsupported_get,
    .set_mirror_x = unsupported_set, .get_mirror_x = unsupported_get,
    .set_mirror_y = unsupported_set, .get_mirror_y = unsupported_get,
};
Driver axs15231b_touch_driver = {
    .name = "axs15231b-touch",
    .compatible = (const char*[]) { "esp,axs15231b-touch", nullptr },
    .start_device = start, .stop_device = stop, .probe = nullptr,
    .api = &touch_api, .device_type = &TOUCH_TYPE, .internal = nullptr
};
