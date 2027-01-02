# Author a curved river

The editor and Deferred renderer currently support rectangle and ellipse footprints with flow along world Z. A curved river needs one centerline shared by the editor preview, the visible water, and later local PIC boundary sampling.

## Map data and editing

Add a third wide-water shape, `riverSpline`, with a horizontal surface level, a signed flow speed, and ordered control points. Each point stores world XZ and half width in meters. Positive flow follows the point order. Reject nonfinite values, zero width and duplicate consecutive points. Preserve the shape and schema of existing rectangle and ellipse regions on save.

In **Wide Water**, offer a conversion from the selected rectangle. Initialize a two-point centerline on its existing long axis aligned to world Z and inherit the rectangle's X half width, level and signed flow. Edit XZ and width for each point. Add, remove or reorder points in the draft. Draw the centerline, both banks, and tangent arrows. Group the completed edit in one Apply, which records one Undo command. Keep terrain editing separate so moving the water does not silently cut a new bed.

## Shared geometry and GPU rendering

Sample a centripetal Catmull–Rom curve on the CPU when the draft changes. Use linear interpolation for a two-point river and interpolate positive width along the curve. Adapt tessellation to chord error and cap the sample count. Compute cumulative distance along the river and identify the nearest segment for each sample position. At a sharp bend, reject an overlapping strip with an inline editor error rather than silently changing the river.

Give the Deferred wide-water pass an immutable GPU buffer of segment endpoints, half widths and cumulative distances. Bind it independently of the current 56-DWORD root constants, retaining the existing constant layout for old shapes. Upload when the applied geometry changes. Keep an old buffer alive until its submitting fence completes. Clip against the river's world bounds before searching for the nearest segment and preserve the opaque depth test. Use distance along the centerline and signed distance across it as ripple coordinates so flow follows bends. Benchmark the shader with a long curve before adding spatial acceleration.

Retain the current rectangle and ellipse path. Use the shared centerline query for gameplay wake placement when the shape is a spline. Keep the initial sample to Deferred broad water. A later PIC patch can sample the nearest segment tangent, surface height and signed flow at its inlet and outlet.

## Acceptance checks

- Open and save legacy Wide River and RiverCrossing with their current shape and flow preserved.
- Convert a copy of Wide River, create an S bend, and vary the width. Confirm that editor outlines match the in-game shore at the surface level.
- Test empty, duplicate and invalid points, and check two-point, S bend, reversed flow and narrow-to-wide transitions.
- Undo and redo the edit, save, reopen, and compare the same curve in gameplay.
- Compare GPU time with the existing rectangle under the same resolution and camera. Verify both shapes in a clean Fluid-enabled build.

This entry records the design. Editor, renderer and runtime changes have not been implemented or verified for this task.

## Implementation progress

MapCore now samples the centripetal Catmull–Rom centerline. Control point width is interpolated along each span and samples record cumulative distance. The lookup returns the closest segment's tangent, distance along and across the river, and interpolated width. The sampler permits up to 32 controls and 256 samples and reports failure if it cannot meet the requested chord tolerance within those limits.

VS2022 x64 Release built MapManifestTests. TankMap.Manifest passed with cases for two-point rivers, S bends, changing widths, reversed tangent, and invalid controls. Strip overlap validation, manifest storage, editor controls, and Deferred drawing remain pending.

## Manifest storage

The `riverSpline` shape saves ordered control points as `centerXZ` and `halfWidth`, together with the water level and signed `flowZ` field. For splines, the sign refers to the order of the points. The legacy rectangle and ellipse schema keeps its existing fields. Invalid widths and unsampleable centerlines are rejected on load and save.

VS2022 x64 Release with Fluid enabled built successfully. TankMap.Manifest and TankApp.MapUndoHistory passed, including the spline round-trip, rejection of invalid width, and legacy map editing. The Map Editor currently lists saved splines and their point count. Control point editing and Deferred rendering remain pending. An attempt to play a map with a selected spline reports that the renderer does not yet support it.

## Deferred drawing

Select **Curved River** in the Tracked Vehicle map list. Its five control points define an S bend with variable width. The renderer clips the wide-water surface to MapCore's sampled centerline. The shader uses distance along the curve for ripple advection and tests opaque scene depth against the water. Buffer uploads occur when the applied river changes. Terrain and rectangle water retain their existing paths.

VS2022 Release x64 with Fluid enabled built successfully, including HLSL. The manifest and map Undo/Redo tests passed. Curved River and the legacy Wide River were launched and captured successfully, and both processes exited after capture. GPU pass timing was not measured. The curve is available in Deferred gameplay; control point editing, path tracing, and local PIC blending remain pending.

## Edit river controls

Open **Curved River** in **Map Editor > Map List** and select **winding-river** under **Wide Water**. Edit each control point's XZ position and half width, append, remove or reorder points, and set signed flow and water level. To start with a straight river, select a rectangle and choose **Convert to River Spline**. Its centerline and widths seed the draft. **Revert Draft** restores the last applied spline settings.

The viewport draws the sampled centerline and both bank guides, with arrows pointing in the draft flow direction. The guides are an editing aid and do not show the rounded ends of the rendered surface. Apply commits the whole draft as one undoable operation; Save persists it. Focus Water is currently available on the legacy shapes.

VS2022 x64 Release with Fluid enabled built successfully. TankMap.Manifest and TankApp.MapUndoHistory passed, including changing a Curved River control point and flow together, Undo/Redo, save and reopen. Interactive GUI verification and screenshots were not performed.
