#include "media.h"
#include "screen.h"

#include <Arduino.h>
#include <Preferences.h>
#include <Wire.h>
#include <driver/rtc_io.h>
#include <esp_sleep.h>
#include <soc/gpio_struct.h>

namespace {
constexpr uint8_t encoderA = 4;
constexpr uint8_t encoderB = 5;
constexpr uint8_t encoderSwitch = 0;
constexpr gpio_num_t backPin = GPIO_NUM_6;
constexpr uint8_t powerEnable = 15;
constexpr uint8_t sda = 8;
constexpr uint8_t scl = 18;
constexpr uint8_t batteryGauge = 0x55;
constexpr uint8_t charger = 0x6B;
constexpr uint32_t debounceMs = 25;
constexpr uint32_t doubleClickMs = 300;
constexpr uint32_t sleepHoldMs = 1500;
constexpr uint32_t hintAfterMs = 220;
constexpr uint32_t feedbackMs = 950;
constexpr uint32_t batteryPeriodMs = 2500;

struct Button {
    uint8_t pin;
    bool rawDown = false;
    bool down = false;
    uint32_t changedAt = 0;

    explicit Button(uint8_t pin) : pin(pin) {}

    void begin() {
        pinMode(pin, INPUT_PULLUP);
        down = rawDown = digitalRead(pin) == LOW;
        changedAt = millis();
    }

    bool update(uint32_t now) {
        const bool reading = digitalRead(pin) == LOW;
        if (reading != rawDown) {
            rawDown = reading;
            changedAt = now;
        }
        if (down == rawDown || now - changedAt < debounceMs) return false;
        down = rawDown;
        return true;
    }
};

ScreenState ui;
Settings savedSettings;
Preferences preferences;
Button selectButton(encoderSwitch);
Button backButton(backPin);
enum class DialClick : uint8_t { Idle, WaitingForSecond, SecondPressed };
DialClick dialClick = DialClick::Idle;
uint32_t firstReleaseAt = 0;
bool selectUsed = false;
bool backArmed = false;
bool dirty = true;
bool i2cReady = false;
uint32_t backDownAt = 0;
uint32_t noticeAt = 0;
uint32_t batteryAt = 0;
uint32_t drawAt = 0;
bool sleeping = false;
uint32_t sleepRequestedAt = 0;

// The board has detents at both 00 and 11. Count two legal transitions per click.
DRAM_ATTR const int8_t transitions[] = {
     0,  1, -1,  0,
    -1,  0,  0,  1,
     1,  0,  0, -1,
     0, -1,  1,  0,
};
volatile uint32_t dialPosition = 0;
uint32_t lastDialPosition = 0;
uint8_t dialState = 0;
int8_t dialEdges = 0;

uint8_t IRAM_ATTR readDial() {
    const uint32_t pins = GPIO.in;
    return ((pins >> encoderA) & 1) | (((pins >> encoderB) & 1) << 1);
}

void IRAM_ATTR onDialChange() {
    const uint8_t next = readDial();
    if (next == dialState) return;
    const int8_t step = transitions[(dialState << 2) | next];
    dialState = next;
    dialEdges = step ? dialEdges + step : 0;
    if (next == 0 || next == 3) {
        if (dialEdges == 2) ++dialPosition;
        else if (dialEdges == -2) --dialPosition;
        dialEdges = 0;
    }
}

void loadSettings() {
    preferences.begin("groove", false);
    uint8_t mode = preferences.getUChar("mode", 0);
    uint8_t accent = preferences.getUChar("accent", 0);
    uint8_t brightness = preferences.getUChar("brightness", ui.settings.brightness);
    if (mode <= static_cast<uint8_t>(media::Mode::Bluetooth)) {
        ui.settings.mode = static_cast<media::Mode>(mode);
    }
    if (accent <= static_cast<uint8_t>(Accent::Amber)) {
        ui.settings.accent = static_cast<Accent>(accent);
    }
    if (brightness < sizeof(brightnessPercent)) ui.settings.brightness = brightness;
    ui.settings.reverse = preferences.getBool("reverse", false);
    savedSettings = ui.settings;
}

void saveSettings() {
    if (ui.settings.mode != savedSettings.mode) {
        preferences.putUChar("mode", static_cast<uint8_t>(ui.settings.mode));
    }
    if (ui.settings.brightness != savedSettings.brightness) {
        preferences.putUChar("brightness", ui.settings.brightness);
    }
    if (ui.settings.accent != savedSettings.accent) {
        preferences.putUChar("accent", static_cast<uint8_t>(ui.settings.accent));
    }
    if (ui.settings.reverse != savedSettings.reverse) {
        preferences.putBool("reverse", ui.settings.reverse);
    }
    savedSettings = ui.settings;
}

bool readRegister(uint8_t address, uint8_t reg, uint8_t *data, size_t length) {
    Wire.beginTransmission(address);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom(address, length) != length) return false;
    for (size_t i = 0; i < length; ++i) data[i] = Wire.read();
    return true;
}

void updateBattery() {
    if (!i2cReady) return;
    uint8_t soc[2];
    int8_t percent = -1;
    if (readRegister(batteryGauge, 0x2C, soc, sizeof(soc)) && soc[1] == 0 && soc[0] <= 100) {
        percent = soc[0];
    }
    uint8_t status;
    bool charging = false;
    if (readRegister(charger, 0x0B, &status, 1)) {
        const uint8_t chargeState = (status >> 3) & 3;
        charging = chargeState == 1 || chargeState == 2;
    }
    if (percent >= 0 && percent != ui.battery) media::setBattery(percent);
    dirty |= percent != ui.battery || charging != ui.charging;
    ui.battery = percent;
    ui.charging = charging;
}

void showNotice(Notice notice, uint32_t now) {
    ui.notice = notice;
    noticeAt = now;
    dirty = true;
}

void moveDial(int steps, uint32_t now) {
    // Keep navigation direction stable while previewing the direction setting.
    if (savedSettings.reverse) steps = -steps;

    if (!ui.menu) {
        if (ui.link == media::Link::None) return;
        const auto key = ui.volumeMode
            ? (steps > 0 ? media::Key::VolumeUp : media::Key::VolumeDown)
            : (steps > 0 ? media::Key::Next : media::Key::Previous);
        for (int i = 0; i < abs(steps); ++i) {
            if (!media::enqueue(key, savedSettings.mode)) {
                showNotice(Notice::Busy, now);
                break;
            }
        }
        return;
    }

    if (!ui.editing) {
        constexpr int options = static_cast<int>(Setting::Count);
        const int row = static_cast<int>(ui.selected);
        ui.selected = static_cast<Setting>((row + steps % options + options) % options);
    } else {
        switch (ui.selected) {
            case Setting::Link:
                ui.settings.mode = static_cast<media::Mode>(
                    constrain(static_cast<int>(ui.settings.mode) + steps, 0, 2));
                break;
            case Setting::Brightness:
                ui.settings.brightness = constrain(
                    ui.settings.brightness + steps, 0, int(sizeof(brightnessPercent)) - 1);
                break;
            case Setting::Accent:
                ui.settings.accent = static_cast<Accent>(
                    constrain(static_cast<int>(ui.settings.accent) + steps, 0, 2));
                break;
            case Setting::Direction:
                ui.settings.reverse = steps > 0;
                break;
            case Setting::Count:
                break;
        }
    }
    dirty = true;
}

void onSelect(uint32_t now) {
    if (ui.menu) {
        if (ui.editing) saveSettings();
        ui.editing = !ui.editing;
        dirty = true;
    } else if (ui.link != media::Link::None && !media::enqueue(media::Key::PlayPause, savedSettings.mode)) {
        showNotice(Notice::Busy, now);
    }
}

void updateHomeClick(bool selectChanged, uint32_t now) {
    if (selectChanged && selectButton.down && dialClick == DialClick::WaitingForSecond &&
        selectButton.changedAt - firstReleaseAt <= doubleClickMs) {
        dialClick = DialClick::SecondPressed;
    }

    // Let a second press at the edge of the window finish debouncing first.
    if (dialClick == DialClick::WaitingForSecond &&
        now - firstReleaseAt >= doubleClickMs + debounceMs) {
        dialClick = DialClick::Idle;
        onSelect(now);
    }

    if (!selectChanged || selectButton.down || selectUsed) return;
    if (dialClick == DialClick::SecondPressed) {
        dialClick = DialClick::Idle;
        ui.volumeMode = !ui.volumeMode;
        showNotice(Notice::None, now);
    } else {
        dialClick = DialClick::WaitingForSecond;
        firstReleaseAt = selectButton.changedAt;
    }
}

void updateDial(int steps, uint32_t now) {
    const bool selectChanged = selectButton.update(now);
    const bool selectHeld = selectButton.rawDown || selectButton.down;
    if (backButton.rawDown || backButton.down) {
        dialClick = DialClick::Idle;
        selectUsed = selectHeld;
        return;
    }

    if (ui.menu) {
        // Keep menu navigation immediate; double-click only applies on the home screen.
        if (steps != 0) moveDial(steps, now);
        if (selectChanged && selectButton.down && !selectUsed) onSelect(now);
    } else {
        updateHomeClick(selectChanged, now);
        if (steps != 0) moveDial(steps, now);
    }

    if (!selectHeld) selectUsed = false;
}

void shortBack() {
    dialClick = DialClick::Idle;
    if (ui.editing) {
        ui.settings = savedSettings;
        ui.editing = false;
    } else {
        ui.menu = !ui.menu;
        if (ui.menu) ui.selected = Setting::Link;
    }
    ui.notice = Notice::None;
    dirty = true;
}

void updateBack(uint32_t now) {
    if (backButton.update(now)) {
        if (backButton.down) {
            backDownAt = backButton.changedAt;
        } else if (backArmed) {
            if (backButton.changedAt - backDownAt >= sleepHoldMs) {
                sleeping = true;
                sleepRequestedAt = now;
                return;
            }
            shortBack();
        } else {
            // A wake-up press must not open the menu after boot.
            backArmed = true;
        }
    }
    int8_t progress = -1;
    if (backArmed && backButton.down) {
        const uint32_t held = now - backDownAt;
        if (held >= hintAfterMs) {
            progress = min(held - hintAfterMs, sleepHoldMs - hintAfterMs)
                       * 100 / (sleepHoldMs - hintAfterMs);
        }
    }
    dirty |= progress != ui.sleepProgress;
    ui.sleepProgress = progress;
}

void enterSleep() {
    // EXT0 is level-sensitive. Arm it only once the lever has been released.
    rtc_gpio_pullup_en(backPin);
    rtc_gpio_pulldown_dis(backPin);
    esp_sleep_enable_ext0_wakeup(backPin, 0);
    sleepScreen();
    delay(120);
    digitalWrite(powerEnable, LOW);
    esp_deep_sleep_start();
}
}

void setup() {
    // EXT0 may leave the wake pin in RTC mode after a standalone wake.
    rtc_gpio_deinit(backPin);
    pinMode(powerEnable, OUTPUT);
    digitalWrite(powerEnable, HIGH);
    for (uint8_t cs : {uint8_t(TFT_CS), uint8_t(12), uint8_t(13)}) {
        pinMode(cs, OUTPUT);
        digitalWrite(cs, HIGH);
    }
    pinMode(encoderA, INPUT_PULLUP);
    pinMode(encoderB, INPUT_PULLUP);
    dialState = readDial();
    attachInterrupt(encoderA, onDialChange, CHANGE);
    attachInterrupt(encoderB, onDialChange, CHANGE);
    selectButton.begin();
    selectUsed = selectButton.down;
    backButton.begin();
    backArmed = !backButton.down;

    loadSettings();
    beginScreen();
    drawScreen(ui);
    i2cReady = Wire.begin(sda, scl, 100000);
    Wire.setTimeOut(20);
    media::begin();
    updateBattery();
    batteryAt = millis();
    lastDialPosition = dialPosition;
}

void loop() {
    const uint32_t now = millis();
    media::update(now);
    updateBack(now);
    if (sleeping) {
        if (media::idle() || now - sleepRequestedAt >= 200) enterSleep();
        delay(1);
        return;
    }

    const media::Link link = media::activeLink(savedSettings.mode);
    if (link != ui.link) {
        ui.link = link;
        showNotice(Notice::None, now);
    }

    const uint32_t position = dialPosition;
    const int steps = static_cast<int32_t>(position - lastDialPosition);
    lastDialPosition = position;
    updateDial(steps, now);

    media::Key key;
    if (media::takeSent(key) && !ui.menu) {
        switch (key) {
            case media::Key::Previous:
                if (ui.volumeMode) break;
                ui.recordPhase = (ui.recordPhase + 29) % 32;
                showNotice(Notice::Previous, now);
                break;
            case media::Key::Next:
                if (ui.volumeMode) break;
                ui.recordPhase = (ui.recordPhase + 3) % 32;
                showNotice(Notice::Next, now);
                break;
            case media::Key::PlayPause:
                showNotice(Notice::PlayPause, now);
                break;
            case media::Key::VolumeDown:
                if (ui.volumeMode) showNotice(Notice::VolumeDown, now);
                break;
            case media::Key::VolumeUp:
                if (ui.volumeMode) showNotice(Notice::VolumeUp, now);
                break;
        }
    }
    if (ui.notice != Notice::None && now - noticeAt >= feedbackMs) showNotice(Notice::None, now);
    if (now - batteryAt >= batteryPeriodMs) {
        batteryAt = now;
        updateBattery();
    }
    if (dirty && now - drawAt >= 30) {
        drawAt = now;
        drawScreen(ui);
        dirty = false;
    }
    delay(1);
}
