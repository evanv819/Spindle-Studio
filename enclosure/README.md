# Spindle Orb

[Project overview](../README.md) · [Assembly PDF](Spindle%20Orb%20-%20Assembly.pdf) · [Print files](STL) · [STEP model](Spindle%20Orb.step) · [Clearance checks](Clearances.md)

An 88 mm adjustable desk enclosure for the **non-B Waveshare ESP32-S3-Touch-LCD-1.46**. All dimensions are millimetres. The two rigid taper keys draw the flat battery cradle toward the tray. No rear springs, foam, screws or adhesive are required. The housing uses seven snap tongues. The remaining position clears the cable.

![Assembled CAD at 18 degrees, with simulated display](views/assembled.png)

## Start here

**Print the ring first.** With the ribbon at the notch, test that the glass sits fully against the lip without force. Measure your plug and PWR switch before a long print. The [fit report](Clearances.md) lists the limits. The printed test ring fit the original module. The remaining clearances come from CAD and mesh tests. The full print and real cell fit are unverified.

### Check your parts before printing

- **Glass** measures 44.77 mm across and 1.60 mm thick. The seat allows 0.25 mm per side. The tray clears the measured 11.80 mm pin depth by 1.50 mm.
- **Battery** is modeled around an 803040 cell with a PH1.25 lead. The nominal pocket is 42.9 × 32.4 × 9.6 mm, allowing a cell up to 42 × 31.5 × 9.2 mm. Measure the actual wrapped cell and check the lead route and connector before assembly.
- **Cable** uses a right-angle USB-C head estimated at 13.5 × 9 × 14 mm with a 4.6 mm cable. Check the bend, elbow direction and strain relief. The port will be inside the shell.
- **Button** position and travel are estimated. Dry-fit the plunger and check that it moves freely and releases before closing the seam.

### Test the glass with ring.stl

1. Print [ring.stl](STL/ring.stl) in the orientation below. Clear support and any raised first-layer edges.
2. Align the ribbon with the bottom notch. Lower the display in from the back, glass first. Keep pressure off the flex.
3. Check that the glass sits flat on the lip without force, the edge is clear all around and the fold has room. Stop if it binds or rocks. Check the printer scale and first layer before printing the front.
4. Lift the board back out. The ring tests the front opening only. It is a separate coupon and stays out of the final assembly.

### Print plan

The STLs are pre-oriented. Use 100% scale, 0.4 mm nozzle, 0.16–0.20 mm layers and 3–4 perimeters as a starting point. Use a calibrated printer. PETG is an option for the snap parts. Use a brim on parts with small first layers.

| STL | Qty | Orientation and support |
| --- | ---: | --- |
| [ring.stl](STL/ring.stl) | 1 test | Glass entry on the bed, funnel up. Keep the 1.85 mm ledge clean. Use a thin breakaway support under the ledge if needed. |
| [front.stl](STL/front.stl) | 1 | Funnel down, skirt up. Brim and build-plate supports under the mouth, steep outer curve and lip. Add local support at the guide overhangs and bore, keeping the snap slots and key channels clear. |
| [back.stl](STL/back.stl) | 1 | Rear pole down, open seam up. Brim and bed-only support under the lower dome. Keep the groove clear. |
| [tray.stl](STL/tray.stl) | 1 | Flat rear face down, pegs up. No supports. |
| [cradle.stl](STL/cradle.stl) | 1 | Flat floor down, pocket up. No supports. |
| [key.stl](STL/key.stl) | **2** | Flat face down, ramp up. No supports. Rotate one copy 180° in the assembly. |
| [plunger.stl](STL/plunger.stl) | 1 | Outer push face down and split end up. Small brim, 0.12–0.16 mm layers. Avoid support between fingers. |
| [stand.stl](STL/stand.stl) | 1 | Foot flat on bed. Bridge the 7.4 mm tunnel. Use local supports only at the upper inside rear rim if your slicer flags it. |

## Assembly

1. Clean the seat, bore, snap slots and key channels. Check that each key can slide under the empty guide ledges before fitting the electronics. Do not force a tight part.
2. Plug the right-angle USB-C head into the module with its cable pointing **toward the rear shell**. Hold the front shell face down. Lower the unit through the skirt, USB and flex toward the lower notch. Seat the glass directly against the lip. Keep the fold free.
3. From outside, insert the plunger split end first. Press just until its barb clears the inside end of the guide. Confirm the button releases. The PWR side is on your left when looking into the shell from behind.
4. Connect the battery lead before covering its socket. Route the wires through the side relief. Lower the tray with the three peg tips facing the PCB, three air holes up and broad USB cutout down. All three shoulders must sit on clear mounting lands.
5. Place the cell in the cradle with the lead through its short side cutout. Put the open face against the tray. Keep the lead clear of all bearing surfaces. The rim takes the clamping load. If the battery projects above the rim, stop.
6. Working from the center, lay one key flat against the back of the cradle with the **thin edge pointing outward** and finger hole closer to the center. Slide its two ends under the matching guide ledges. Repeat on the other side. Alternate light fingertip pressure until seated. Stop as soon as the stack is snug. No hammering or squeezing the battery. The nominal gap between the two thick edges is 25.8 mm. With oversize parts it can be much smaller.
7. Curve the cable toward the rear and down into the bottom slot. Align the rear slot with the front skirt break and the grille toward the top. Check that nothing is trapped. Press around the seam evenly. The two rims should meet without using the back to push the electronics.
8. Lay the cord into the stand from underneath and out the rear. While holding the cable slack, place the ball into the stand along the tilted mouth. Check the full tilt range before connecting power. To release the keys later, open the seam at the cable relief with a plastic pick and slide the keys inward using the finger holes.

| Tray installed, viewed from behind | Cradle and both keys installed |
| --- | --- |
| ![Tray in blue with vent holes at the top](views/tray.png) | ![Green cradle with two orange keys](views/locks.png) |

## Files and regeneration

- `Spindle Orb.step` is the eight-piece printed assembly at 18°. The test coupon, electronics and cable are excluded.
- `orb.py` defines the CadQuery solids and print transforms. Dimensions are in the `Design` dataclass. `checks/transforms.json` maps assembly coordinates to the print files. +X is screen right, +Y is up, +Z points toward the viewer. The sphere center is the origin. Glass front is Z = 22.50.
- `check.py` reloads the STLs, applies inverse transforms, builds simplified electronics and the tolerance cases, and writes the pairwise CSVs. `verify.py` checks exact solid contacts and seated height, then exports STEP. [Clearances.md](Clearances.md) and the PDF describe the supplied dimensions. Update them manually after parameter changes.

In Terminal, inside this folder with Python 3.11 installed, run the following. The original STL and report files are replaced on regeneration.

```sh
python3.11 -m venv .venv
source .venv/bin/activate
python -m pip install -r requirements.txt
python orb.py
python check.py
python verify.py
```

The design is parameterized around this board. If changing the diameter, port geometry or mounting arrangement, also check the guide coordinates, key travel, cable path and board proxies in the source.
