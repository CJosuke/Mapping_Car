#include "ble_serial_server.h"

void BleSerialServer::ServerCallbacks::onConnect(NimBLEServer *server, NimBLEConnInfo &connInfo)
{
    owner_.connHandle_ = connInfo.getConnHandle();
    owner_.mtu_ = connInfo.getMTU();
    owner_.connectedAtMs_ = millis();
    owner_.clientConnected_ = true;
    // Ask for a short interval and a long supervision timeout (6 s, the most Apple central devices
    // accept) so a burst of motor noise does not drop the link.
    server->updateConnParams(connInfo.getConnHandle(), 12, 24, 0, 600);
}

void BleSerialServer::ServerCallbacks::onDisconnect(NimBLEServer *server, NimBLEConnInfo &connInfo, int reason)
{
    (void)connInfo;
    owner_.disconnectReason_ = reason;
    owner_.sessionMs_ = millis() - owner_.connectedAtMs_;
    owner_.disconnectPending_ = true;
    owner_.clientConnected_ = false;
    owner_.subscribed_ = false;
    owner_.connHandle_ = BLE_HS_CONN_HANDLE_NONE;
    owner_.mtu_ = 23;
    server->startAdvertising();
}

void BleSerialServer::ServerCallbacks::onMTUChange(uint16_t mtu, NimBLEConnInfo &connInfo)
{
    (void)connInfo;
    owner_.mtu_ = mtu;
}

void BleSerialServer::RxCallbacks::onWrite(NimBLECharacteristic *characteristic, NimBLEConnInfo &connInfo)
{
    (void)connInfo;
    const NimBLEAttValue &value = characteristic->getValue();
    owner_.pushRx(value.data(), value.length());
}

void BleSerialServer::TxCallbacks::onSubscribe(NimBLECharacteristic *characteristic, NimBLEConnInfo &connInfo, uint16_t subValue)
{
    (void)characteristic;
    (void)connInfo;
    owner_.subscribed_ = (subValue & 0x0001U) != 0U;
}

bool BleSerialServer::begin(const char *deviceName)
{
    NimBLEDevice::init(deviceName);
    NimBLEDevice::setPower(9);
    NimBLEDevice::setMTU(247);

    server_ = NimBLEDevice::createServer();
    server_->setCallbacks(&serverCallbacks_, false);
    server_->advertiseOnDisconnect(true);

    NimBLEService *service = server_->createService(kServiceUuid);

    NimBLECharacteristic *rxChar = service->createCharacteristic(kRxUuid, NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR);
    rxChar->setCallbacks(&rxCallbacks_);

    txChar_ = service->createCharacteristic(kTxUuid, NIMBLE_PROPERTY::NOTIFY);
    txChar_->setCallbacks(&txCallbacks_);

    server_->start();

    NimBLEAdvertising *advertising = NimBLEDevice::getAdvertising();
    advertising->addServiceUUID(kServiceUuid);
    advertising->setName(deviceName);
    advertising->enableScanResponse(true);
    return advertising->start();
}

bool BleSerialServer::connected() const
{
    return clientConnected_ && subscribed_;
}

bool BleSerialServer::takeDisconnectEvent(int &reason, uint32_t &connectedMs)
{
    if (!disconnectPending_)
    {
        return false;
    }
    reason = disconnectReason_;
    connectedMs = sessionMs_;
    disconnectPending_ = false;
    return true;
}

// NimBLE reports standard HCI errors as 0x200 + code.
const char *BleSerialServer::describeDisconnect(int reason)
{
    const int code = (reason >= 0x200) ? (reason - 0x200) : reason;
    switch (code)
    {
    case 0x08:
        return "supervision timeout (link lost: out of range, interference, or the other side stalled or reset)";
    case 0x13:
        return "remote user terminated the connection";
    case 0x14:
        return "remote terminated: low resources";
    case 0x15:
        return "remote terminated: power off";
    case 0x16:
        return "local host terminated the connection";
    case 0x22:
        return "link layer response timeout";
    case 0x3D:
        return "connection terminated: MIC failure";
    case 0x3E:
        return "connection failed to be established";
    default:
        return "other";
    }
}

void BleSerialServer::disconnect()
{
    if (server_ != nullptr && clientConnected_)
    {
        server_->disconnect(connHandle_);
    }
}

uint16_t BleSerialServer::txUsed() const
{
    return static_cast<uint16_t>((txHead_ + kTxSize - txTail_) % kTxSize);
}

void BleSerialServer::pushRx(const uint8_t *data, size_t length)
{
    for (size_t i = 0; i < length; ++i)
    {
        const uint16_t next = static_cast<uint16_t>((rxHead_ + 1U) % kRxSize);
        if (next == rxTail_)
        {
            return;
        }
        rxBuf_[rxHead_] = data[i];
        rxHead_ = next;
    }
}

void BleSerialServer::service()
{
    if (!connected())
    {
        txHead_ = 0;
        txTail_ = 0;
        return;
    }

    uint8_t chunk[kMaxPayload];
    for (int sent = 0; sent < 6 && txUsed() > 0; ++sent)
    {
        const uint16_t mtu = mtu_;
        uint16_t payload = (mtu > 3U) ? static_cast<uint16_t>(mtu - 3U) : 20U;
        if (payload > kMaxPayload)
        {
            payload = kMaxPayload;
        }

        const uint16_t count = (txUsed() < payload) ? txUsed() : payload;
        for (uint16_t i = 0; i < count; ++i)
        {
            chunk[i] = txBuf_[(txTail_ + i) % kTxSize];
        }

        // A false return means the radio queue is full; keep the bytes and retry next pass.
        if (!txChar_->notify(chunk, count, connHandle_))
        {
            break;
        }
        txTail_ = static_cast<uint16_t>((txTail_ + count) % kTxSize);
    }
}

String BleSerialServer::linkSummary()
{
    if (server_ == nullptr || !clientConnected_)
    {
        return String("[BLE] no client connected");
    }

    const NimBLEConnInfo info = server_->getPeerInfoByHandle(connHandle_);
    return String("[BLE] link: interval ") + String(info.getConnInterval() * 1.25f, 1) + " ms, latency " + info.getConnLatency() +
           ", supervision timeout " + (static_cast<uint32_t>(info.getConnTimeout()) * 10U) + " ms, MTU " + info.getMTU() +
           ", TX power " + NimBLEDevice::getPower() + " dBm";
}

int BleSerialServer::available()
{
    return static_cast<int>((rxHead_ + kRxSize - rxTail_) % kRxSize);
}

int BleSerialServer::read()
{
    if (rxHead_ == rxTail_)
    {
        return -1;
    }
    const uint8_t value = rxBuf_[rxTail_];
    rxTail_ = static_cast<uint16_t>((rxTail_ + 1U) % kRxSize);
    return value;
}

int BleSerialServer::peek()
{
    return (rxHead_ == rxTail_) ? -1 : rxBuf_[rxTail_];
}

void BleSerialServer::flush()
{
    const uint32_t startMs = millis();
    while (connected() && txUsed() > 0 && (millis() - startMs) < kTxTimeoutMs)
    {
        service();
        delay(1);
    }
}

size_t BleSerialServer::write(uint8_t value)
{
    return write(&value, 1);
}

// Queues bytes for the radio. Blocks (up to kTxTimeoutMs) only when the queue is full, which is
// what paces a large map dump to the link speed. With no subscribed client the bytes are dropped
// immediately so the robot never stalls waiting for a listener.
size_t BleSerialServer::write(const uint8_t *buffer, size_t size)
{
    if (!connected())
    {
        return size;
    }

    const uint32_t startMs = millis();
    for (size_t i = 0; i < size; ++i)
    {
        while (static_cast<uint16_t>((txHead_ + 1U) % kTxSize) == txTail_)
        {
            service();
            if (!connected() || (millis() - startMs) > kTxTimeoutMs)
            {
                return i;
            }
            delay(1);
        }
        txBuf_[txHead_] = buffer[i];
        txHead_ = static_cast<uint16_t>((txHead_ + 1U) % kTxSize);
    }

    service();
    return size;
}
