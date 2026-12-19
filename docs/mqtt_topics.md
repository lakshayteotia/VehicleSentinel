# MQTT topic design

Broker: EMQX Cloud Serverless (shared deployment). VehicleSentinel uses the `vehicle/` namespace only.
Client IDs: `vs-node2`, `vs-nodered`, `py-*`. Each must be unique.

| Topic | Payload | QoS | Retained |
|---|---|---|---|
| vehicle/node1/telemetry | one JSON snapshot per ESP-NOW packet | 0 | no |
| vehicle/node1/event | JSON on a detected event | 1 | no |
| vehicle/node2/status | ONLINE / OFFLINE (Last Will) | 1 | yes |
| vehicle/control/speed_limit | number | 1 | yes |
| vehicle/control/geofence_* | number | 1 | yes |
| vehicle/node1/backlog | JSON replayed from offline storage | 1 | no |

One JSON message per packet gives a consistent snapshot, one InfluxDB row per reading, and a backlog replay that keeps its timestamps.
