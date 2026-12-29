// macOS BLE transport for the simulator. Start from the repository root.
import CoreBluetooth
import Foundation

final class PuckPeripheral: NSObject, CBPeripheralManagerDelegate {
    let serviceID = CBUUID(string: "574b0001-09af-4430-ad21-bd9c41ef639a")
    let rx = CBMutableCharacteristic(type: CBUUID(string: "574b0002-09af-4430-ad21-bd9c41ef639a"),
        properties: [.write], value: nil, permissions: [.writeable, .writeEncryptionRequired])
    let tx = CBMutableCharacteristic(type: CBUUID(string: "574b0003-09af-4430-ad21-bd9c41ef639a"),
        properties: [.notify, .notifyEncryptionRequired], value: nil, permissions: [])
    let process = Process()
    let input = Pipe(), output = Pipe()
    var manager: CBPeripheralManager!
    var peer: CBCentral?
    var incoming = Data(), outgoing = Data()
    var waiting = false
    var session = 0
    let serial = DispatchQueue(label: "klippy.simulator")

    func run() throws {
        process.executableURL = URL(fileURLWithPath: "/usr/bin/env")
        process.arguments = ["python3", "tools/klippy_puck.py", "--stdio"]
        process.standardInput = input
        process.standardOutput = output
        try process.run()
        manager = CBPeripheralManager(delegate: self, queue: nil)
    }

    func peripheralManagerDidUpdateState(_ peripheral: CBPeripheralManager) {
        guard peripheral.state == .poweredOn else { reset(); return }
        let service = CBMutableService(type: serviceID, primary: true)
        service.characteristics = [rx, tx]
        peripheral.add(service)
    }

    func peripheralManager(_ peripheral: CBPeripheralManager, didAdd service: CBService, error: Error?) {
        guard error == nil else { print("Service unavailable"); return }
        peripheral.startAdvertising([CBAdvertisementDataLocalNameKey: "Klippy simulator",
                                      CBAdvertisementDataServiceUUIDsKey: [serviceID]])
    }

    func peripheralManager(_ peripheral: CBPeripheralManager, central: CBCentral,
                           didSubscribeTo characteristic: CBCharacteristic) {
        if peer == nil { peer = central }
    }

    func reset() {
        session += 1
        peer = nil
        waiting = false
        incoming.removeAll()
        outgoing.removeAll()
        serial.async { self.input.fileHandleForWriting.write(Data("disconnect\n".utf8)) }
    }

    func peripheralManager(_ peripheral: CBPeripheralManager, central: CBCentral,
                           didUnsubscribeFrom characteristic: CBCharacteristic) {
        if peer == central { reset() }
    }

    func peripheralManager(_ peripheral: CBPeripheralManager, didReceiveWrite requests: [CBATTRequest]) {
        guard let first = requests.first else { return }
        guard !waiting, requests.allSatisfy({ $0.central == peer && $0.characteristic.uuid == rx.uuid && $0.offset == 0 }) else {
            peripheral.respond(to: first, withResult: .insufficientAuthorization)
            return
        }
        for req in requests { incoming.append(req.value ?? Data()) }
        guard incoming.count <= 16384 else {
            incoming.removeAll()
            peripheral.respond(to: first, withResult: .invalidAttributeValueLength)
            return
        }
        peripheral.respond(to: first, withResult: .success)
        guard incoming.last == 10 else { return }
        let frame = incoming, current = session
        incoming.removeAll()
        guard !frame.dropLast().contains(10) else { return }
        waiting = true
        serial.async {
            self.input.fileHandleForWriting.write(frame)
            var response = Data()
            while response.last != 10 {
                let data = self.output.fileHandleForReading.availableData
                guard !data.isEmpty else { return }
                response.append(data)
            }
            let reply = response
            DispatchQueue.main.async {
                guard current == self.session else { return }
                self.outgoing = reply
                self.flush()
            }
        }
    }

    func flush() {
        guard let peer = peer else { return }
        while !outgoing.isEmpty {
            let data = outgoing.prefix(peer.maximumUpdateValueLength)
            guard manager.updateValue(data, for: tx, onSubscribedCentrals: [peer]) else { return }
            outgoing.removeFirst(data.count)
        }
        waiting = false
    }
    func peripheralManagerIsReady(toUpdateSubscribers peripheral: CBPeripheralManager) { flush() }
}
let puck = PuckPeripheral()
try puck.run()
RunLoop.main.run()
