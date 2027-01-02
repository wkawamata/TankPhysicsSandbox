# Visualize PIC pressure reaction in gameplay

In **Water Effects**, turn on **PIC pressure reaction**. The panel shows the force in N and torque in N m before the limiter and as applied to Jolt, with the applied scale. Torque is expressed about the center of mass, using the same moment-origin correction as the Jolt adapter. The force arrows are pink for raw and cyan for applied. Arrow length is capped at 4 m for readability. The display uses the existing coupling samples and adds no GPU readback.

The control defaults off and participates in tank settings Undo/Redo. `--water-reaction-debug` enables it at launch.

VS2022 x64 Release with Fluid enabled built successfully. TankMap.Manifest and TankApp.MapUndoHistory passed. A Curved River frame-150 capture showed raw force XYZ of (-377582, 45454, 19921) N and applied force XYZ of (-7932, 955, 418) N. The panel reported a 2.1% applied scale and showed both torque vectors. The test app exited after capture. Manual toggle and Undo/Redo were not exercised.
