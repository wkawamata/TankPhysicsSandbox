# Drive the Curved River PIC inlet

Use `--scene tracked-vehicle --map <CurvedRiver folder> --stage-wide-boundary --wide-water winding-river`. The host locates the negative-Z inlet face center on the sampled river and projects the signed flow along its tangent onto world Z. The inlet combines that base flow and the local water level with the wide-water wave height and normal velocity sampled across the face center. The existing PIC boundary shader receives these targets.

The fixed inlet accepts river flow entering from the negative-Z face. The setup rejects a face center outside the river and flow pointing out of that face. The transverse component and PIC-to-wide outlet transfer remain pending.

Fluid-enabled VS2022 x64 Release built successfully, and TankMap.Manifest and TankApp.MapUndoHistory passed. The inlet tangent was (0.0303, 0.9995), yielding 0.7996 m/s along Z from the 0.8 m/s signed flow. The initial inlet target was 3.75 m above the PIC origin (world Y = 1.0 m). At step 250, a wide-water wave changed the target to 3.7420 m and 0.8042 m/s. The 360-frame crossing validation passed with 57 wet coupling ticks and all 186,825 particles retained. Both test processes exited after capture.
