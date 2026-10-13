# PCB review — 12 October 2026

**Decision: hold fabrication sign-off.** The saved schematic is electrically coherent and the board has no detected shorts, clearance errors or unconnected nets under its configured rules. However, connector fit is unresolved, the assembly data contradicts the intended BOOTSEL population, and oscillator/return-path/USB-power risks remain. This is a plausible prototype, not a design whose successful assembly and operation can be guaranteed from files alone.

Scope: current saved `.kicad_pcb`, `.kicad_sch`, `.kicad_pro`, exported netlist/BOM, local references, Raspberry Pi minimal implementation, SDK boot stage and application firmware. Regulator C1/C2 capacitance adequacy is excluded at the user's request. Male connector selection is also outside this review, per the earlier instruction. No design files were changed by this review. Board SHA256 is recorded in `pcb-audit-geometry.json`.

## Checks and limits

KiCad 10.0.4 DRC with zones refilled and schematic parity: zero unconnected pads, zero electrical parity issues; NVPC silkscreen thickness warning. Including exclusions exposes the known U1 library mismatch, annotated as manually changed silkscreen. Re-enabling every ignored rule on a temporary copy finds missing courtyards on SW1/logo and 22 symbol-footprint filter warnings, principally imported Raspberry Pi symbols naming their original library footprints. It finds no additional connectivity/clearance defect. Reports are included here.

ERC: two undriven-power errors (VBUS/GND through passive connectors), plus library/NC/grid warnings. These do not indicate connector gender errors. PWR_FLAG annotations and restoring project libraries would make the intended circuit explicit. DRC does not verify impedance, startup gain, purchased-part dimensions, assembly quality or power integrity.

## Items to resolve before ordering

1. **J4 purchased part versus footprint.** The board uses GCT USB1046 with four surface-mount signal pads and plated shell slots. The selected XKB U221-041N-1WR69-F1 is listed as Plugin, and the cart picture shows a different termination style. I could not obtain its exact manufacturer dimension drawing. Consequently fit is **unverified and a likely mismatch**, not a dimensionally proven match. Confirm the actual part against a 1:1 board print and manufacturer drawing, or replace J4's footprint with the exact part's pattern. Check signal tails, shell slots, insertion direction, board-edge position and underside clearance. The [GCT drawing](https://www.mouser.com/datasheet/2/837/USB1046-1948751.pdf) confirms the existing footprint targets an SMT connector. Do not approve this merely because both parts are USB-A.

2. **R5 assembly contradiction.** Exported BOM still says R5=1k, populated. User intends DNP, optionally 10k: encode that. If both R5 pull-up and R4 button resistor are 1k, pressing BOOTSEL produces approximately 3.3×1/(1+1)=1.65V, an invalid guaranteed low. With 10k above/1k below, approximately 0.30V. DNP follows the intended implementation. R4 must remain 1k; it is a series resistor in the switched branch, not a permanent pulldown.

3. **Crystal startup is not demonstrated.** Y1 is the selected 12MHz, CL=20pF YSX531SL; C15/C16=30pF and R12=1k. The effective load is 15pF plus combined parasitic load. Exactly 20pF would require about 5pF parasitic load; that has not been extracted or measured. This does not prove 30pF is wrong, but neither does it prove it is correct. The [YXC family sheet](https://www.yxc.hk/uploadfiles/2024/02/20240222145907265.pdf) allows ESR up to 60–80Ω in this frequency range and specifies drive limits. The [RP2040 hardware guide](https://datasheets.raspberrypi.com/rp2040/hardware-design-with-rp2040.pdf) qualifies a different 10pF crystal and calls for validation of alternatives. Match a qualified crystal/network or validate startup over supply/temperature and check drive. Use C0G/NP0 load capacitors with an actual orderable part number.

4. **Improve return paths before freezing routing.** Electrically connected copper is not necessarily a low-inductance reference. QSPI runs over gaps and power islands on the opposite layer. Both USB pairs change layers with no nearby dedicated return stitching at some transitions. Add GND vias near those transitions, and reroute to preserve continuous adjacent reference copper. This is a margin/EMI concern; it is not proof the present short routes will fail.

## QSPI evidence and calculations

Measured planar track lengths, excluding package paths and via barrels:

| Net | Copper length | Signal vias |
|---|---:|---:|
| CLK | 20.493mm | 1 |
| D0 | 16.408mm | 1 |
| D1 | 9.459mm | 1 |
| D2 | 16.935mm | 1 |
| D3 | 23.864mm | 1 |
| SS | 19.203mm including branches | 1 |

Board is 1.6mm, two copper layers, nominal 1.51mm dielectric, relative permittivity 4.5, 35µm copper. A simple isolated microstrip approximation gives effective permittivity about 2.91 and propagation delay about 5.69ps/mm. Longest signal flight is therefore approximately 136ps plus roughly 10ps through a via. D3 versus D1 difference is about 82ps. At the application's 120MHz system clock and Pico divider 2, nominal SCLK is 60MHz (16.67ns period). **Trace length mismatch is small; serpentine matching is unwarranted.**

The [Winbond datasheet](https://www.winbond.com/resource-files/W25Q32JV%20RevJ%2012242024%20Plus.pdf) supports these command frequencies at 3.3V. Existing boot2 uses the Winbond quad-read setup, fast 8mA clock drive and a one-system-cycle receive sampling delay. A half-period-minus-flash-access-time calculation alone would therefore be an incomplete timing analysis. No complete min/max package/IO timing or IBIS simulation has been performed.

The clock's fast edge, not just its repetition frequency, determines reflections. Longest round-trip board delay is roughly 0.29ns. Without an edge-rate bound and actual interconnect impedance, small flight time cannot prove absence of ringing or false clock crossings.

A zero-thickness isolated microstrip model gives roughly 154Ω for 0.1524mm width over 1.51mm dielectric. This is **not the actual board impedance**: nearby coplanar copper, coupling, copper thickness and interrupted references change it. It illustrates why narrow traces on this thick two-layer board cannot be described as controlled 50Ω lines.

Geometry sampling of opposite-layer filled polygons finds about 6.19mm of CLK directly opposite GND, 1.31mm opposite 3V3, and 12.99mm opposite no filled zone. Pads/tracks are excluded from this diagnostic; fringing return currents are not modelled. Visual inspection confirms the reference is fragmented. No-zone length is not a measurement of absent return current.

Positive findings: QSPI transition vias at x=122 have a nearby row of GND vias at x=121.094. CLK/D0/D1/D2/D3 transitions have approximately 0.91mm center spacing to GND stitching; SS at (122,76.0568) has approximately 1.21mm. The repaired flash GND via at (120.4,78.4) resolves the former DC isolation. The approximately 33.33mm BOOTSEL route is now after R4, so it is not an unisolated 33mm CS stub.

Recommended low-cost provision: a series damping footprint immediately at U1 SCLK, initially 0Ω, with resistance selected from measured ringing if needed. Do not claim a universal 22Ω or 33Ω value will fix all routing. Shorter direct QSPI and a continuous ground reference are preferable. Four layers would simplify this but are not intrinsically necessary for these distances.

## USB, power and noise

Complete planar paths on both sides of series resistors:

| Port | D+ | D− | Difference |
|---|---:|---:|---:|
| Native | 7.772mm | 8.077mm | 0.305mm |
| PIO | 10.228mm | 9.852mm | 0.376mm |

Both conductors in each pair have one signal via. Length skew is negligible at these distances. Pair spacing/reference and transitions deserve attention instead. These are not demonstrated 90Ω differential pairs. The [TI layout note](https://www.ti.com/lit/an/slla414a/slla414a.pdf) explains reference continuity and transition-return principles; its high-speed context does not mean every deviation here causes failure at 12Mbps.

Nearest interlayer GND connection, counting connector plated shield pads as well as vias, is about 3.85/5.45mm from native USB vias at (124.2305,69.75)/(126.2305,69.75); about 3.55/5.85mm from PIO vias at (122.2,89.4)/(124.5,89.4). Add closer grounded stitching. The native D− route also passes over a local VBUS filled region. Keep both lines over a consistent reference. Keep the PIO routing away from the crystal loop, including on the opposite layer.

All four 27Ω series resistors are present, near the MCU, with correct polarity/routing. Firmware selects GPIO13 D+, GPIO14 D−. PIO-USB enables internal GPIO pulldowns; these are 50–80kΩ in the [RP2040 datasheet](https://datasheets.raspberrypi.com/rp2040/rp2040-datasheet.pdf), not a USB host's nominal 15kΩ termination. For a standards-oriented implementation, provide proper external host pulldowns and coordinate disabling the internal pulls in PIO-USB initialization/reinitialization. This is not evidence that the already validated firmware fails, but another reason not to certify the PIO implementation as a USB PHY.

VBUS directly joins J3 to J4. No controlled downstream power switch, local current limiting, or ESD protection is fitted. The firmware advertises 100mA in usb_descriptors.c, covering the entire load seen by the PC; the keyboard can consume much of that by itself. No coordinated downstream suspend-power handling was found. The [USB 2.0 specification](https://www.pjrc.com/teensy/beta/usb20.pdf), including applicable subsequent ECNs, governs those operating states. Ordinary keyboards may work, but arbitrary keyboard/hub/PC combinations cannot be signed off. Use a current-limited, controlled-rise-time port switch and coordinate power budget/enumeration/suspend handling for robustness. Port energy storage must be designed with upstream inrush limits; blindly adding bulk capacitance to the direct VBUS connection is not a complete solution.

The routed VBUS trace is 0.3048mm wide, roughly 16.96mm in aggregate. At nominal 35µm copper its simple resistance is approximately 28mΩ (before parallel pour contribution), giving roughly 14mV at 500mA. DC trace loss is not the main problem; cable drop, inrush and total allowed current are more important.

For repeated exposed plugging, add suitable low-capacitance USB ESD protection at both connectors with short GND returns. Existing chip protection is not demonstrated system-level ESD immunity. This omission does not prevent first enumeration.

## Other subsystem and assembly checks

- RP2040 IOVDD/ADC_AVDD/USB_VDD/VREG_IN are on 3V3; VREG_OUT drives both DVDD pins on 1V1. TESTEN is grounded. Exposed pad is GND and now connected. No supply-pin miswire found.
- C3–C11/C14 decoupling and C12/C13 internal-regulator capacitors are present. Peripheral decoupling pad distances are generally a few millimetres, not zero-inductance connections. C12 is roughly 3.37mm straight-line from VREG_OUT; actual supply/return loop is longer. Improve the C12/C13 and flash C14 ground/supply loops where practical. C12/C13 effective capacitance still deserves normal voltage/tolerance checking; the requested exemption applies only to external LDO C1/C2.
- EP has one ground via. More short ground stitching near the IC and decouplers is desirable; do not blindly drill extra open vias into the solder-paste area. An untented hole can wick solder. Confirm the QFN exposed-pad stencil and assembly process with the assembler.
- LP5907 SOT23-5 pin mapping is correct: IN1, GND2, EN3 tied to VBUS, NC4, OUT5. Its 250mA rating does not imply any tiny board can dissipate maximum-load heat. At 5V input, loss is approximately 0.17W at100mA or0.425W at250mA. Assess actual current and temperature using the [TI datasheet](https://www.ti.com/lit/ds/symlink/lp5907.pdf). Keyboard current bypasses this regulator.
- Flash SS, CLK and all four IO mappings match W25Q32JV. Selected SS package is the wider SOIC8 matching the 5.3mm footprint. Do not substitute a narrow SOIC part without checking. The existing 2MiB firmware allocation and log ending at0x200000 fit the 4MiB device; unused upper capacity does not require a bootloader rewrite.
- Crystal pads1/3 are signals and2/4 grounded. Generic footprint uses 1.6×1.3mm pads at x=±1.65,y=±1.0mm. YXC recommends a different land pattern; confirm overlap/solder fillets or use its recommended footprint. XIN totals11.31mm including its capacitor branch; XOUT is1.97mm before R12 plus4.99mm after it. Neither net has a via. Shorten the loop and keep switching routes away; do not length-match the oscillator by adding track.
- SW1 follows the user's confirmed 1–2/3–4 contact pairing. Pressing connects the post-R4 branch to GND. No switch-connectivity defect found. Its missing courtyard prevents complete mechanical-clearance checking.
- RUN is tied directly to3V3: normal power-on boot is supported, but an external probe must not drive that node low. No reset switch is required. A pull-up plus RUN test pad would aid reset/recovery. BOOTSEL must be held during power-up/reset; it is not itself a reset button.
- SWDIO, SWCLK, GND and3V3 test access is provided. Use3V3 as target reference unless intentionally arranging target power; avoid uncontrolled simultaneous supplies.
- LED resistors are present, but the firmware does not initialize the two board LEDs as status outputs. Their absence from the user's shopping list is not a boot blocker; they can be DNP.
- 0402 passives, QFN and components on both sides require an appropriate assembly process. Confirm connector body clearance, LED polarity, IC pin1 and actual part heights. A 3D model or clean DRC is not proof of purchased-part fit.
- Board outline is16×36.8mm, nominal two-layer1.6mm. Smallest routed traces are0.1524mm; vias approximately0.654/0.35mm. Confirm fab support for the actual exported copper/mask/slots and remove narrow copper slivers where necessary. Existing rule settings do not constitute a manufacturer DFM review.
- Regenerate fabrication files after final changes. Existing outputs/v1.4 predate current fixes and are not the reviewed manufacturing release.

## Practical release decision

Resolve J4 fit and encode R5 DNP/10k first. Improve local GND stitching/reference continuity and shorten the crystal loop. Choose a qualified oscillator combination or explicitly accept startup characterization on the first prototype. Decide whether this is a known-keyboard bench prototype or a robust plug-in device; the latter needs USB power/protection work.

Before claiming reliable operation, bring up one assembled board with current limiting, verify3V3/1V1, BOOTSEL and SWD, repeated cold starts, flash read/program/erase, simultaneous keyboard traffic and flash activity, keyboard insertion/removal and suspend/resume. Check SCLK at the receiving end with a suitable low-capacitance probe; probe oscillator behavior carefully because a conventional probe can change its load. These are outstanding validation steps, not tests already passed by this PCB.

**No-go for a guaranteed final board. After the concrete assembly issues are closed, a small prototype run is reasonable with the documented electrical risks.**
