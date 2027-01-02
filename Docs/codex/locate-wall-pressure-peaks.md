# Locate peak pressure cells in Curved River

The pressure reaction readback captures the cell and substep with the largest absolute hull-contact pressure in each host tick. It also captures its signed pressure, pressure stencil diagonal, divergence before and after projection, and six neighbor classes. The existing readback expands from 32 to 64 bytes. No extra readback or pressure solve changes were added.

All four cases used the previous 360-frame Curved River feedback setup at 1920 x 1080. Each row records the cell observed at the peak raw-force step. Indices are zero-based. Neighbor order is -X, +X, -Y, +Y, -Z, +Z.

| Depth / bank run | Step / substep | Cell XYZ | Pressure | Diagonal | Divergence before / after (1/s) | Neighbors |
|---|---:|---|---:|---:|---:|---|
| 0.9 / 4 m | 78 / 4 | 6,14,15 | -452.78 MPa | 1 | -76.24 / -130.28 | bed, hull, bed, hull, liquid, bed |
| 0.9 / 8 m | 80 / 5 | 10,14,15 | -381.79 MPa | 2 | -91.11 / -220.29 | bed, hull, bed, hull, liquid, liquid |
| 1.8 / 4 m | 158 / 2 | 63,8,15 | +4.47 MPa | 3 | -25.95 / -0.005 | hull, box, bed, liquid, liquid, liquid |
| 1.8 / 8 m | 91 / 4 | 10,13,18 | -396.46 MPa | 1 | -24.08 / -114.69 | bed, hull, bed, hull, hull, liquid |

The three largest negative pressures occurred in liquid cells with four or five solid faces between the hull and riverbed. Projection increased divergence magnitude at those cells. The local stencil alone does not determine whether the wider liquid component has a pressure reference at a free surface.

Fluid-enabled VS2022 x64 Release built successfully. TankMap.Manifest and TankApp.MapUndoHistory passed. All four crossings passed particle retention and exited after capture. This task recorded the pressure solver behavior without attempting a correction.
