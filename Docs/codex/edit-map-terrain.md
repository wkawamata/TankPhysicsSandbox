# Edit local terrain in Map Editor

Open a map, expand **Terrain**, and click **Add Flat Terrain**. Adjust **Terrain origin (m)** and **Sample spacing (m)** to place the patch. Enter **Brush center XZ (m)**, **Brush radius (m)**, and **Height change (m)**, then click **Raise** or **Lower**. The effect falls off linearly to zero at the brush radius. **Save** writes the map manifest. Terrain placement and height edits use the existing Undo/Redo history.

The first version supports one 33 by 33 height grid per map and numeric brush placement. A single triangle generator supplies the rendered surface and the Jolt static collision mesh. The existing local fluid setup consumes the same collision triangles as bed input. Legacy maps without a terrain field retain their existing setup.

VS2022 Release x64 with Fluid enabled built successfully. Map manifest, map Undo/Redo, and camera control tests passed. The terrain test checks local raising and lowering, brush falloff, generated triangles, and manifest round-trip. A standalone terrain-only map loaded in Tracked Vehicle mode and rendered the authored mound; the process exited after capture. Editor button interactions and fluid behavior over edited terrain were not exercised in this run.
