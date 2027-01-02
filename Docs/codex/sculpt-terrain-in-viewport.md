# Sculpt terrain in the viewport

Open **Map Editor > Terrain** and choose **Raise** or **Lower** under **Viewport brush**. Hover over the patch to see the brush radius. Drag with the left mouse button and release to apply one undoable terrain edit. Press Escape to discard the active stroke and turn off the brush. Save writes the resulting heights to the manifest.

The stroke uses distance from each terrain sample to the traced path. Height change falls off to zero at the brush radius. Revisiting a spot within the same stroke uses its strongest influence. A ray miss breaks the path. The numerical brush and Pick Brush Center remain available.

VS2022 x64 Release with Fluid enabled built successfully. MapManifest, MapUndoHistory and MapVisualLoader tests passed. The tests cover interpolation between hits, duplicate hits, gaps, and Undo/Redo and save/reload of a Wide River stroke. Interactive mouse dragging and a screenshot were not verified.
