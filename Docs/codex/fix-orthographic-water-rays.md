# Fix water rendering in orthographic camera slots

The water shader assumed every viewing ray started at the camera position. With saved camera slot 3, the scene uses orthographic projection and this placed water hits and opaque depth at the wrong world positions. The passes now use pixel-dependent origins on the near plane and parallel directions for orthographic rendering. Water depth, PIC splats, filtering, and broad water use the same ray convention.

VS2022 x64 Release with Fluid enabled built successfully. TankMap.Manifest and TankApp.CameraControl passed. Curved River was launched with local hybrid water and captured from perspective slot 1 and orthographic slot 3. Slot 3 shows the river between both banks; the test process was closed after capture. Camera settings were not edited.
