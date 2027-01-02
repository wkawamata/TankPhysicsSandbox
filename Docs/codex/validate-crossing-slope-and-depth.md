# Validate crossing slope and depth in Curved River

Run four Curved River copies with depths 0.9 m and 1.8 m and nominal bank runs 4 m and 8 m. At each authored terrain sample inside the 12 m lateral half-width, set elevation to `1 - depth * clamp((12 - lateralDistance) / bankRun, 0, 1)` around the existing sinusoidal bed centerline. Outside that half-width, retain dry terrain at or above 1 m. The terrain samples are 4 m apart, so the effective slopes follow the triangles interpolated from that grid. Bank run and depth are varied independently, but both influence wet volume.

All runs used a 64 x 32 x 32 PIC grid at 0.25 m, identical spawn and throttle, 1920 x 1080, VSync off, and 360 frames in feedback mode. Add `--water-reaction-debug` to the existing water profile command for per-tick raw and applied force and torque magnitudes.

| Depth | Bank run | Wet ticks | Retained / initial | Outlet emitted / reached | Mean PIC compute / render | Peak raw / applied force |
|---:|---:|---:|---:|---:|---:|---:|
| 0.9 m | 4 m | 71 | 47,295 / 47,295 | 91 / 140 | 6.21 / 0.36 ms | 72.5 MN / 8.0 kN |
| 0.9 m | 8 m | 63 | 40,780 / 40,780 | 97 / 146 | 6.08 / 0.29 ms | 104.1 MN / 8.0 kN |
| 1.8 m | 4 m | 80 | 96,082 / 96,082 | 91 / 140 | 7.01 / 0.72 ms | 4.29 MN / 8.0 kN |
| 1.8 m | 8 m | 64 | 82,412 / 82,412 | 85 / 134 | 6.77 / 0.58 ms | 288.0 MN / 8.0 kN |

All four cases passed the crossing validation. Raw magnitudes are solver outputs with large spikes; the peak occurred at steps 78, 80, 158 and 91 respectively. Raw medians were 357, 1,008, 439 and 686 kN. Torque receives the same limiting scale. Applied peaks reached 8 kN in all cases, so these runs do not establish a physical slope-to-force relationship.

The separate tests at frame 125 with `--water-pressure-debug` capture the 1.8 m cases at the same frame for visual comparison. The splash timing counter reported 0.000 ms to the displayed precision and spray counts were not collected. This leaves a quantitative splash comparison open.

VS2022 x64 Release with Fluid enabled built successfully, and TankMap.Manifest and TankApp.MapUndoHistory passed. All six application launches exited after capture.
