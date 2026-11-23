#include "ble_serial_client.h"

bool BleSerialClient::begin(const char *localName)
{
    const bool ok = NimBLEDevice::init(localName);
    NimBLEDevice::setPower(9);
    return ok;
}

int BleSerialClient::rssi()
{
    return connected() ? client_->getRssi() : 0;
}

void BleSerialClient::releaseClient()
{
    ready_ = false;
    writeChar_ = nullptr;
    if (client_ != nullptr)
    {
        if (client_->isConnected())
        {
            client_->disconnect();
        }
        NimBLEDevice::deleteClient(client_);
        client_ = nullptr;
    }
}

bool BleSerialClient::connect(const char *deviceName, uint32_t scanMs)
{
    releaseClient();
    rxHead_ = 0;
    rxTail_ = 0;

    NimBLEScan *scan = NimBLEDevice::getScan();
    scan->setActiveScan(true);
    scan->setInterval(100);
    scan->setWindow(99);
    scan->clearResults();
    NimBLEScanResults results = scan->getResults(scanMs, false);

    const NimBLEAdvertisedDevice *target = nullptr;
    const NimBLEUUID serviceUuid(kServiceUuid);
    for (int i = 0; i < results.getCount(); ++i)
    {
        const NimBLEAdvertisedDevice *candidate = results.getDevice(i);
        if (candidate->getName() == deviceName || candidate->isAdvertisingService(serviceUuid))
        {
            target = candidate;
            break;
        }
    }

    if (target == nullptr)
    {
        scan->clearResults();
        return false;
    }

    client_ = NimBLEDevice::createClient();
    client_->setConnectTimeout(5000);
    // 15-30 ms interval, no slave latency, 6 s supervision timeout (the library default is about 2.5 s).
    client_->setConnectionParams(12, 24, 0, 600);
    client_->setClientCallbacks(&clientCallbacks_, false);

    if (!client_->connect(target))
    {
        scan->clearResults();
        releaseClient();
        return false;
    }
    scan->clearResults();

    NimBLERemoteService *service = client_->getService(kServiceUuid);
    if (service == nullptr)
    {
        releaseClient();
        return false;
    }

    writeChar_ = service->getCharacteristic(kRxUuid);
    NimBLERemoteCharacteristic *notifyChar = service->getCharacteristic(kTxUuid);
    if (writeChar_ == nullptr || notifyChar == nullptr || !notifyChar->canNotify())
    {
        releaseClient();
        return false;
    }

    const bool subscribed = notifyChar->subscribe(
        true,
        [this](NimBLERemoteCharacteristic *characteristic, uint8_t *data, size_t length, bool isNotify)
        {
            (void)characteristic;
            (void)isNotify;
            pushRx(data, length);
        });
    if (!subscribed)
    {
        releaseClient();
        return false;
    }

    ready_ = true;
    connectedAtMs_ = millis();
    return true;
}

void BleSerialClient::ClientCallbacks::onDisconnect(NimBLEClient *client, int reason)
{
    (void)client;
    owner_.disconnectReason_ = reason;
    owner_.sessionMs_ = millis() - owner_.connectedAtMs_;
    owner_.disconnectPending_ = true;
}

bool BleSerialClient::takeDisconnectEvent(int &reason, uint32_t &connectedMs)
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
const char *BleSerialClient::describeDisconnect(int reason)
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

bool BleSerialClient::connected()
{
    return ready_ && client_ != nullptr && client_->isConnected();
}

void BleSerialClient::disconnect()
{
    releaseClient();
}

void BleSerialClient::pushRx(const uint8_t *data, size_t length)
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

int BleSerialClient::available()
{
    return static_cast<int>((rxHead_ + kRxSize - rxTail_) % kRxSize);
}

int BleSerialClient::read()
{
    if (rxHead_ == rxTail_)
    {
        return -1;
    }
    const uint8_t value = rxBuf_[rxTail_];
    rxTail_ = static_cast<uint16_t>((rxTail_ + 1U) % kRxSize);
    return value;
}

int BleSerialClient::peek()
{
    return (rxHead_ == rxTail_) ? -1 : rxBuf_[rxTail_];
}

size_t BleSerialClient::write(uint8_t value)
{
    return write(&value, 1);
}

size_t BleSerialClient::write(const uint8_t *buffer, size_t size)
{
    if (!connected() || writeChar_ == nullptr)
    {
        return 0;
    }

    size_t sent = 0;
    const size_t maxPayload = (client_->getMTU() > 3U) ? (client_->getMTU() - 3U) : 20U;
    while (sent < size)
    {
        const size_t count = ((size - sent) < maxPayload) ? (size - sent) : maxPayload;
        if (!writeChar_->writeValue(buffer + sent, count, false))
        {
            break;
        }
        sent += count;
    }
    return sent;
}
