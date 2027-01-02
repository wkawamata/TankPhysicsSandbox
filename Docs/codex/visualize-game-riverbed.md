# Visualize the local PIC riverbed in gameplay

With local PIC enabled, use **Water Effects > PIC bed** to select **Elevation** or **Water depth**. The separate **PIC grid bounds** toggle draws the yellow simulation box. These controls are independent of pressure and support Undo/Redo through the tank settings history. All overlays start off.

The grid uses the CPU riverbed samples originally provided to PIC. The overlay shows every fourth XZ node and the last node at each edge, with no GPU readback. Water depth is reference water level minus bed elevation. Lines are registered when the display changes and released when stage water stops. The command-line options `--water-bed-debug` and `--water-depth-debug` enable the corresponding overlay and the bounds for capture.

Fluid-enabled VS2022 x64 Release built successfully. TankMap.Manifest and TankApp.MapUndoHistory passed. The Curved River feedback-mode captures at frame 150 showed both bed display modes and the bounds. Both app launches exited automatically after capture. Manual control and Undo/Redo interactions were not exercised.
