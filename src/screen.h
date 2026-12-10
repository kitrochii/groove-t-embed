#pragma once

#include "media.h"

enum class Setting : uint8_t { Link, Brightness, Accent, Direction, Count };
enum class Accent : uint8_t { Lime, Lilac, Amber };
enum class Notice : uint8_t { None, Previous, PlayPause, Next, VolumeDown, VolumeUp, Busy };

struct Settings {
    media::Mode mode = media::Mode::Auto;
    uint8_t brightness = 4;
    Accent accent = Accent::Lime;
    bool reverse = false;
};

constexpr uint8_t brightnessPercent[] = {20, 35, 50, 70, 85, 100};
constexpr int screenWidth = 320;
constexpr int screenHeight = 170;

struct ScreenState {
    Settings settings;
    media::Link link = media::Link::None;
    int8_t battery = -1;
    bool charging = false;
    bool volumeHeld = false;
    bool menu = false;
    bool editing = false;
    Setting selected = Setting::Link;
    Notice notice = Notice::None;
    uint8_t recordPhase = 0;
    int8_t sleepProgress = -1;
};

void beginScreen();
void drawScreen(const ScreenState &state);
void sleepScreen();
