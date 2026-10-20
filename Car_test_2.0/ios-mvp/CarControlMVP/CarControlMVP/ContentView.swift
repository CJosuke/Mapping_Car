import SwiftUI

struct ContentView: View {
    @StateObject private var ble = BLECarController()
    @State private var selectedFace = "idle_soft"

    private let faces = [
        "idle_soft", "ready_forward", "cautious_backward", "turn_left_glance", "turn_right_glance",
        "celebrate", "alarm", "sleepy", "crying", "high_stoner"
    ]

    var body: some View {
        NavigationView {
            ScrollView {
                VStack(spacing: 16) {
                    HStack(spacing: 12) {
                        Button(action: ble.connectOrScan) {
                            Text(ble.isConnected ? "Disconnect" : (ble.isScanning ? "Scanning..." : "Connect"))
                                .font(.headline)
                                .frame(maxWidth: .infinity)
                        }
                        .buttonStyle(.borderedProminent)
                        .tint(ble.isConnected ? .red : .blue)

                        Text(ble.statusText)
                            .font(.subheadline)
                            .foregroundColor(.secondary)
                            .frame(maxWidth: .infinity, alignment: .leading)
                    }

                    VStack(spacing: 10) {
                        Button("Forward") {
                            ble.sendMotion("W")
                        }
                        .buttonStyle(.borderedProminent)
                        .frame(maxWidth: .infinity)

                        HStack(spacing: 10) {
                            Button("Left") {
                                ble.sendMotion("A")
                            }
                            .buttonStyle(.borderedProminent)
                            .frame(maxWidth: .infinity)

                            Button("Stop") {
                                ble.sendMotion("X")
                            }
                            .buttonStyle(.borderedProminent)
                            .tint(.red)
                            .frame(maxWidth: .infinity)

                            Button("Right") {
                                ble.sendMotion("D")
                            }
                            .buttonStyle(.borderedProminent)
                            .frame(maxWidth: .infinity)
                        }

                        Button("Backward") {
                            ble.sendMotion("S")
                        }
                        .buttonStyle(.borderedProminent)
                        .frame(maxWidth: .infinity)
                    }

                    HStack(spacing: 10) {
                        Button("Speed 1") { ble.send("1") }
                            .buttonStyle(.bordered)
                        Button("Speed 2") { ble.send("2") }
                            .buttonStyle(.bordered)
                        Button("Speed 3") { ble.send("3") }
                            .buttonStyle(.bordered)
                    }

                    VStack(alignment: .leading, spacing: 8) {
                        Text("Face")
                            .font(.headline)

                        Picker("Face", selection: $selectedFace) {
                            ForEach(faces, id: \.self) { face in
                                Text(face).tag(face)
                            }
                        }
                        .pickerStyle(.menu)

                        Button("Send Face") {
                            ble.sendFace(selectedFace)
                        }
                        .buttonStyle(.borderedProminent)
                    }
                    .frame(maxWidth: .infinity, alignment: .leading)

                    VStack(alignment: .leading, spacing: 8) {
                        Text("Car Log")
                            .font(.headline)

                        ScrollView {
                            VStack(alignment: .leading, spacing: 4) {
                                ForEach(Array(ble.logLines.enumerated()), id: \.offset) { _, line in
                                    Text(line)
                                        .font(.system(size: 12, weight: .regular, design: .monospaced))
                                        .frame(maxWidth: .infinity, alignment: .leading)
                                }
                            }
                        }
                        .frame(maxHeight: 180)
                        .padding(8)
                        .background(Color(white: 0.95))
                        .cornerRadius(8)
                    }
                    .frame(maxWidth: .infinity, alignment: .leading)
                }
                .padding()
            }
            .navigationTitle("Car Control MVP")
        }
        .navigationViewStyle(.stack)
    }
}

#Preview {
    ContentView()
}
