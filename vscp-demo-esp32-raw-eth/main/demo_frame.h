#ifndef VSCP_DEMO_FRAME_H
#define VSCP_DEMO_FRAME_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

enum {
    DEMO_HEADER_SIZE = 35,
    DEMO_FRAME_SIZE = 60,
    DEMO_CLASS_INFORMATION = 20,
    DEMO_CLASS_CONTROL = 30,
    DEMO_TYPE_BUTTON = 1,
    DEMO_TYPE_TURN_ON = 5,
    DEMO_TYPE_TURN_OFF = 6
};

static inline uint16_t demo_read16(const uint8_t *p)
{
    return ((uint16_t)p[0] << 8) | p[1];
}

static inline void demo_write16(uint8_t *p, uint16_t value)
{
    p[0] = (uint8_t)(value >> 8);
    p[1] = (uint8_t)value;
}

static inline void demo_button_frame(uint8_t frame[DEMO_FRAME_SIZE], const uint8_t mac[6],
                                     uint32_t timestamp, uint8_t zone, uint8_t subzone)
{
    memset(frame, 0, DEMO_FRAME_SIZE);
    memset(frame, 0xff, 6);
    for (size_t i = 0; i < 6; ++i) {
        frame[6 + i] = mac[i];
    }
    frame[12] = 0x25;
    frame[13] = 0x7e;
    frame[14] = 1;
    frame[21] = (uint8_t)(timestamp >> 24);
    frame[22] = (uint8_t)(timestamp >> 16);
    frame[23] = (uint8_t)(timestamp >> 8);
    frame[24] = (uint8_t)timestamp;
    demo_write16(frame + 29, DEMO_CLASS_INFORMATION);
    demo_write16(frame + 31, DEMO_TYPE_BUTTON);
    demo_write16(frame + 33, 7);
    frame[35] = 1;
    frame[36] = zone;
    frame[37] = subzone;
}

static inline bool demo_led_command(const uint8_t *frame, size_t length,
                                    uint8_t zone, uint8_t subzone, bool *on)
{
    if (length < DEMO_HEADER_SIZE || frame[12] != 0x25 || frame[13] != 0x7e ||
        frame[14] != 1 || demo_read16(frame + 29) != DEMO_CLASS_CONTROL) {
        return false;
    }

    uint16_t type = demo_read16(frame + 31);
    uint16_t size = demo_read16(frame + 33);
    if ((type != DEMO_TYPE_TURN_ON && type != DEMO_TYPE_TURN_OFF) ||
        size < 3 || size > 8 || size > length - DEMO_HEADER_SIZE ||
        (frame[36] != zone && frame[36] != 255) ||
        (frame[37] != subzone && frame[37] != 255)) {
        return false;
    }
    *on = type == DEMO_TYPE_TURN_ON;
    return true;
}

#endif
