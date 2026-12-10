#include "media.h"

#include <Arduino.h>
#include <NimBLEDevice.h>
#include <NimBLEHIDDevice.h>
#include <USB.h>
#include <USBHIDConsumerControl.h>
#include <atomic>
#include <tusb.h>

namespace media {
namespace {
constexpr char deviceName[] = "Groove Media Dial";
constexpr uint16_t noPeer = BLE_HS_CONN_HANDLE_NONE;
constexpr uint8_t reportId = 1;
constexpr uint32_t pressMs = 25;
constexpr uint32_t gapMs = 12;

USBHIDConsumerControl usbConsumer;
NimBLEHIDDevice *bleHid = nullptr;
NimBLECharacteristic *bleReport = nullptr;
std::atomic<uint16_t> encryptedPeer{noPeer};
std::atomic<uint16_t> subscribedPeer{noPeer};

// One 16-bit Consumer Page usage per report; zero releases the control.
uint8_t reportMap[] = {
    0x05, 0x0C,             // Usage Page: Consumer
    0x09, 0x01,             // Usage: Consumer Control
    0xA1, 0x01,             // Collection: Application
    0x85, reportId,
    0x15, 0x00,             // Logical minimum
    0x26, 0xFF, 0x03,       // Logical maximum
    0x19, 0x00,             // Usage minimum
    0x2A, 0xFF, 0x03,       // Usage maximum
    0x75, 0x10,             // Report size
    0x95, 0x01,             // Report count
    0x81, 0x00,             // Input: Data, Array, Absolute
    0xC0,
};

class ServerEvents : public NimBLEServerCallbacks {
    void onConnect(NimBLEServer *, NimBLEConnInfo &info) override {
        NimBLEDevice::startSecurity(info.getConnHandle());
    }

    void onAuthenticationComplete(NimBLEConnInfo &info) override {
        if (info.isEncrypted()) encryptedPeer = info.getConnHandle();
    }

    void onDisconnect(NimBLEServer *, NimBLEConnInfo &, int) override {
        encryptedPeer = noPeer;
        subscribedPeer = noPeer;
    }
};

class ReportEvents : public NimBLECharacteristicCallbacks {
    void onSubscribe(NimBLECharacteristic *, NimBLEConnInfo &info, uint16_t flags) override {
        uint16_t peer = info.getConnHandle();
        subscribedPeer = (flags & 1) ? peer : noPeer;
        if (info.isEncrypted()) encryptedPeer = peer;
    }
};

ServerEvents serverEvents;
ReportEvents reportEvents;

struct Command {
    Key key;
    Link link;
    uint16_t peer;
};

constexpr uint8_t queueSize = 24;
Command queue[queueSize];
uint8_t head = 0;
uint8_t count = 0;
Command pressed{};
bool releasePending = false;
uint32_t dueAt = 0;
bool waiting = false;
Key sentKey{};
bool sent = false;

uint16_t readyPeer() {
    uint16_t peer = subscribedPeer;
    return peer == encryptedPeer ? peer : noPeer;
}

bool connected(const Command &command) {
    if (command.link == Link::Usb) return tud_mounted();
    return command.peer != noPeer && command.peer == readyPeer();
}

bool send(const Command &command, uint16_t usage) {
    if (command.link == Link::Usb) {
        if (!tud_hid_ready()) return false;
        return usage ? usbConsumer.press(usage) : usbConsumer.release();
    }
    const uint8_t value[] = { uint8_t(usage), uint8_t(usage >> 8) };
    return bleReport->notify(value, sizeof(value), command.peer);
}
}

void begin() {
    USB.productName(deviceName);
    USB.manufacturerName("Groove");
    usbConsumer.begin();
    USB.begin();

    if (!NimBLEDevice::init(deviceName)) return;
    NimBLEDevice::setSecurityAuth(true, false, true); // Bonded Just Works.
    NimBLEDevice::setSecurityIOCap(BLE_HS_IO_NO_INPUT_OUTPUT);
    auto *server = NimBLEDevice::createServer();
    server->setCallbacks(&serverEvents, false);
    server->advertiseOnDisconnect(true);

    bleHid = new NimBLEHIDDevice(server);
    bleHid->setManufacturer("Groove");
    bleHid->setPnp(0x02, USB.VID(), USB.PID(), 0x0100); // USB-IF IDs from the USB descriptor.
    bleHid->setHidInfo(0, 0x02); // Normally connectable.
    bleHid->setReportMap(reportMap, sizeof(reportMap));
    bleReport = bleHid->getInputReport(reportId);
    const uint8_t released[] = {0, 0};
    bleReport->setValue(released, sizeof(released));
    bleReport->setCallbacks(&reportEvents);
    bleHid->startServices();
    server->start();

    auto *advertising = NimBLEDevice::getAdvertising();
    advertising->setName(deviceName);
    advertising->setAppearance(GENERIC_HID);
    advertising->addServiceUUID(bleHid->getHidService()->getUUID());
    advertising->enableScanResponse(true);
    advertising->start();
}

Link activeLink(Mode mode) {
    if (mode != Mode::Bluetooth && tud_ready()) return Link::Usb;
    if (mode != Mode::Usb && readyPeer() != noPeer) return Link::Bluetooth;
    return Link::None;
}

bool enqueue(Key key, Mode mode) {
    const Link link = activeLink(mode);
    if (count == queueSize || link == Link::None) return false;
    const uint16_t peer = link == Link::Bluetooth ? readyPeer() : noPeer;
    if (link == Link::Bluetooth && peer == noPeer) return false;
    queue[(head + count) % queueSize] = {key, link, peer};
    ++count;
    return true;
}

void update(uint32_t now) {
    if (waiting && static_cast<int32_t>(now - dueAt) < 0) return;
    waiting = false;

    if (releasePending) {
        if (connected(pressed) && !send(pressed, 0)) return;
        releasePending = false;
        waiting = true;
        dueAt = millis() + gapMs;
        return;
    }

    while (count > 0) {
        const Command &command = queue[head];
        if (connected(command)) {
            if (!send(command, static_cast<uint16_t>(command.key))) return;
            pressed = command;
            releasePending = true;
            sentKey = command.key;
            sent = true;
            dueAt = millis() + pressMs;
            waiting = true;
        }
        head = (head + 1) % queueSize;
        --count;
        if (releasePending) return;
    }
}

bool takeSent(Key &key) {
    if (!sent) return false;
    sent = false;
    key = sentKey;
    return true;
}

bool idle() {
    return count == 0 && !releasePending;
}

void setBattery(uint8_t percent) {
    if (bleHid) bleHid->setBatteryLevel(percent, true);
}
}
