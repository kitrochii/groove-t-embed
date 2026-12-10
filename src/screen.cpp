#include "screen.h"

#include <TFT_eSPI.h>

namespace {
constexpr uint8_t backlight = 21;
constexpr uint8_t backlightChannel = 0;

constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

constexpr uint16_t canvas = rgb(12, 15, 15);
constexpr uint16_t panel = rgb(22, 27, 27);
constexpr uint16_t frame = rgb(46, 55, 53);
constexpr uint16_t ink = rgb(241, 245, 239);
constexpr uint16_t muted = rgb(156, 169, 162);
constexpr uint16_t groove = rgb(43, 52, 50);
constexpr uint16_t vinyl = rgb(15, 19, 19);
constexpr uint16_t accents[] = {rgb(218, 249, 114), rgb(200, 178, 255), rgb(255, 195, 115)};

TFT_eSPI tft;
TFT_eSprite sprite(&tft);
bool buffered = false;
TFT_eSPI *draw = &sprite;

void text(const char *label, int x, int y, int font, uint16_t color) {
    draw->setTextColor(color);
    draw->drawString(label, x, y, font);
}

void rightText(const char *label, int right, int y, int font, uint16_t color) {
    text(label, right - draw->textWidth(label, font), y, font, color);
}

void caption(const char *label, int x, int y, uint16_t color) {
    char glyph[] = " ";
    for (; *label; ++label, x += 8) {
        glyph[0] = *label;
        text(glyph, x, y, 1, color);
    }
}

void transportIcon(Notice key, int x, int y, uint16_t color) {
    if (key == Notice::Previous) {
        draw->fillRect(x, y, 2, 10, color);
        draw->fillTriangle(x + 3, y + 5, x + 10, y, x + 10, y + 9, color);
    } else if (key == Notice::Next) {
        draw->fillRect(x + 9, y, 2, 10, color);
        draw->fillTriangle(x + 1, y, x + 8, y + 5, x + 1, y + 9, color);
    } else if (key == Notice::VolumeDown || key == Notice::VolumeUp) {
        draw->fillRect(x + 1, y + 4, 9, 2, color);
        if (key == Notice::VolumeUp) draw->fillRect(x + 5, y + 1, 2, 8, color);
    } else if (key == Notice::None) {
        draw->fillRect(x, y + 3, 4, 4, color);
        draw->fillTriangle(x + 2, y + 5, x + 6, y, x + 6, y + 9, color);
        draw->drawFastVLine(x + 9, y + 2, 6, color);
    } else {
        draw->fillRect(x + 2, y, 2, 10, color);
        draw->fillRect(x + 7, y, 2, 10, color);
    }
}

void header(const ScreenState &state, uint16_t accent) {
    draw->fillCircle(18, 16, 5, accent);
    draw->fillCircle(18, 16, 2, canvas);
    caption("GROOVE", 30, 13, ink);
    draw->drawFastVLine(84, 11, 12, frame);
    caption(state.menu ? "SETUP" : "MEDIA DIAL", 94, 13, muted);

    char level[6] = "--";
    if (state.battery >= 0) snprintf(level, sizeof(level), "%d%%", state.battery);
    rightText(level, 280, 9, 2, state.charging ? accent : muted);
    draw->drawRoundRect(287, 11, 18, 11, 2, muted);
    draw->fillRect(305, 14, 2, 5, muted);
    const int chargeWidth = state.battery * 12 / 100;
    if (chargeWidth > 0) {
        draw->fillRect(290, 14, chargeWidth, 5, state.charging ? accent : ink);
    }
}

void record(uint8_t phase, uint16_t accent) {
    constexpr int centerX = 64;
    constexpr int centerY = 79;
    draw->fillCircle(centerX, centerY, 37, vinyl);
    draw->drawCircle(centerX, centerY, 37, frame);
    for (int r = 19; r <= 34; r += 5) draw->drawCircle(centerX, centerY, r, groove);
    draw->fillCircle(centerX, centerY, 13, accent);
    draw->fillCircle(centerX, centerY, 3, vinyl);
    draw->drawFastHLine(centerX - 5, centerY + 6, 11, vinyl);

    const float angle = phase * (TWO_PI / 32.0f) - PI / 3.0f;
    const int x = centerX + lroundf(30 * cosf(angle));
    const int y = centerY + lroundf(30 * sinf(angle));
    draw->fillCircle(x, y, 2, accent);
}

void shortcut(int x, int width, Notice key, Notice notice, uint16_t accent,
              const char *label) {
    const bool lit = key != Notice::None && key == notice;
    const uint16_t fill = lit ? accent : panel;
    const uint16_t color = lit ? canvas : ink;
    draw->fillRoundRect(x, 135, width, 25, 7, fill);
    if (!lit) draw->drawRoundRect(x, 135, width, 25, 7, frame);
    const int content = draw->textWidth(label, 1) + 17;
    const int start = x + (width - content) / 2;
    transportIcon(key, start, 143, color);
    text(label, start + 17, 144, 1, color);
}

void home(const ScreenState &state, uint16_t accent) {
    draw->fillRoundRect(12, 32, 296, 94, 14, panel);
    draw->drawRoundRect(12, 32, 296, 94, 14, frame);
    record(state.recordPhase, accent);
    draw->drawFastVLine(113, 48, 62, frame);

    const char *status = "STANDBY";
    const char *title = "No link";
    const char *detail = "Pair BLE or connect USB";

    switch (state.link) {
        case media::Link::Usb:
            status = "USB / CONNECTED";
            break;
        case media::Link::Bluetooth:
            status = "BLE / CONNECTED";
            break;
        case media::Link::None:
            if (state.settings.mode == media::Mode::Usb) detail = "Connect a USB data cable";
            if (state.settings.mode == media::Mode::Bluetooth) detail = "Pair Groove Media Dial";
            break;
    }
    if (state.link != media::Link::None) {
        title = "Ready";
        detail = "Hold + turn for volume";
        switch (state.notice) {
            case Notice::Previous: title = "Previous"; break;
            case Notice::PlayPause: title = "Play / Pause"; break;
            case Notice::Next: title = "Next track"; break;
            case Notice::VolumeDown: title = "Volume down"; break;
            case Notice::VolumeUp: title = "Volume up"; break;
            case Notice::Busy: title = "Please wait"; break;
            case Notice::None: break;
        }
        if (state.notice == Notice::Busy) detail = "Media keys are queued";
        else if (state.notice != Notice::None) detail = "Media key sent";

        if (state.volumeHeld && state.notice != Notice::VolumeDown &&
            state.notice != Notice::VolumeUp && state.notice != Notice::Busy) {
            title = "Volume";
            detail = "Turn to adjust";
        }
    }

    const uint16_t statusColor = state.link == media::Link::None ? muted : accent;
    draw->fillCircle(129, 50, 2, statusColor);
    caption(status, 138, 47, statusColor);
    text(title, 126, 62, 4, ink);
    text(detail, 126, 98, 2, muted);

    if (state.volumeHeld) {
        shortcut(12, 83, Notice::VolumeDown, state.notice, accent, "QUIETER");
        shortcut(101, 118, Notice::None, state.notice, accent, "VOLUME");
        shortcut(225, 83, Notice::VolumeUp, state.notice, accent, "LOUDER");
    } else {
        shortcut(12, 83, Notice::Previous, state.notice, accent, "PREV");
        shortcut(101, 118, Notice::PlayPause, state.notice, accent, "PLAY / PAUSE");
        shortcut(225, 83, Notice::Next, state.notice, accent, "NEXT");
    }
}

void menu(const ScreenState &state, uint16_t accent) {
    const char *labels[] = {"Connection", "Brightness", "Accent", "Dial direction"};
    const char *modes[] = {"Auto", "USB", "Bluetooth"};
    const char *themes[] = {"Lime", "Lilac", "Amber"};
    char brightness[6];
    snprintf(brightness, sizeof(brightness), "%u%%",
             unsigned(brightnessPercent[state.settings.brightness]));
    const char *values[] = {
        modes[static_cast<uint8_t>(state.settings.mode)],
        brightness,
        themes[static_cast<uint8_t>(state.settings.accent)],
        state.settings.reverse ? "Reversed" : "Normal",
    };

    for (int i = 0; i < static_cast<int>(Setting::Count); ++i) {
        const int y = 31 + i * 27;
        const bool selected = i == static_cast<int>(state.selected);
        const bool editing = selected && state.editing;
        draw->fillRoundRect(12, y, 296, 24, 6, editing ? accent : panel);
        draw->drawRoundRect(12, y, 296, 24, 6, selected ? accent : frame);
        if (selected) draw->fillCircle(24, y + 12, 2, editing ? canvas : accent);
        text(labels[i], 34, y + 4, 2, editing ? canvas : ink);
        rightText(values[i], editing ? 286 : 296, y + 4, 2, editing ? canvas : muted);
        if (editing) draw->fillTriangle(294, y + 8, 299, y + 12, 294, y + 16, canvas);
    }

    text(state.editing ? "TURN TO ADJUST" : "TURN TO SELECT", 13, 151, 1, muted);
    rightText(state.editing ? "CLICK SAVE  /  BACK CANCEL" : "CLICK EDIT  /  BACK EXIT",
              307, 151, 1, ink);
}

void sleepHint(uint8_t progress, uint16_t accent) {
    draw->fillRect(0, 130, screenWidth, 40, canvas);
    const bool ready = progress == 100;
    caption(ready ? "RELEASE TO SLEEP" : "HOLD BACK TO SLEEP", 13, 137, ink);
    draw->fillRoundRect(13, 153, 294, 5, 2, frame);
    if (progress > 0) draw->fillRoundRect(13, 153, 294 * progress / 100, 5, 2, accent);
}
}

void beginScreen() {
    pinMode(backlight, OUTPUT);
    digitalWrite(backlight, LOW);
    tft.init();
    tft.setRotation(3);
    tft.fillScreen(canvas);
    sprite.setColorDepth(16);
    buffered = sprite.createSprite(screenWidth, screenHeight) != nullptr;
    draw = buffered ? static_cast<TFT_eSPI *>(&sprite) : &tft;
    ledcSetup(backlightChannel, 5000, 8);
    ledcAttachPin(backlight, backlightChannel);
}

void drawScreen(const ScreenState &state) {
    const uint16_t accent = accents[static_cast<uint8_t>(state.settings.accent)];
    draw->fillRect(0, 0, screenWidth, screenHeight, canvas);
    header(state, accent);
    if (state.menu) menu(state, accent);
    else home(state, accent);
    if (state.sleepProgress >= 0) sleepHint(state.sleepProgress, accent);
    if (buffered) sprite.pushSprite(0, 0);
    ledcWrite(backlightChannel, brightnessPercent[state.settings.brightness] * 255 / 100);
}

void sleepScreen() {
    ledcWrite(backlightChannel, 0);
    tft.writecommand(TFT_DISPOFF);
    tft.writecommand(TFT_SLPIN);
}
