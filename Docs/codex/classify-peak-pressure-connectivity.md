# Classify liquid connectivity at pressure peaks

In water profile mode, the GPU walks the open-face pressure graph for each new tick peak of at least 1 MPa. It records the number of discovered cells and whether it found air, finished an enclosed component, or exhausted the 128-cell budget. The walk reuses the existing 64-byte result and does not run in ordinary gameplay. The last two PIC PEAK CELL columns are the discovered count and status (0 skipped, 1 enclosed, 2 free surface, 3 budget exceeded).

| Max depth / bank run | Raw force peak step | Contact pressure | Connectivity |
|---|---:|---:|---|
| 0.9 / 4 m | 78 | -452.78 MPa | Enclosed, 2 cells |
| 0.9 / 8 m | 80 | -381.79 MPa | Enclosed, 3 cells |
| 1.8 / 4 m | 158 | +6.62 MPa | Reached air after discovering 35 cells |
| 1.8 / 8 m | 90 | -344.47 MPa | Enclosed, 4 cells |

The largest negative pressures occurred in small fully enclosed liquid components. An enclosed incompressible component has no free-surface pressure reference, and a moving wall can introduce a net flux incompatible with its fixed volume. The next solver experiment should check and correct the component's divergence compatibility as well as the pressure reference. The observed smaller positive outlier had a free-surface path and should be tracked separately.

Fluid-enabled VS2022 x64 Release built successfully. TankMap.Manifest and TankApp.MapUndoHistory passed. All four feedback runs passed particle retention and closed after capture. No solver changes were made.
