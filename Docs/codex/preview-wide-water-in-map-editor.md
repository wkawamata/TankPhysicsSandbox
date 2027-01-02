# Preview wide water in Map Editor

Open **Wide Water** and select a river or pond. A cyan outline follows the current draft's shape, XZ center, half size, and water level before Apply. Collapse the panel to hide the outline. Apply and Save retain their existing behavior.

The viewport overlay draws four rectangle edges or 64 ellipse segments at the authored water level. It uses the editor camera with frustum clipping before perspective division. The outline remains visible over scene geometry to help position water below terrain. It does not create a water surface or rebuild scene resources during typing.

Validation: VS2022 Release x64 with Fluid enabled built successfully. TankMap.Manifest and TankApp.MapUndoHistory passed. The viewport outline was not visually verified in an interactive run.
