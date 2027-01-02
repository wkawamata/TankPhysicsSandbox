# Match color across the Curved River water seam

The spline hybrid PIC pass uses the same water absorption, scatter color, and sky reflection palette as broad water. Near the patch edge it blends optical path length toward the broad water plane estimate and reduces PIC refraction offsets and specular highlights. The PIC interior still preserves thickness and local wave normals.

Fluid-enabled VS2022 x64 Release built successfully. MapManifest and MapUndoHistory tests passed. At 1920 x 1080 and frame 150, the repeated inlet-enabled capture showed a smaller blue-to-green color shift across the PIC area. Differences associated with local depth, wave normals, and foam are still visible. The test application exited after capture.

Mean PIC rendering time was 1.513 ms before and 1.493 ms after. Mean wide-water rendering time was 0.137 ms before and 0.130 ms after. These are single-run observations over 151 samples per run.

Curved River follow-up: the spline hybrid PIC opacity is 75 percent of the previous value. The same frame-150 crossing capture confirmed that more of the broad water shows through while local ripples remain visible. Fluid-enabled VS2022 x64 Release built successfully and the app exited after capture.

Second adjustment: spline PIC opacity was reduced from 75 to 50 percent of the original. The Fluid-enabled Release build and matching frame-150 capture succeeded. Local ripples remain visible and the test app exited after capture.
