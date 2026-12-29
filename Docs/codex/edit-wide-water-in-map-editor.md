# Edit wide water in Map Editor

Open a map and expand **Wide Water**. Add a rectangle with **Add River** or an ellipse with **Add Pond**. Select a region to edit its ID, shape, XZ center, half size, water level, and Z flow. Click **Apply Water Settings**, then **Save** to write the manifest. Use **Set as Default** to select the region loaded during gameplay.

The editor uses manifest validation and snapshot Undo/Redo. Renaming a default region updates its ID and the default reference together. Removing the default clears the reference. This panel edits map data; open the map in gameplay to see the water surface.

VS2022 Release x64 with Fluid enabled built successfully. TankMap.Manifest and TankApp.MapUndoHistory passed. The Undo/Redo regression covers renaming a default region, changing its water level, and reopening after saving. Interactive clicking and an editor screenshot were not verified in this run.
