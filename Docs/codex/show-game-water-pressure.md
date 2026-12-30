# Show PIC pressure in gameplay

In a tracked-vehicle scene with local PIC enabled, open **Water Effects** and turn on **PIC Pressure**. Select **All** or a single **Pressure Y layer**. Orange markers indicate positive solver pressure, blue negative, and gray near zero. The keyboard and GUI Undo/Redo history includes the display changes. The option starts off, or can be enabled at launch with `--water-pressure-debug`.

The renderer exports liquid-cell pressure glyphs from the live GPU solver buffers and transforms their centered coordinates into the authored PIC volume. The field view uses the same GPU pass and ±2500 Pa color range as the fluid test. No CPU pressure readback is used for drawing.

Fluid-enabled VS2022 x64 Release built successfully. TankMap.Manifest and TankApp.MapUndoHistory passed. In Curved River's feedback mode, frame 150 showed positive and negative pressure markers aligned with the local PIC region. The test app closed after capture. Manual slider and Undo/Redo interactions were not exercised.
