import Foundation
import CoreBluetooth

final class BLECarController: NSObject, ObservableObject {
    @Published var isBluetoothReady = false
    @Published var isScanning = false
    @Published var isConnected = false
    @Published var statusText = "Idle"
    @Published var logLines: [String] = []

    private let serviceUUID = CBUUID(string: "6E400001-B5A3-F393-E0A9-E50E24DCCA9E")
    private let rxUUID = CBUUID(string: "6E400002-B5A3-F393-E0A9-E50E24DCCA9E")
    private let txUUID = CBUUID(string: "6E400003-B5A3-F393-E0A9-E50E24DCCA9E")

    private var central: CBCentralManager!
    private var carPeripheral: CBPeripheral?
    private var rxCharacteristic: CBCharacteristic?
    private var txCharacteristic: CBCharacteristic?

    override init() {
        super.init()
        central = CBCentralManager(delegate: self, queue: .main)
    }

    func connectOrScan() {
        guard isBluetoothReady else {
            statusText = "Bluetooth not ready"
            return
        }

        if isConnected {
            disconnect()
            return
        }

        isScanning = true
        statusText = "Scanning..."
        central.scanForPeripherals(withServices: [serviceUUID], options: [CBCentralManagerScanOptionAllowDuplicatesKey: false])

        DispatchQueue.main.asyncAfter(deadline: .now() + 8) { [weak self] in
            guard let self = self else { return }
            if self.isScanning {
                self.central.stopScan()
                self.isScanning = false
                if !self.isConnected {
                    self.statusText = "No car found"
                }
            }
        }
    }

    func disconnect() {
        guard let peripheral = carPeripheral else { return }
        central.cancelPeripheralConnection(peripheral)
    }

    func send(_ command: String) {
        guard isConnected, let peripheral = carPeripheral, let rxCharacteristic = rxCharacteristic else {
            statusText = "Not connected"
            return
        }

        guard let data = command.data(using: .utf8) else { return }
        peripheral.writeValue(data, for: rxCharacteristic, type: .withoutResponse)
    }

    func sendMotion(_ command: String) {
        send(command)
    }

    func sendFace(_ animationId: String) {
        send("FACE-\"\(animationId)\"\n")
    }

    private func appendLog(_ line: String) {
        logLines.append(line)
        if logLines.count > 40 {
            logLines.removeFirst(logLines.count - 40)
        }
    }
}

extension BLECarController: CBCentralManagerDelegate {
    func centralManagerDidUpdateState(_ central: CBCentralManager) {
        switch central.state {
        case .poweredOn:
            isBluetoothReady = true
            statusText = "Bluetooth ready"
        case .poweredOff:
            isBluetoothReady = false
            isConnected = false
            isScanning = false
            statusText = "Bluetooth off"
        case .unauthorized:
            isBluetoothReady = false
            statusText = "Bluetooth unauthorized"
        case .unsupported:
            isBluetoothReady = false
            statusText = "Bluetooth unsupported"
        case .resetting:
            isBluetoothReady = false
            statusText = "Bluetooth resetting"
        case .unknown:
            fallthrough
        @unknown default:
            isBluetoothReady = false
            statusText = "Bluetooth unknown"
        }
    }

    func centralManager(_ central: CBCentralManager, didDiscover peripheral: CBPeripheral, advertisementData: [String: Any], rssi RSSI: NSNumber) {
        if isConnected { return }

        isScanning = false
        central.stopScan()

        carPeripheral = peripheral
        peripheral.delegate = self

        statusText = "Connecting to \(peripheral.name ?? "car")..."
        central.connect(peripheral, options: nil)
    }

    func centralManager(_ central: CBCentralManager, didConnect peripheral: CBPeripheral) {
        isConnected = true
        statusText = "Connected"
        peripheral.discoverServices([serviceUUID])
    }

    func centralManager(_ central: CBCentralManager, didDisconnectPeripheral peripheral: CBPeripheral, error: Error?) {
        isConnected = false
        rxCharacteristic = nil
        txCharacteristic = nil
        if let error = error {
            statusText = "Disconnected: \(error.localizedDescription)"
        } else {
            statusText = "Disconnected"
        }
    }
}

extension BLECarController: CBPeripheralDelegate {
    func peripheral(_ peripheral: CBPeripheral, didDiscoverServices error: Error?) {
        guard error == nil else {
            statusText = "Service discovery failed"
            return
        }

        guard let services = peripheral.services else { return }
        for service in services where service.uuid == serviceUUID {
            peripheral.discoverCharacteristics([rxUUID, txUUID], for: service)
        }
    }

    func peripheral(_ peripheral: CBPeripheral, didDiscoverCharacteristicsFor service: CBService, error: Error?) {
        guard error == nil else {
            statusText = "Characteristic discovery failed"
            return
        }

        guard let characteristics = service.characteristics else { return }
        for characteristic in characteristics {
            if characteristic.uuid == rxUUID {
                rxCharacteristic = characteristic
            } else if characteristic.uuid == txUUID {
                txCharacteristic = characteristic
                peripheral.setNotifyValue(true, for: characteristic)
            }
        }

        if rxCharacteristic != nil {
            statusText = "Ready"
        }
    }

    func peripheral(_ peripheral: CBPeripheral, didUpdateValueFor characteristic: CBCharacteristic, error: Error?) {
        guard characteristic.uuid == txUUID else { return }
        guard error == nil else { return }
        guard let data = characteristic.value, let text = String(data: data, encoding: .utf8) else { return }

        let lines = text.split(whereSeparator: \Character.isNewline).map(String.init)
        for line in lines {
            appendLog(line)
        }
    }
}
