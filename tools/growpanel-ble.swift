import CoreBluetooth
import Foundation

let serviceUUID = CBUUID(string: "8F1C0001-7B3A-4C2E-9D11-6A5B4C3D2E1F")
let commandUUID = CBUUID(string: "8F1C0002-7B3A-4C2E-9D11-6A5B4C3D2E1F")
let stateUUID = CBUUID(string: "8F1C0003-7B3A-4C2E-9D11-6A5B4C3D2E1F")

final class PanelLink: NSObject, CBCentralManagerDelegate, CBPeripheralDelegate {
    let command: String?
    private var central: CBCentralManager!
    private var panel: CBPeripheral?
    private var commandChar: CBCharacteristic?
    private var stateChar: CBCharacteristic?
    private var found = false
    private var acceptState = false

    init(command: String?) {
        self.command = command
        super.init()
        central = CBCentralManager(delegate: self, queue: nil)
    }

    func fail(_ message: String) -> Never {
        fputs(message + "\n", stderr)
        exit(1)
    }

    func finish(_ message: String) -> Never {
        print(message)
        exit(0)
    }

    func centralManagerDidUpdateState(_ central: CBCentralManager) {
        guard central.state == .poweredOn else {
            if central.state == .unauthorized {
                fail("Bluetooth-Zugriff fehlt. In den Systemeinstellungen Bluetooth fuer das Terminal erlauben.")
            }
            if central.state == .poweredOff {
                fail("Bluetooth am Mac ist aus.")
            }
            return
        }
        central.scanForPeripherals(withServices: nil, options: nil)
        DispatchQueue.main.asyncAfter(deadline: .now() + 20) { [weak self] in
            guard let self, !self.found else { return }
            self.fail("Growpanel nicht gefunden. Das Panel muss an sein und Bluetooth auf dem Display an.")
        }
    }

    func centralManager(_ central: CBCentralManager, didDiscover peripheral: CBPeripheral,
                        advertisementData: [String: Any], rssi RSSI: NSNumber) {
        let advertised = advertisementData[CBAdvertisementDataLocalNameKey] as? String
        let name = peripheral.name ?? advertised
        guard name == "Growpanel" else { return }
        found = true
        central.stopScan()
        fputs("Growpanel gefunden, \(RSSI) dBm\n", stderr)
        panel = peripheral
        peripheral.delegate = self
        central.connect(peripheral, options: nil)
    }

    func centralManager(_ central: CBCentralManager, didFailToConnect peripheral: CBPeripheral, error: Error?) {
        fail("Verbindung fehlgeschlagen: \(error?.localizedDescription ?? "unbekannt")")
    }

    func centralManager(_ central: CBCentralManager, didDisconnectPeripheral peripheral: CBPeripheral, error: Error?) {
        if !acceptState {
            fail("Verbindung verloren: \(error?.localizedDescription ?? "getrennt")")
        }
    }

    func centralManager(_ central: CBCentralManager, didConnect peripheral: CBPeripheral) {
        fputs("Verbunden\n", stderr)
        peripheral.discoverServices([serviceUUID])
        DispatchQueue.main.asyncAfter(deadline: .now() + 15) { [weak self] in
            guard let self, self.stateChar == nil else { return }
            self.fail("Befehlskanal fehlt. Die neue Firmware ist noch nicht auf dem Panel.")
        }
    }

    func peripheral(_ peripheral: CBPeripheral, didDiscoverServices error: Error?) {
        if let error { fail("Dienst fehlt: \(error.localizedDescription)") }
        guard let service = peripheral.services?.first(where: { $0.uuid == serviceUUID }) else {
            fail("Growpanel-Dienst fehlt.")
        }
        peripheral.discoverCharacteristics([commandUUID, stateUUID], for: service)
    }

    func peripheral(_ peripheral: CBPeripheral, didDiscoverCharacteristicsFor service: CBService, error: Error?) {
        if let error { fail("Kanaele fehlen: \(error.localizedDescription)") }
        commandChar = service.characteristics?.first { $0.uuid == commandUUID }
        stateChar = service.characteristics?.first { $0.uuid == stateUUID }
        guard let stateChar else { fail("Zustandskanal fehlt.") }
        peripheral.setNotifyValue(true, for: stateChar)
        if let command, let commandChar {
            fputs("Sende \(command)\n", stderr)
            peripheral.writeValue(Data(command.utf8), for: commandChar, type: .withResponse)
        } else {
            acceptState = true
            peripheral.readValue(for: stateChar)
        }
    }

    func peripheral(_ peripheral: CBPeripheral, didWriteValueFor characteristic: CBCharacteristic, error: Error?) {
        if let error { fail("Schreiben fehlgeschlagen: \(error.localizedDescription)") }
        DispatchQueue.main.asyncAfter(deadline: .now() + 1.2) { [weak self] in
            guard let self, let stateChar = self.stateChar else { return }
            self.acceptState = true
            peripheral.readValue(for: stateChar)
        }
    }

    func peripheral(_ peripheral: CBPeripheral, didUpdateValueFor characteristic: CBCharacteristic, error: Error?) {
        if let error { fail("Lesen fehlgeschlagen: \(error.localizedDescription)") }
        guard characteristic.uuid == stateUUID, let data = characteristic.value,
              let text = String(data: data, encoding: .utf8), !text.isEmpty else { return }
        if !acceptState { return }
        central.cancelPeripheralConnection(peripheral)
        finish(text)
    }
}

let args = Array(CommandLine.arguments.dropFirst())
let command: String?
if args.isEmpty {
    command = nil
} else if args.count == 2 {
    command = args.joined(separator: " ")
} else {
    fputs("Aufruf: swift tools/growpanel-ble.swift\n", stderr)
    fputs("        swift tools/growpanel-ble.swift light ON\n", stderr)
    fputs("Namen: light, fan, pump, ai, exhaust, bright, day, stage\n", stderr)
    exit(2)
}

let link = PanelLink(command: command)
RunLoop.main.run()
