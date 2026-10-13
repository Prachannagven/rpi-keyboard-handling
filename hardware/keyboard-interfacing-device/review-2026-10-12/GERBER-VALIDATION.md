# Final v1.4 manufacturing-file review — 12 October 2026

**Result: PASS for a first-prototype fabrication release. No new export defect found.** This validates the supplied files against the reviewed PCB; it does not establish physical electrical performance or replace the manufacturer's process-specific CAM checks. R5 is intentionally unpopulated. J4 and the crystal are accepted user choices. The preceding review's USB power/protection and prototype-validation limitations still apply.

Reviewed directory: `hardware/keyboard-interfacing-device/outputs/v1.4/v1.4_gerbers`.

## Export consistency

Generated a separate fresh Gerber set from the current PCB using its saved plot parameters and zone checking. Compared resolved drawing primitives, aperture shapes, coordinates and region boundaries independently of draw order and aperture numbering. All files use positive drawing polarity, linear interpolation, absolute metric coordinates with matching origin; no unsupported polarity/interpolation constructs were encountered in the comparator. Layer metadata identifies the appropriate top/bottom copper, mask, paste, legend and profile layers. Timestamp/comment differences and object ordering are harmless.

| Layer file | Resolved geometry | Objects |
|---|---|---:|
| keyboard-interfacing-device-B_Cu.gbl | Match | 150 |
| keyboard-interfacing-device-B_Mask.gbs | Match | 39 |
| keyboard-interfacing-device-B_Paste.gbp | Match | 31 |
| keyboard-interfacing-device-B_Silkscreen.gbo | Match | 314 |
| keyboard-interfacing-device-Edge_Cuts.gm1 | Match | 4 |
| keyboard-interfacing-device-F_Cu.gtl | Match | 318 |
| keyboard-interfacing-device-F_Mask.gts | Match | 121 |
| keyboard-interfacing-device-F_Paste.gtp | Match | 114 |
| keyboard-interfacing-device-F_Silkscreen.gto | Match | 866 |

Drill program exactly matches a fresh export after removal of timestamp comments. The job file references all nine present Gerbers. The adjacent `v1.4_rpi_keyboard_interfacer_gerbers.zip` contains byte-identical copies of every file in the directory, with no extra payload files. This v1.4 set has been regenerated and is current; the earlier warning about stale v1.4 exports no longer applies to these exact files. SHA256 fingerprints are recorded in `gerber-file-sha256.json`.

## Copper, alignment and outline

Both copper layers match the current PCB including the repaired flash-ground connection, corrected BOOTSEL branch and four added USB GND vias. Refilled-board DRC and schematic parity report zero unconnected pads and zero electrical parity issues. Remaining results: NVPC text thickness warning and previously excluded U1 silkscreen/library mismatch. No Gerber-specific copper change was found.

Edge_Cuts contains precisely four connected 0.05mm-stroke lines forming a single closed rectangle: x117.1..133.1mm, y63.7..100.5mm. Finished outline centerline dimensions are **16.00 × 36.80mm**. Job metadata's16.05×36.85mm includes stroke width and is not an additional outline. No drawing frame or duplicate profile was found. Copper/drills/masks share the same coordinate system; the negative Gerber Y coordinates are consistent with the drill program.

Board intent: two layers,1.6mm thickness,35µm copper each side. Narrowest routed track0.1524mm; board clearance setting0.1524mm. These remain subject to the selected fabricator's capabilities.

## Drills and slots

| Tool | Diameter | Count | Intent |
|---|---:|---:|---|
| T1 |0.350mm|27|Plated vias|
| T2 |0.500mm|4|Plated testpoint holes|
| T3 |0.600mm|2 slots|Plated connector slots,2.30mm overall length|
| T4 |0.900mm|2 slots|Plated connector slots,2.50mm overall length|
| T5 |1.100mm|2|Non-plated connector locating holes|

Total35 plated features plus2 non-plated holes. G85 slot endpoints and tool widths match the PCB export. The four USB GND additions are present at (124.1,67.9),(126.1,67.9),(121.5,88.0),(128.0,87.9)mm in board coordinates.

**Manufacturer preview check:** the single `.drl` is marked MixedPlating, with per-tool plated/non-plated attributes. This is not a missing-NPTH-file error. If the fabricator ignores those attributes or requires separate files, export separate PTH/NPTH drill files rather than letting the two locating holes be misclassified. Confirm all four G85 slots are recognized as plated slots.

## Mask, paste and silkscreen

Actual Gerber copper/mask/silkscreen primitives were rendered for inspection. Openings and pad locations agree with fresh exports on both sides. No silkscreen overlap with exposed copper was detected in a10µm/pixel raster check; this is a screening check, not a substitute for exact manufacturing tolerances. SMD mask apertures are nominally pad-sized; QFN pads have approximately0.20mm gaps between adjacent openings. Fabricator mask registration/expansion rules must preserve appropriate dams.

The QFN exposed-pad paste is divided into four rounded1.29×1.29mm windows, approximately63% aggregate area coverage of the3.2×3.2mm pad. This is not a single full-area paste deposit. Ground via-in-pad and USB signal vias inside pads still require an appropriate assembly process; there is no fabrication-export change that establishes solder-wicking performance. Ordinary via tenting does not eliminate a hole within an exposed component pad.

R5 copper/mask/paste remain present, as expected for an optional component. Leaving the resistor unpopulated does not require deleting its copper. If ordering assembly, communicate DNP in the BOM; if using a stencil, avoid unnecessary solder deposition there. Both paste layers are included for stencil use, not extra copper layers.

Some connector body silkscreen extends to/outside the outline and may be clipped; the thin NVPC logo/text may print imperfectly. These are cosmetic and do not interrupt pads or traces.

## Release instruction

The existing ZIP is consistent with the reviewed directory and suitable to upload for a small prototype batch. In the vendor preview confirm16×36.8mm,two layers,1.6mm,correct plated slots and two non-plated1.1mm holes. Select the desired solderable surface finish in the order form; the job metadata's Finish=None is not a validated finish selection. Keep R5 DNP.

No source PCB or submitted fabrication files were changed during this validation. A clean file release does not imply successful startup, USB compliance or guaranteed first-assembly operation; those remain physical prototype tests.
