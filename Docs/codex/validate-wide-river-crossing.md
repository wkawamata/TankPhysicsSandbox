# Validate Curved River crossings at several depths

The baseline Curved River reaches 3.6 m depth at its deepest terrain sample. On temporary map copies, every elevation below the 1.0 m water plane was remapped to `1 - (1 - originalHeight) * scale` with scale 0.25 or 0.50. The dry terrain, spawn, water surface and commands were identical. This changes the submerged slope together with depth. Use `--stage-water-profile --stage-wide-feedback --wide-water winding-river --water-validate --capture-after-frames 360 --quit-after-capture -DisableVSync`. The actual viewport was 1920 x 1080.

| Max depth | Grid Y cells | Wet ticks | Retained particles | Outlet emitted / reached step | Mean PIC GPU |
|---:|---:|---:|---:|---:|---:|
| 0.9 m | 16 | 0 | 44,515 / 44,515 | none | 5.845 ms |
| 1.8 m | 16 | 0 | 90,373 / 90,373 | none | 6.313 ms |
| 3.6 m | 16 | 57 | 186,825 / 186,825 | 115 / 164 | 8.363 ms |
| 0.9 m | 32 | 66 | 44,515 / 44,515 | 97 / 146 | 6.293 ms |
| 1.8 m | 32 | 81 | 90,373 / 90,373 | 91 / 140 | 7.087 ms |

The 16-cell grid tops out at world Y = 1.25 m. The moving-obstacle solver requires the predicted oriented hull to fit inside the grid. The two shallow cases had zero coupled ticks with that ceiling, failing the wet-contact criterion. Raising only the ceiling to Y = 5.25 m restored coupling and outlet-wave events at the same two depths. All three coupled runs peaked at the host-limited 8 kN, so this setup cannot compare peak hydrodynamic force by depth.

The tests ran using the existing Fluid-enabled VS2022 x64 Release build. TankMap.Manifest and TankApp.MapUndoHistory passed. Each launch exited after capture. Comparison screenshots were recorded for all cases. Independent slope and splash comparisons were not performed.
