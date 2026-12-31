# Visualize hull push velocity in gameplay

Enable **Water Effects > PIC hull push velocity**. The yellow arrows show the outward normal component of the hull proxy's surface velocity, including rotation about the center of mass. Sample points are above the PIC bed and below the reference water level. This is a geometric debug view of the motion supplied to the solver and does not sample the instantaneous liquid surface. Arrow length is proportional to speed up to 2 m of display length. The toggle is undoable and independent of pressure and bed display.

VS2022 x64 Release with Fluid enabled built successfully. TankMap.Manifest and TankApp.MapUndoHistory passed. The Curved River feedback run with `--water-wall-velocity-debug --water-depth-debug` captured arrows during the crossing at frame 150 and exited after capture. Manual toggle and turning cases were not verified.
