#pragma once

#include <stdint.h>

namespace media {
enum class Mode : uint8_t { Auto, Usb, Bluetooth };
enum class Link : uint8_t { None, Usb, Bluetooth };
enum class Key : uint16_t {
    Previous = 0xB6,
    PlayPause = 0xCD,
    Next = 0xB5,
    VolumeUp = 0xE9,
    VolumeDown = 0xEA,
};

void begin();
Link activeLink(Mode mode);
bool enqueue(Key key, Mode mode);
void update(uint32_t now);
bool takeSent(Key &key);
bool idle();
void setBattery(uint8_t percent);
}
