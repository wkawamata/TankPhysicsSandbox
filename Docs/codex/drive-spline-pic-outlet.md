# Drive a Curved River wave from the local PIC outlet

Use `--stage-wide-feedback --wide-water winding-river` with Curved River. The local probe samples near the positive-Z outlet face. When vehicle wet contact, outlet sample count, rise, and outward speed meet their thresholds, the host emits one wide-water wave. In the curved map, the outward-speed threshold is 0.01 m/s and the renderer limits the emitted wave to the downstream half-plane oriented by the river tangent at the outlet. The straight-river path retains its 0.025 m/s threshold and +Z direction.

At the Curved River outlet (-12, -22) m, the downstream tangent was (0.2318, 0.9728). In the 360-frame validation, the probe triggered a wave at step 115. At step 164 the analytic wave front was about 2 m downstream, at (-11.527, -20.014) m. The crossing passed with 57 wet ticks and all 186,825 particles retained. The separate capture at frame 164 reproduced the same wave events. Both launches exited after capture.

VS2022 x64 Release with Fluid enabled built successfully. TankMap.Manifest and TankApp.MapUndoHistory passed. The outlet is a one-shot visual wave driven by measured PIC flow; continuous volume exchange and propagation following the full curved centerline are outside this implementation.
