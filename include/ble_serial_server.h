#pragma once

#include <Arduino.h>
#include <NimBLEDevice.h>

// BLE UART (Nordic UART Service layout) exposed as an Arduino Stream, so the robot code can keep
// using print/println/write/available/read exactly like the old Bluetooth Classic serial port.
//   Service  6E400001-B5A0-F393-E0A9-E50E24DCCA9E
//   RX char  6E400002-...  (client writes commands here)
//   TX char  6E400003-...  (robot notifies output here)
class BleSerialServer : public Stream
{
public:
    static constexpr const char *kServiceUuid = "6E400001-B5A0-F393-E0A9-E50E24DCCA9E";
    static constexpr const char *kRxUuid = "6E400002-B5A0-F393-E0A9-E50E24DCCA9E";
    static constexpr const char *kTxUuid = "6E400003-B5A0-F393-E0A9-E50E24DCCA9E";

    bool begin(const char *deviceName);

    // True once a client is connected AND has enabled notifications on the TX characteristic.
    bool connected() const;
    void disconnect();

    // Pumps queued output to the radio. Call from loop(); write() also calls it while waiting.
    void service();

    // Returns true once per disconnect, with the raw NimBLE reason and how long the link was up.
    bool takeDisconnectEvent(int &reason, uint32_t &connectedMs);
    static const char *describeDisconnect(int reason);

    // One-line summary of the negotiated connection interval, latency, supervision timeout and MTU.
    String linkSummary();

    int available() override;
    int read() override;
    int peek() override;
    void flush() override;
    size_t write(uint8_t value) override;
    size_t write(const uint8_t *buffer, size_t size) override;
    using Print::write;

private:
    static constexpr uint16_t kTxSize = 2048;
    static constexpr uint16_t kRxSize = 512;
    static constexpr uint16_t kMaxPayload = 244;
    static constexpr uint32_t kTxTimeoutMs = 2500U;

    class ServerCallbacks : public NimBLEServerCallbacks
    {
    public:
        explicit ServerCallbacks(BleSerialServer &owner) : owner_(owner) {}
        void onConnect(NimBLEServer *server, NimBLEConnInfo &connInfo) override;
        void onDisconnect(NimBLEServer *server, NimBLEConnInfo &connInfo, int reason) override;
        void onMTUChange(uint16_t mtu, NimBLEConnInfo &connInfo) override;

    private:
        BleSerialServer &owner_;
    };

    class RxCallbacks : public NimBLECharacteristicCallbacks
    {
    public:
        explicit RxCallbacks(BleSerialServer &owner) : owner_(owner) {}
        void onWrite(NimBLECharacteristic *characteristic, NimBLEConnInfo &connInfo) override;

    private:
        BleSerialServer &owner_;
    };

    class TxCallbacks : public NimBLECharacteristicCallbacks
    {
    public:
        explicit TxCallbacks(BleSerialServer &owner) : owner_(owner) {}
        void onSubscribe(NimBLECharacteristic *characteristic, NimBLEConnInfo &connInfo, uint16_t subValue) override;

    private:
        BleSerialServer &owner_;
    };

    void pushRx(const uint8_t *data, size_t length);
    uint16_t txUsed() const;

    ServerCallbacks serverCallbacks_{*this};
    RxCallbacks rxCallbacks_{*this};
    TxCallbacks txCallbacks_{*this};

    NimBLEServer *server_ = nullptr;
    NimBLECharacteristic *txChar_ = nullptr;

    volatile bool clientConnected_ = false;
    volatile bool subscribed_ = false;
    volatile uint16_t connHandle_ = BLE_HS_CONN_HANDLE_NONE;
    volatile uint16_t mtu_ = 23;
    volatile bool disconnectPending_ = false;
    volatile int disconnectReason_ = 0;
    volatile uint32_t connectedAtMs_ = 0;
    volatile uint32_t sessionMs_ = 0;

    // RX: written by the BLE host task, read by loop().
    uint8_t rxBuf_[kRxSize];
    volatile uint16_t rxHead_ = 0;
    volatile uint16_t rxTail_ = 0;

    // TX: only touched from the loop() task.
    uint8_t txBuf_[kTxSize];
    uint16_t txHead_ = 0;
    uint16_t txTail_ = 0;
};
