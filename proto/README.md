# Messages between the applications

The Protobuf messages (SW-29) and the MQTT topics (SW-27) of the Linux-Node, designed in SW-36. The vehicle gateway converts between them and the CAN matrix, so no other application knows the bus.

- [`nexus/v1/drive.proto`](nexus/v1/drive.proto) defines the messages, [`topics.yaml`](topics.yaml) the topic of each one, readable as [`docs/mqtt-topics.md`](../docs/mqtt-topics.md).
- **An application generates its code in its build**, and commits none of it:

  ```bash
  protoc --proto_path=proto --cpp_out=build proto/nexus/v1/drive.proto
  python3 generator/topics.py --cpp build/nexus_topics.hpp     # or --rust build/nexus_topics.rs
  ```

- **Values are physical**, as floats. Only the bus has a factor and an offset.
- **The number of a mode, a stop reason or a fault is the one of the matrix plus one**, since zero means that nothing was sent. `topics.py` compares the two.
- **The mode is sent with each motion state**, not only on a change. When it is unknown, the pack, the safe stop and the faults are the last known ones.
- **One message tells that the RT-Node or the vehicle gateway is lost**: the mode, unknown, with the reason. MQTT allows one last will for each connection.
