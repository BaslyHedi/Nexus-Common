<!-- Generated from matrix/nexus.yaml by generator/generate.py: do not edit. -->
# CAN matrix

Version 0.4.0. The source is [`matrix/nexus.yaml`](../matrix/nexus.yaml); the decision is SW-14 in Nexus-Platform.

## Bus and heartbeat

| Parameter | Value |
|---|---|
| Protocol | Cyphal on classic CAN |
| Bit rate | 500 kbit/s |
| Bit | 16 time quanta: sync 1, propagation 6, phase 1 7, phase 2 2; jump width 2 |
| Sample point | 87.5 % |
| Largest oscillator error | 0.485 % at each node |
| Priority | 4, unless a command has its own |
| Heartbeat period | 1000 ms |
| Node offline after | 3000 ms without a heartbeat |

## Nodes

| Node ID | Node | Name in the node info | CAN clock | Prescaler | CAN ID of its heartbeat | Description |
|---|---|---|---|---|---|---|
| 10 | RT-Node | `nexus.rt` | 24 MHz | 3 | `107D550A` | Real-time control, the STM32: bootloader, FBL-Updater and application, one at a time |
| 20 | Linux-Node | `nexus.linux` | 40 MHz | 5 | `107D5514` | High-level compute, the FRDM-IMX91S: drives the RT-Node |
| 21 | Linux-Flasher | `nexus.linux-flasher` | 40 MHz | 5 | `107D5515` | The flashing client once it runs on the FRDM-IMX91S, beside the Linux-Node |
| 126 | Tester | `nexus.tester` | - | - | `107D557E` | PC on the diagnostic port: flashing client or diagnostic tool, one at a time |

## Subjects

| Subject ID | Name | Type | Description |
|---|---|---|---|
| 7509 | `heartbeat` | `uavcan.node.Heartbeat.1.0` | Presence, health and mode of a node |

## Services

| Service ID | Name | Type | Client, asks | Server, answers | Description |
|---|---|---|---|---|---|
| 384 | `register_access` | `uavcan.register.Access.1.0` | Tester, Linux-Flasher | RT-Node | Read a version register |
| 385 | `register_list` | `uavcan.register.List.1.0` | Tester | RT-Node | List the registers of a node |
| 405 | `file_get_info` | `uavcan.file.GetInfo.0.2` | RT-Node | Tester, Linux-Flasher | Size of the image |
| 408 | `file_read` | `uavcan.file.Read.1.1` | RT-Node | Tester, Linux-Flasher | One block of the image |
| 430 | `node_get_info` | `uavcan.node.GetInfo.1.0` | Tester | RT-Node, Linux-Node, Linux-Flasher, Tester | Name and version of a node |
| 435 | `execute_command` | `uavcan.node.ExecuteCommand.1.3` | Linux-Node, Tester, Linux-Flasher | RT-Node | Software-update request, and the commands that drive |

## Messages between the RT-Node and the Linux-Node

| Subject ID | CAN ID | Name | Type | From | To | Period | Content |
|---|---|---|---|---|---|---|---|
| 1000 | `1063E814` | `test_readiness_command` | `reg.udral.service.common.Readiness.0.1` | Linux-Node | RT-Node | 1000 ms | State asked of the RT-Node: sleep, standby or engaged |
| 1001 | `1063E914` | `test_speed_request` | `uavcan.si.unit.velocity.Scalar.1.0` | Linux-Node | RT-Node | 100 ms | Vehicle speed in m/s |
| 1002 | `1063EA14` | `test_steering_request` | `uavcan.si.unit.angle.Scalar.1.0` | Linux-Node | RT-Node | 100 ms | Steering angle in rad |
| 1100 | `10644C0A` | `test_state` | `reg.udral.service.common.Heartbeat.0.1` | RT-Node | Linux-Node | 1000 ms | The readiness last received, and the health of the RT-Node |
| 1101 | `10644D0A` | `test_speed_echo` | `uavcan.si.unit.velocity.Scalar.1.0` | RT-Node | Linux-Node | 100 ms | The speed last received, in m/s |
| 1102 | `10644E0A` | `test_steering_echo` | `uavcan.si.unit.angle.Scalar.1.0` | RT-Node | Linux-Node | 100 ms | The steering angle last received, in rad |
| 100 | `10606414` | `motion_request` | `nexus.drive.MotionRequest.0.1` | Linux-Node | RT-Node | 50 ms | The motion asked of the vehicle, a speed of zero included |
| 200 | `1060C80A` | `motion_state` | `nexus.drive.MotionState.0.1` | RT-Node | Linux-Node | 50 ms | The motion, the mode, the pack and the last safe stop |
| 201 | `1060C90A` | `fault_state` | `nexus.drive.FaultState.0.1` | RT-Node | Linux-Node | 1000 ms and on a change | The faults of the RT-Node, one bit each, numbered in faults |

## Signals of `motion_request`, 4 bytes

| First bit | Bits | Signal | Raw | Factor | Offset | Range | Content |
|---|---|---|---|---|---|---|---|
| 0 | 16 | `speed` | int16 | 0.001 | 0 | -32.768 to 32.767 m/s | Speed of the vehicle, positive is forward |
| 16 | 16 | `curvature` | int16 | 0.001 | 0 | -32.768 to 32.767 1/m | One over the turning radius, zero is straight ahead, positive is to the left |

## Signals of `motion_state`, 7 bytes

| First bit | Bits | Signal | Raw | Factor | Offset | Range | Content |
|---|---|---|---|---|---|---|---|
| 0 | 16 | `speed` | int16 | 0.001 | 0 | -32.768 to 32.767 m/s | Measured speed, positive is forward |
| 16 | 16 | `steering_angle` | int16 | 0.01 | 0 | -327.68 to 327.67 deg | Commanded angle of a single wheel in the middle of the front axle, positive is to the left |
| 32 | 8 | `pack_voltage` | uint8 | 0.05 | 5 | 5 to 17.7 V | Measured pack voltage. Raw 255 = no measurement |
| 40 | 2 | `mode` | uint2 | - | - | - | Mode of the vehicle: 0 = standby, 1 = manual, 2 = fault |
| 42 | 1 | `low_pack` | uint1 | - | - | - | 1 while the pack is low |
| 43 | 1 | `empty_pack` | uint1 | - | - | - | 1 from an empty pack until the next power-up |
| 48 | 4 | `stop_reason` | uint4 | - | - | - | Reason of the last safe stop: 0 = none, 1 = motion_request_timeout, 2 = emergency_stop, 3 = standby_request, 4 = fault, 5 = empty_pack, 6 = reset |
| 52 | 4 | `stop_counter` | uint4 | - | - | - | One higher with each safe stop, 0 follows 15: tells two stops with one reason apart |

## Signals of `fault_state`, 6 bytes

| First bit | Bits | Signal | Raw | Factor | Offset | Range | Content |
|---|---|---|---|---|---|---|---|
| 0 | 24 | `present` | uint24 | - | - | - | The faults that are there now |
| 24 | 24 | `stored` | uint24 | - | - | - | The faults seen since they were last cleared |

## Faults, in the signals `present` and `stored` of `fault_state`

| Bit | Name | Stops the vehicle | Description |
|---|---|---|---|
| 0 | `motor_driver_i2c` | yes | The I2C accesses to the motor driver fail |
| 1 | `wheel_stalled` | yes | A rear wheel stays stationary against a speed command |
| 2 | `pack_measurement` | yes | The measurement of the pack voltage fails |

## Commands to the RT-Node, in the service `execute_command`

| Number | Name | Priority | Client, asks | CAN ID of the request | Description |
|---|---|---|---|---|---|
| 1 | `enter_standby` | 4 | Linux-Node | `136CC514` | Stop, then standby. Out of the fault mode only when each fault is gone |
| 2 | `enter_manual` | 4 | Linux-Node | `136CC514` | From standby to manual, with a motion request of speed zero |
| 3 | `emergency_stop` | 1 | Linux-Node, Linux-Flasher, Tester | `076CC514`, `076CC515`, `076CC57E` | Safe stop, never refused. Repeated until the mode is not manual |

## Registers

| Register | Description |
|---|---|
| `nexus.version.bootloader` | Version string of the bootloader |
| `nexus.version.application` | Version string of the application |

## Status codes of the bootloader, in its heartbeat

| Code | Name | Failure | Description |
|---|---|---|---|
| 0 | `idle` | - | Nothing to report |
| 1 | `erasing` | - | Erasing the application region |
| 2 | `receiving` | - | Receiving and programming the image |
| 3 | `checking` | - | Checking the CRC of the programmed image |
| 16 | `crc_error` | yes | The CRC of the programmed image is wrong |
| 17 | `image_too_large` | yes | The image does not fit the application region, nothing was erased |
| 18 | `transfer_timeout` | yes | The file server stopped answering |
| 19 | `flash_error` | yes | An erase or a write of the flash failed |
| 20 | `file_error` | yes | The file server answered with an error or an empty file |
| 21 | `size_mismatch` | yes | The length received is not the size announced |
| 22 | `start_failed` | yes | The application did not confirm its last starts, the bootloader stays (SW-24) |
