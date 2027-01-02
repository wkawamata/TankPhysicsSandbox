# Diagnose peak hull contact pressures

The existing 32-byte pressure impulse record now includes maximum absolute hull-contact cell pressure and the sum of contact face samples over the substeps. These fields use the existing readback. The force and torque reduction, applying impulses and feedback limits retain their existing behavior. The fields are logged as two additional columns in the water reaction profile.

The four repeat runs used the same temporary slope/depth maps, 64 x 32 x 32 PIC grid and 360-frame feedback setup. Each row describes the step with the largest raw resultant force. Median pressure is the median of per-tick maxima during coupled ticks.

| Depth / bank run | Peak step | Raw force | Contact pressure | Median contact pressure | Face samples |
|---|---:|---:|---:|---:|---:|
| 0.9 / 4 m | 78 | 72.46 MN | 452.78 MPa | 0.39 MPa | 848 |
| 0.9 / 8 m | 80 | 104.06 MN | 381.79 MPa | 1.22 MPa | 356 |
| 1.8 / 4 m | 158 | 4.70 MN | 3.78 MPa | 0.38 MPa | 2915 |
| 1.8 / 8 m | 91 | 288.01 MN | 396.45 MPa | 0.99 MPa | 1662 |

The large magnitudes occur in pressure values already supplied to the hull impulse reduction, which excludes Jolt's force application as the source. The case with the most face samples had the smallest peak force. The observations do not isolate the exact offending stencil, boundary condition, or linear solve behavior.

Fluid-enabled VS2022 x64 Release built successfully. TankMap.Manifest and TankApp.MapUndoHistory passed. All four crossings retained all particles, emitted outlet waves, and exited after capture. The applied force peak was 8 kN in each run.
