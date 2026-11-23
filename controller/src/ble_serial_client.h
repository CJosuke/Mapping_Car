#pragma once

#include <Arduino.h>
#include <NimBLEDevice.h>

// BLE UART client (Nordic UART Service layout) exposed as an Arduino Stream. Mirrors the small
// slice of BluetoothSerial the controller used: begin / connect(name) / connected / disconnect /
// write / println / available / read.
class BleSerialClient : public Stream
{
public:
    static constexpr const char *kServiceUuid = "6E400001-B5A0-F393-E0A9-E50E24DCCA9E";
    static constexpr const char *kRxUuid = "6E400002-B5A0-F393-E0A9-E50E24DCCA9E";
    static constexpr const char *kTxUuid = "6E400003-B5A0-F393-E0A9-E50E24DCCA9E";

    bool begin(const char *localName);

    // Blocking: scans for the named robot (or any device advertising the service), connects,
    // discovers the UART characteristics and enables notifications. Returns true when ready.
    bool connect(const char *deviceName, uint32_t scanMs = 5000U);
    bool connected();
    void disconnect();
    int rssi();

    int available() override;
    int read() override;
    int peek() override;
    void flush() override {}
    size_t write(uint8_t value) override;
    size_t write(const uint8_t *buffer, size_t size) override;
    using Print::write;

    // Returns true once per disconnect, with the raw NimBLE reason and how long the link was up.
    bool takeDisconnectEvent(int &reason, uint32_t &connectedMs);
    static const char *describeDisconnect(int reason);

private:
    static constexpr uint16_t kRxSize = 1024;

    class ClientCallbacks : public NimBLEClientCallbacks
    {
    public:
        explicit ClientCallbacks(BleSerialClient &owner) : owner_(owner) {}
        void onDisconnect(NimBLEClient *client, int reason) override;

    private:
        BleSerialClient &owner_;
    };

    ClientCallbacks clientCallbacks_{*this};
    volatile bool disconnectPending_ = false;
    volatile int disconnectReason_ = 0;
    volatile uint32_t connectedAtMs_ = 0;
    volatile uint32_t sessionMs_ = 0;

    void pushRx(const uint8_t *data, size_t length);
    void releaseClient();

    NimBLEClient *client_ = nullptr;
    NimBLERemoteCharacteristic *writeChar_ = nullptr;
    bool ready_ = false;

    // Written by the BLE host task (notifications), read by loop().
    uint8_t rxBuf_[kRxSize];
    volatile uint16_t rxHead_ = 0;
    volatile uint16_t rxTail_ = 0;
};
