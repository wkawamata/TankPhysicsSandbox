# Focus wide water in Map Editor

Select a water region under **Wide Water** and click **Focus Water**. The editor centers the camera on the draft's XZ center and water level, preserving the view direction and projection. The rectangular bounds use the corner distance and elliptical bounds use the larger semi-axis. Camera Undo/Redo restores the view. The action uses the current draft and leaves the map manifest untouched.

VS2022 Release x64 with Fluid enabled built successfully. TankApp.CameraControl, TankApp.MapUndoHistory, and TankMap.Manifest passed. Interactive viewport verification was not performed.
