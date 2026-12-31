/* See device.h. */

#ifndef STRIPSEQ_TESTS_FAKE_ZEPHYR_LED_STRIP_H_
#define STRIPSEQ_TESTS_FAKE_ZEPHYR_LED_STRIP_H_

#include <zephyr/device.h>

struct led_rgb {
#ifdef CONFIG_LED_STRIP_RGB_SCRATCH
    uint8_t scratch;
#endif
    uint8_t r;
    uint8_t g;
    uint8_t b;
};

inline int led_strip_update_rgb(const struct device* dev, struct led_rgb* pixels,
                                size_t num_pixels) {
    dev->driver->last = DriverCall::UpdateRgb;
    dev->driver->data = reinterpret_cast<const uint8_t*>(pixels);
    dev->driver->count = num_pixels;
    return dev->driver->answer;
}

inline int led_strip_update_channels(const struct device* dev, uint8_t* channels,
                                     size_t num_channels) {
    dev->driver->last = DriverCall::UpdateChannels;
    dev->driver->data = channels;
    dev->driver->count = num_channels;
    return dev->driver->answer;
}

#endif  /* STRIPSEQ_TESTS_FAKE_ZEPHYR_LED_STRIP_H_ */
