# USB ground-via update — 12 October 2026

Reviewed the saved PCB after addition of four GND vias. J4 connector and crystal network are accepted user choices and are no longer requested changes.

New GND vias: (124.1,67.9), (126.1,67.9), (121.5,88.0), (128.0,87.9) mm.

Nearest interlayer GND center distances from signal transition vias:

| Transition | Distance |
|---|---:|
| Native D+ | 1.85 mm |
| Native D− | 1.85 mm |
| PIO D+ | 1.57 mm |
| PIO D− | 3.31 mm |

These improve return stitching. A further GND via near the PIO D− transition at (124.5,89.4), where copper/footprint clearance allows, would tighten the remaining longer return path. This is a layout improvement, not a demonstrated functional failure. Ground stitching does not itself establish controlled differential impedance or remove all reference-plane interruptions.

DRC with refill, schematic parity and exclusions: no unconnected pads, no electrical parity issues; existing NVPC silkscreen warning and excluded U1 library mismatch only. R5 remains 1k in the saved board; retain the agreed DNP population, or use10k if fitted. Prior power-management/protection and prototype-validation findings are unchanged.
