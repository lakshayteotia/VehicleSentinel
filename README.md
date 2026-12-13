# VehicleSentinel

Dual-node ESP32 vehicle telemetry and remote monitoring system.

- **Node 1 (vehicle unit):** MPU6050 IMU, Neo-6M GPS, DHT22, SH1106 OLED
- **Node 2 (gateway):** receives telemetry over ESP-NOW and sends commands back
- **Link:** ESP-NOW, bidirectional (`TelemetryPacket_t` 52 bytes, `CommandPacket_t` 24 bytes)

## Status
- [x] Sensor bring-up on Node 1
- [x] ESP-NOW telemetry Node 1 -> Node 2
- [x] ESP-NOW command return path Node 2 -> Node 1
- [ ] Node 2 WiFi + MQTT (TLS) to HiveMQ
- [ ] Node-RED dashboard, Grafana, Telegram alerts
- [ ] Event detection (harsh brake, sharp turn, overspeed, geofence)
- [ ] OTA, offline logging, watchdog

## Layout
- `firmware/node1_vehicle_unit/` final Node 1 firmware
- `firmware/node2_gateway/` final Node 2 firmware
- `firmware/bringup_tests/` single-component test sketches used during bring-up
