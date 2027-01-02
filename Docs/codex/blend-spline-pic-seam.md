# Blend the spline river PIC seam

The spline hybrid compositor fades the local surface over 25 percent of the shorter patch side, clamped to 0.75–2.5 m. This is 2.0 m on Curved River. It also reduces variation in PIC normals and white foam toward the outer edge. The comparison retains the existing 0.75 m transition in the legacy hybrid path.

VS2022 x64 Release with Fluid enabled built successfully. TankMap.Manifest and TankApp.MapUndoHistory passed. At 1920 x 1080 with VSync off, the 150-frame entry capture showed a softer outer edge. The moving PIC interior and differences in light and color remain visible. The 360-frame run passed wet coupling and particle retention (186,825 of 186,825). Both launched processes exited after capture.

| Capture | PIC pass mean before / after | Wide pass mean before / after |
|---|---:|---:|
| 150 frames | 1.51 / 1.61 ms | 0.13 / 0.14 ms |
| 360 frames | 1.87 / 1.85 ms | 0.14 / 0.14 ms |

Each number is the mean of one run. Timing differences alone do not establish a regression or improvement. The change is confined to visual compositing; physical inlet and outlet coupling for curved channels remains pending.
