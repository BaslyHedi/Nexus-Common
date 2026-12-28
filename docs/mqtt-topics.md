<!-- Generated from proto/topics.yaml by generator/topics.py: do not edit. -->
# MQTT topics

The source is [`proto/topics.yaml`](../proto/topics.yaml), the messages are in [`drive.proto`](../proto/nexus/v1/drive.proto); the decisions are SW-27 and SW-29 in Nexus-Platform.

| Topic | Message | From | To | Sent | QoS | Retained | Content |
|---|---|---|---|---|---|---|---|
| `nexus/source/operator/motion` | `MotionRequest` | remote-gateway | motion-manager | each 50 ms | 0 | - | The motion asked by the operator. Another source gets its own topic |
| `nexus/request/motion` | `MotionRequest` | motion-manager | vehicle-gateway | each 50 ms | 0 | - | The motion of the active source |
| `nexus/request/mode` | `ModeRequest` | remote-gateway | vehicle-gateway | on an event | 0 | - | The mode asked by the operator |
| `nexus/request/emergency-stop` | `EmergencyStop` | each application | vehicle-gateway | on an event | 1 | - | Safe stop, whatever the age of the message |
| `nexus/state/motion` | `MotionState` | vehicle-gateway | each application | each 50 ms | 0 | - | Speed, steering angle and pack voltage |
| `nexus/state/mode` | `ModeState` | vehicle-gateway | each application | each 50 ms | 1 | yes | The mode, or why it is unknown. Also the last will of the vehicle gateway |
| `nexus/state/mode-answer` | `ModeAnswer` | vehicle-gateway | each application | on an event | 1 | - | After each mode request sent to the RT-Node: accepted, refused or no answer |
| `nexus/state/pack` | `PackState` | vehicle-gateway | each application | on an event | 1 | yes | On a change: normal, low or empty |
| `nexus/state/safe-stop` | `SafeStop` | vehicle-gateway | each application | on an event | 1 | yes | On a change: the reason of the last safe stop |
| `nexus/state/faults` | `FaultState` | vehicle-gateway | each application | on an event | 1 | yes | On a change: the present and the stored faults |
