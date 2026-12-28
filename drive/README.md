# Messages that drive

Packs and unpacks `motion_request`, `motion_state` and `fault_state` (SW-25), header-only C++17 in the freestanding subset (SW-03). The target is `nexus_drive`, used by the application of the RT-Node and by the vehicle gateway.

- **The matrix owns the layout.** Position, length, factor and offset of each signal come from `nexus_can_matrix.h`, which the program generates in its build. Nothing is written twice.
- **A program sees physical values** in m/s, 1/m, degrees and volts, as `float`. The bus carries integers only.
- **A value out of range is limited** to the nearest one that the signal can carry, never wrapped. A value that is not a number is sent as zero, or as "no measurement" for the pack voltage.
- **A payload that is too short is filled with zeros**, the implicit zero extension of Cyphal.

A new signal is added to the matrix first, then to its structure here.
