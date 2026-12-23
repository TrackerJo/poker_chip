# Smart Puck V1 · Fit D

Fusion project **PokerChip / Smart Puck V1 - Fit D**. The original Parts, Fit A, Fit B and Fit C designs are unchanged. This revision is for a dry fit with dummy components. All dimensions in mm.

![Assembled case](Assembly.png)
![Internal layout viewed from the display side with the PCB removed](Layout.png)
![Recessed screw heads, contacts and side vents](Rear.png)

## Print the motor test first

Print **Motor-coupon.stl** and **Motor-check.stl** in the intended build orientation. The coupon is cut from the actual tray mesh. Check that both spring tabs are separate, that the 10 × 2.7 dummy disc drops past the ramps with gentle pressure, and that the hooks retain it when inverted. Test removal with the unpowered dummy. Stop if the tabs whiten, break or fuse. Try PETG for the tabs. Inspect slicer paths at 0.12–0.15 layer height with a 0.4 nozzle. The 0.12 radial catch per side is sensitive to print tolerances. Measure before adjusting. No tab deflection or fatigue test has been performed.

![Interior of the printable tray](Tray.png)

## Fit D retention

- Three recessed screws remain. The Ø3.2 bezel collars now pass through the board and engage Ø3.72 sockets in the tray posts. A single edge key at +X aligns the two halves. Use the matched D parts. Do not force the lid or draw the halves into alignment with screws.
- Rounded guides locate a loose battery dummy on four sides. No hook or screw bears on the pouch. The 0.50 nominal vertical space is shared by all the pack tolerances, insulation and any expansion. Leave the lead path open. Device use requires verified retention against movement, wire strain, abrasion and swelling. Change the pocket or add a pack-approved restraint if testing requires it.
- Speaker center (−9.4, 10.85). Open guides locate the speaker and the PCB limits vertical movement. Keep the board underside free of components and exposed conductors over the speaker and battery. Check for rattles and loose leads before accepting this arrangement. The speaker is loose when the PCB is removed.
- Motor center (−21.15, −1.85). The two ramped tabs flex over the disc. Route wires toward −Y and around the screw post. Test for buzzing or weak vibration. No separate motor tape is specified.
- Leave both acoustic gaskets out of the first dry fit. Compare recordings, volume and rattle with the case closed. Keep the display perimeter tape and any required electrical insulation. Carrier support remains separately printable.

## Tabletop revision

Three speaker ducts exit toward +Y and the separate microphone elbow exits toward −X. The transducers stay flat. The speaker faces the tray cavity, with a printed perimeter land and optional gasket. Use a microphone whose acoustic inlet faces the tray and test its printed surround. Both paths stay above a flat tabletop. Keep the dock clear of these openings. The speaker slots start 0.95 above the base. Inspect their narrowest 0.95 tall passages after printing. Ray checks on the exported tray confirmed an open centerline through all three slots and both legs of the mic passage. Compare recorded voice clarity and playback loudness on and off a table. Acoustic performance is untested.

Screws install through the rear tray into blind bezel pilots. Heads sit 0.20 above the tabletop. The seat is 1.65 deep and pilot ends at Z 9.20. Nominal screw tip at 8.65 leaves 0.55 clearance. Never substitute a longer screw without checking that clearance. Both shell parts must be from Fit D.

## Design basis

The prior 46 board had a 23 radius. The old speaker corner at (−16.19, 19.97) was 25.71 from center. The original ESP corner was 25.48 from center. The motor shared the ESP footprint. Fit D rearranges the volumes, giving the motor its own tray pocket and routing contact wires outside the battery footprint.

A 53 × 0.8 round board leaves 0.40 radial clearance to the 53.8 cavity and a 1.60 wall in the 57 OD shell. The far corner of the protected pack envelope at (17.10, −20) has radius 26.31. The maximum modeled ESP corner has radius 24.99. The radius also accommodates three mounting collars. This is a layout proposal. It is neither the smallest possible board nor assurance that the copper, connector or antennas will fit.

Use PCB-outline-mm.dxf for the outline and three Ø3.8 nonplated locating holes. Origin at center, looking from glass toward rear. Dock key faces −Y. Hole centers (0, 23.65), (−20.4815, −11.825), (20.4815, −11.825). Reserve the Ø5.3 post areas underneath and keep the front outer annulus clear where the bezel seats. Check the Ø3.8 holes leave 0.95 to board edge with your board house. The dock key remains 5.6 wide and 2.4 high.

## Fit D interfaces

- [3S 3SM222KMT1KA-P, p.14](https://www.3system.com.tw/upload/product/3SM222KMT1KA-P_Datasheet_V1.0.pdf#page=14) — max 4.1 × 3.1 × 1.1, center (−20, 7.35). The 4.8 × 3.8 opening surrounds the entire top face. The 6.6 × 5.6 rim stops 0.20 below the PCB. If acoustic testing requires a seal, size it to the measured gap. Keep components outside that seal. Verify inlet orientation and sound quality.
- [PUI AS01808AO-3-R, drawing p.4](https://www.rxelectronics.sg/datasheet/49/as01808ao-3-r.pdf#page=4) — max 13.2 × 18.2 × 2.7 in assembly axes. Seat at Z 2.4, optional gasket 0.25 compressed, 12.9 × 17.9 outside and 10.9 × 15.9 inside. Check pad orientation and route leads sideways. The 0.60 vertical space (0.35 with gasket) excludes solder, board flex and printing error.
- [Mill-Max 1593 drawing](https://mm.digikey.com/Volume0/opasdata/d220001/medias/docus/7203/1593-0-57-15-00-00-03-0.pdf) — two Ø2.36 × 0.64 flat discs on a proposed 15 × 4 × 0.4 auxiliary PCB centered at (0, −23). Disc centers at (±4, −23) face outward through Ø3 holes. With 0.08 solder allowance the faces are 0.28 inside the base. Verify pogo stroke and alignment against actual measurements.
- Support the carrier with the 10.6 × 3.4 × 4.15 printed spacer. Allow 0.15 total for bonded retention or a compliant shim to the board. Keep the spacer area insulated and clear of components. Leave the ends free for wire pads. Test retention and load without bending the main PCB. The strip needs copper layout, wire routing and polarity assignment before fabrication. Carrier-check.stl is a gauge only.

| Z from rear | Purpose |
|---|---|
| 0–1 | Rear floor, local ports and contact recesses |
| 1.00–5.20 | Battery dummy on the floor with 0.50 nominal above it |
| 5.70–6.50 | PCB on tray posts with Ø3.2 locating collars projecting down from bezel |
| 6.60–10 | Removable bezel, 0.10 nominal board play. Add thin compliant shims at posts if needed |
| 8.15–8.25 | Perimeter display adhesive allowance |
| 8.25–9.83 | Nominal screen, Ø41.9 pocket, Ø38 opening and lower flex relief |

At maximum glass stack 1.73 the top reaches 9.98. Verify actual sample, adhesive and printed seat before bonding. The nominal board-to-glass underside gap is 1.75 instead of the old 2.00 placeholder. Check the actual rear flex, mate and bend with a section cut. The yellow block only reserves part of this volume.

## Print and assemble

1. Print the motor coupon first. Import Tray.stl, Bezel.stl, PCB-check.stl, Carrier-check.stl and Contact-spacer.stl as separate mm objects at 100%. Already placed flat at Z zero. Battery-check.stl and Speaker-check.stl are also included. All files ending in -check are optional inert gauges. The third substitutes for the bare board during testing. Check 57, 57 and 53 mm diameters in the slicer.
2. On either campus printer start with PLA for fit, 0.4 nozzle, 0.15–0.20 layers and three perimeters. Try PETG for the next iteration and recheck clearances. Keep tray rear face down and bezel screen pocket facing the bed, with the three locating collars pointing up. These orientations are baked into the STL files. Inspect the display ledge overhang and use local supports if necessary. Inspect the short shelf overhang, grille bridges and counterbores in preview. Remove strings, sharp edges and first-layer flare.
3. Check with inert mockups. Test three M2 × 7 low-profile plastic thread-forming screws with heads at most Ø3.8 × 1.45. Pilot Ø1.64 is provisional. Test the printed pilot against the actual screw maker’s guidance before tightening. The screw model depicts the core only. Seat gently without pulling distorted parts into shape.
4. Dry-fit the rear targets, speaker on its raised land, motor in its cup, and battery dummy. Check wire exits. Align the mic to its tube. Check the surround clears the PCB. Set the PCB on the posts. Guide the bezel collars through its holes on closure. Confirm it rests on all posts with no pressure on the pack.
5. Trial fit the display into the bezel and feed its tail through the relief before closing. Verify mating access and the actual insertion sequence before applying any adhesive. Check edge touches, 10 opening cycles, grille clearance, polarity key and contact travel. Do not install a live pack until tolerances, swelling clearance, wire protection and power design have been verified.

## Selection and verification boundaries

The [VCELL 402030 protected pack](https://www.vcellpower-battery.com/3.7v/3-7v-200mah-402030-small-rechargeable-lipo-battery.html) is a candidate, 3.7 V 200 mAh, maximum 32.5 × 20.5 × 4.2 with PCM. Its specified 1.5C continuous limit is 300 mA, with 5C for less than three seconds. Confirm availability, lead geometry, expansion allowance and current limits for the exact pack. Budget 3.33 mA average for 48 hours at 80% usable capacity. Measure worst-case load, voltage sag and charging temperature before approving it. Revisit the case if more clearance or capacity is required.

The Fusion script creates a new direct-model assembly with individually editable solids. Its dimensions are in PuckV1.py. Regenerating creates a separate unsaved document. The archive and STEP contain 22 solids. Pairwise Fusion boolean checks found no solid overlaps. Each STL independently checked as one watertight volume in mm. No physical print has been tested. Wire bends, antenna and ferrite, detailed power circuit, actual microphone, charger, battery termination, physical wake control, programming access and final flex mate still need ECAD and sample verification. The model includes dock interfaces only.
