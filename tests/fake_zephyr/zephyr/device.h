/* The parts of Zephyr that <stripseq/zephyr/led_strip.h> includes, for testing
 * the adapter on the host. Each file here stands for the Zephyr header of the
 * same name, and holds only what the adapter uses.
 *
 * The fake device remembers the last frame it was sent, and answers as told.
 */

#ifndef STRIPSEQ_TESTS_FAKE_ZEPHYR_DEVICE_H_
#define STRIPSEQ_TESTS_FAKE_ZEPHYR_DEVICE_H_

#include <cstddef>
#include <cstdint>

enum class DriverCall : uint8_t { None, UpdateRgb, UpdateChannels };

struct FakeDriver {
    DriverCall     last = DriverCall::None;
    const uint8_t* data = nullptr;
    size_t         count = 0;    /* pixels or channels, whichever the call counts */
    int            answer = 0;
};

/* A device is const in Zephyr, and what it changes is behind a pointer. */
struct device {
    FakeDriver* driver;
};

/* A node is named by its device. */
#define DEVICE_DT_GET(node_id) (&node_id)

#endif  /* STRIPSEQ_TESTS_FAKE_ZEPHYR_DEVICE_H_ */
