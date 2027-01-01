# Water experiment map play checklist

Open the Fluid-enabled TankSandbox build. Under **Tracked Vehicle Map**, select a row and click **Start Tracked Vehicle**. For Curved River and the nine **Exp River** entries, launch from the CMake build directory with local PIC feedback enabled, then select each map from the menu:

    .\Release\TankSandbox.exe --stage-wide-feedback --wide-water winding-river

For the other maps, launch normally. RiverCrossing uses its local PIC by default. To exercise its original straight-river hybrid feedback, use `--stage-wide-feedback --wide-water river`. The two broad-water demos on the original RiverCrossing map are available separately with `--stage-wide-river` and `--stage-wide-pond`.

| No. | Played | Name in the map list | What to check |
|---:|:---:|---|---|
| 01 | [ ] | RiverCrossing | Original authored riverbed and crossing |
| 02 | [ ] | Wide River | Straight 24 m wide river over editable terrain |
| 03 | [ ] | Curved River | S-shaped river and baseline local PIC crossing |
| 04 | [ ] | Exp Pond - Offset | Shifted ellipse, asymmetric placement and default water selection |
| 05 | [ ] | Exp Terrain - Mound | Sculpted mound and terrain-only collision |
| 06 | [ ] | Exp River - Depth 0.9m Y16 | Shallow bed, original-height PIC volume |
| 07 | [ ] | Exp River - Depth 1.8m Y16 | Medium bed, original-height PIC volume |
| 08 | [ ] | Exp River - Depth 3.6m Y16 | Archived deep comparator, original-height PIC volume |
| 09 | [ ] | Exp River - Depth 0.9m Y32 | Shallow bed, taller PIC volume |
| 10 | [ ] | Exp River - Depth 1.8m Y32 | Medium bed, taller PIC volume |
| 11 | [ ] | Exp River - Depth 0.9m Run 4m | Shallow, nominal 4 m bank run with 32 Y cells |
| 12 | [ ] | Exp River - Depth 0.9m Run 8m | Shallow, nominal 8 m bank run with 32 Y cells |
| 13 | [ ] | Exp River - Depth 1.8m Run 4m | Medium, nominal 4 m bank run with 32 Y cells |
| 14 | [ ] | Exp River - Depth 1.8m Run 8m | Medium, nominal 8 m bank run with 32 Y cells |

The built-in **Water Tank Test** is available separately from the top menu. Its depth presets are Dry 0 m, Shallow 0.30 m, Medium 0.65 m, and Deep 1.05 m. Its drive presets are Straight, Turn, and Fast entry.

The eleven new map folders preserve the experiment geometry and settings with unique GUI display names. Rows 11–14 were identical across the slope/depth, wall-pressure peaks, peak-cell and connectivity runs and are stored once each. The shifted pond retains its original RiverBed.gltf asset. Rows 06–07 previously produced zero coupled hull ticks with their low grid ceiling. They remain available for comparison with rows 09–10.

All eleven copied manifests passed JSON and asset-reference checks. The saved **Exp River - Depth 0.9m Y32** was selected by its catalog name in a Release smoke run. It passed wet coupling and retained all 44,515 particles. The app exited after capture. The Played column is left open for manual review.
