# Spindle Orb — fit report

All linear quantities are in mm. Values describe CAD or exported mesh geometry. The printed front ring fit the original display. **The complete assembly is unverified in hardware.** Estimated hardware features use the dimensions below. A zero gap at a designated seat means face contact.

## Closure result

**Pass for the modeled stack.** The back is empty apart from its socket and vents. Two solid sliding keys retain the front stack. The keys move farther inward when the stack is thicker, so their outer tips then sit farther from the curved rear wall. There is no leaf-spring travel to consume.

| Closed assembly check | Nominal | Oversize |
| --- | ---: | ---: |
| Battery tested, L × W × T | 42 × 31.5 × 9.2 | 42 × 31.5 × 8.5 |
| Depth from glass front to tray front | 13.30 | 13.60 |
| Clearance above 11.80 pin tips to disc face | 1.50 | 1.80 |
| Glass front to exposed rear surface of cradle | 26.25 | 27.15 |
| Key leading-edge distance from centerline | 29.50 | 22.00 |
| Minimum rearward travel of removable stack before rear shell collision | 15.12 | 21.77 |
| Fixed guide tails to back, axial | 16.93 | 16.93 |
| **Governing axial clearance including fixed guides** | **15.12** | **16.93** |
| Shortest 3D clearance to back, removable parts | 4.34 | 10.00 |
| Shortest 3D clearance including fixed guide tails | 4.34 | 8.34 |
| Additional 1.50 rearward interference probe, oversize inserts vs back | — | Zero collision, 9.91 minimum gap remaining |
| Cell headroom below the tray | 0.40 | 0.80 |
| Cell side gap per side, long / short axes | 0.45 / 0.45 | 0.15 / 0.15 |
| Tray to front guides, insertion minimum | 0.65 | 0.50 |
| Cradle to front guides, insertion minimum | 0.70 | 0.55 |
| Plunger to estimated PCB at rest / at 0.75 stroke | 1.02 / 0.368 | 0.683 / 0.033 |

The axial test translates each solid along −Z until it first encounters the rear shell, holding the rest of the electronics out of that measurement. The values measure spare room to the lid. The keys hold the tray in place. Wires, plug, mating surfaces and the seam snap are checked separately. The 1.50 probe is deliberately applied beyond the assembled position.

### Oversize convention

Each removable printed part grows 0.30 in overall dimensions, with mating datums fixed. The disc and peg height each independently grow 0.30. Peg and pilot diameters grow 0.30. The cradle starts 0.60 farther back and grows 0.30 in height, width and length. Its cavity additionally loses 0.30 per side and 0.30 in depth. Both keys grow 0.30 in length, width and thickness. The button rod and barb grow 0.30 in diameter and its tip reaches 0.30 farther inward. The rod fits the nominal bore with 0.05 radial clearance.

The front and rear shells use nominal mating dimensions. A supplementary case reserves another 0.30 for proud key shelves. This leaves 5.625 of ramp engagement and 0.525 between keys during second-key insertion. A 0.30 error on both sides of every running fit is a different condition. It could jam the 0.15 snap fit or the plunger. Calibrate XY and hole compensation before a full print.

## Hard dimensions and routes

| Feature | Geometry | Clearance or result |
| --- | --- | --- |
| Ball | Ø88, inner R41.60 | 2.40 nominal spherical wall, locally reinforced |
| Cover glass | Ø44.77 × 1.60 in Ø45.27 | 0.25 radial, contacts lip axially |
| Touch aperture | Ø41.57, 45° funnel to Ø58.82 | 1.60 radial capture, 1.60 axial lip, 1.105 radial beyond Ø39.36 panel |
| Skirt | R40.55 outside, R39.35 inside | Ø78.70 clear, 1.20 wall |
| Rear socket | R40.70, 5.95 deep | 0.15 radial, 0.40 axial at 5.55 skirt end |
| Seven bump tips | R40.95 in R41.10 groove | 0.40 rise, 0.15 seated radial gap, 0.25 radial deflection to pass throat |
| Glass / board / head through skirt | R22.385 / 25.357 / 36.283 | 16.965 / 13.993 / 3.067 radial spare |
| Tray / cradle through skirt | Nominal then oversize | 13.15 / 11.02 nominal, 12.94 / 10.81 oversize |
| Keys / cell through skirt | Installed radial envelopes | 2.99 / 13.10 nominal, 8.66 / 13.10 oversize |
| Tray / contacts | 2.00 disc, Ø4.10 pads, 5.65 high | Seat at 7.65 depth on three mounting lands only |
| M2 pilots | Ø1.53 × 0.63 into assumed Ø2.00 holes | 0.235 radial, 0.085 oversize. Through-holes must be unobstructed |
| Cradle | 46.2 × 35.7 × 10.95 outside, floor 1.35, walls 1.65 | 0.05 below 11.00 nominal limit, 10.42 above 0.60 skirt requirement nominal |
| Keys | 16.60 × 42.50, 1.40 to 4.056 thick | 0.16 taper, 6.20 shelf length. Both keys bear on cradle floor |
| Plunger | Ø4.00 in Ø4.40, Ø4.80 split barb | 0.20 radial running gap, 0.20 catch, 1.40 split, end 1.50 proud at centerline |
| Speaker | Seven 2.00-wide rear slots, 9–18 long, three Ø3.50 tray vents | Open internal path around tray. Stand can attenuate sound |
| Seat | R44.30, shell 2.60, opening normal 44° up | 0.30 radial CAD, 0.27455 minimum centered mesh gap |
| Stand mouth | Plane 3.60 forward of center along opening normal | R44.153 throat, 0.153 insertion spare. Gravity cradle with a raised front rim |
| 25 tilt positions | 6° to 29° in 1° steps plus 17.5° | No collision. Button at least 11.44 from stand |
| Desk lift | 13.00 analytic seated sphere | STL low point 13.17 at 6°, 13.11 at 18°, 13.03 at 29° |
| Cable | Ø4.60, 7.40 × 8.60 rear tunnel, open below | 1.40 each side, 2.00 above/below on straight run. 1.373 minimum swept clearance |
| Bottom opening | 7.40 wide, elongated for tilt | Rear seam entry and 33.0-long stand throat allow cable lay-in |

## Estimates to check on actual hardware

| Item | Assumed envelope | Available margin and action |
| --- | --- | --- |
| Ribbon | 17.5 wide, fold 2.0 beyond R19.68 | 20.5 × 2.4 notch gives 1.50 per side, 0.40 in depth. Extra 0.30 axial relief at glass rear |
| PCB & lobe | R19.70 plus a conservative rectangular bottom lobe 26.40 wide, Y = −21.65 | 1.30 between modeled pin zone and nearest guide. Verify actual lobe width and rear components |
| Flat PCB rear | 7.65 behind glass | No designed air gap at pads. A 0.30 deeper PCB reduces tray-to-pin gap to 1.20. Change pcb_back if different |
| Mounting | (0, 18.06), (±11.77, −14.64) from screen center | At Ø2.00, alignment budget 0.235 radius nominal. Confirm at least Ø4.10 clear pad lands. The full pin proxy excludes R2.45 at each pad, giving 0.40 lateral clearance to the posts |
| USB-C | 8.94 × 3.26 centered 7.90 behind front, opening at Y = −21.65 | Internal connection. Plug clearance governs. The housing has no external USB insertion hole |
| Elbow head | 13.50 wide × 9.00 deep × 14.00 along −Y, centered on the port | 0.85 per side at local relief, 0.55 toward front, about 0.68 extra length at fixed thickness, 0.60 to ideal spherical wall at far corner. These independent maxima cannot be combined |
| Cable exit and bend | Rearward at Y = −31.35. Modeled centerline radii 8.0 inside, 7.3 under ball | 1.373 minimum modeled route clearance. Verify actual strain relief and minimum bend radius. No stiffness or twist simulation |
| PWR | Center 8.30 below panel top, X = 17.70 at switch face, depth 7.90 assumed | 0.40 rest gap, 0.35 actuation available in 0.75 stroke. A nominal 3.0-wide switch face gives 0.18 Y alignment allowance per side over a 2.64-wide fork tip. Verify actual depth, button width and travel |
| Battery lead | PH1.25 lead, unknown connector body | 8.00 side relief through rim, 8.20 tray slot. For a 3.00 wire bundle, 2.50 per side at rim. Connect before installing the tray. Connector fit itself is unverified |
| Speaker | Exact position unknown | Airflow openings only. No alignment or acoustic gain is assumed |

## Audit files

All exported STLs were reloaded and checked as one watertight solid each. CadQuery solid intersections at the seven printed bearing interfaces gave zero common volume. The largest numerical overlap from reloaded float STL contacts was 0.000672 mm³ at the seam. The mesh rejection threshold was 0.01 mm³. The check does not predict friction, material strain, creep, warp, hinge life, button return, battery behavior or resistance to knocks. The stand has no hard tilt stops.

- [Nominal pairs](checks/nominal.csv) and [oversize pairs](checks/oversize.csv) contain every tested component pair. The pin zone is a keep-out proxy with mounting and USB reliefs. Its distance to the tray includes the lateral gap to the pads. The disc face gap is reported above.
- [Axial and radial fits](checks/closure.csv), [guide travel](checks/guide_travel.csv), [insertion](checks/insertion.csv), [additional oversize tests](checks/tolerance.csv) and [exact CAD contacts](checks/cad_contacts.csv).
- [Tilt sweep](checks/tilt.csv) and [seated height](checks/seated.csv). Ball-to-stand gaps are concentric running fits. Seated checks lower the mesh vertically until first contact. The cable model uses inflated capsules and a flat termination at the plug.
