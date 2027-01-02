# Pick the terrain brush center in the viewport

In **Map Editor > Terrain**, choose **Pick Brush Center**, then click the terrain. The hit position fills **Brush center XZ (m)**. **Raise** and **Lower** still apply the edit as separate Undo/Redo operations. A miss keeps picking active; Escape or **Cancel Picking** ends it.

Picking intersects the current terrain triangles and supports perspective and orthographic views. The brush center field remains editable directly.

Validation: VS2022 Release x64 with Fluid enabled built successfully. Map visual loader, manifest, map Undo/Redo, and camera tests passed. Terrain picking regression covers raised and flat terrain, perspective and orthographic cameras, and misses. Interactive clicking was not verified.
