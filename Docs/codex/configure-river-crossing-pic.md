# Configure local PIC for Curved River

Curved River has an authored 64 x 16 x 32 PIC grid, with 0.25 m spacing and origin (-20, -2.75, -30) m. It covers the first part of the crossing, from the near bank toward the river center. The water level is 1 m in both passes. The local solver initializes from the same terrain triangles used for rendering and collision. The vehicle starts facing across the patch.

Run with `--scene tracked-vehicle --map <CurvedRiver folder> --stage-wide-hybrid --wide-water winding-river`. Add `--stage-water-profile --water-validate` for the scripted crossing and metrics. Normal map selection uses the broad surface. Curved River's hybrid option enables the fixed local patch and compositing. The directional inlet and outlet are still limited to the previous straight-river setup.

Fluid-enabled VS2022 x64 Release built, and TankMap.Manifest and TankApp.MapUndoHistory passed. The 1920 x 1080 hybrid run passed with 303 fixed ticks, 57 wet coupling ticks, and 186,825 of 186,825 particles retained at validation. Mean GPU time was 8.22 ms for the reported PIC tick over 360 samples, 1.87 ms for PIC water rendering and 0.14 ms for broad water rendering over 361 render samples. Both test processes exited after capture.

Vehicle-driven broad waves extended past the local patch. This run did not exercise PIC-to-broad outlet transfer. The in-water screenshot shows a visible transition between the local surface and the broad surface, so visual continuity remains open.
