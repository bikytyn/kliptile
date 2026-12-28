# KlipTile case (prototype v3)

A slim case on a tilting hinge, mounted in the front slot of the top frame of an Ender-3 V2.

> **Prototype.** The outline and the openings were measured from scans of the board. Two depths are estimates: 4.5 mm from the board to the top of the glass, and 4.2 mm for the tallest part on the back. Measure your board first. You can change both values (`lcd_t` and `vzadu`) in the model.

| Part | File | Note |
|---|---|---|
| Body | `stl/body.stl` | |
| Front with a raised bezel | `stl/front_bezel.stl` | print one of the two fronts |
| Front flush with the glass | `stl/front_glass.stl` | thinner, but depends on the glass height |
| Hinge, arm | `stl/hinge.stl`, `stl/arm.stl` | |
| Plugs | `stl/plug_left.stl`, `stl/plug_right.stl` | cover the hinge screw |

All parts are already in printing position and need no supports.

**Screws:** 4× M3×8 (front, from the back), 4× countersunk M3×10 (hinge, from inside the body), 1× M5×30 with a lock nut (hinge), 2× M5×10 with T-nuts (frame). The M3 screws go straight into the plastic, so no heat-set inserts are needed.

**Assembly:** screw the hinge to the body first, then put in the board and close the front. Fix the arm to the frame before you attach the hinge.

![Exploded view with numbered parts, screws and assembly steps](../docs/exploded.png)

Before a tall print, raise the Z axis by hand and check that the filament tube and cables do not touch the display.

`kliptile_case_v3.sc` is the parametric source for SolidCraft.
