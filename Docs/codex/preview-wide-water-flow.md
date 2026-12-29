# Preview wide-water flow in Map Editor

Select a region under **Wide Water**. Its outline now contains an amber arrow aligned with world Z when the draft flow is nonzero. Changing **Flow Z (m/s)** from positive to negative reverses the arrow before Apply. Zero flow hides it. The arrow shows direction at a fixed fraction of the region size. It uses the same viewport clipping as the outline.

VS2022 Release x64 with Fluid enabled built successfully. The map manifest, map Undo/Redo and camera control tests passed. Interactive viewport verification was not performed.
