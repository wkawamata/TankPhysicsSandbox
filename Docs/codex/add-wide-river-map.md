# Wide River sample map

Select **Wide River** in the Tracked Vehicle map list or open its folder in Map Editor. The 128 m by 128 m heightfield has a 24 m wide river channel, sloped banks, and a bed up to 3.6 m below the surface. The default water surface runs the length of the map with a +Z flow of 0.8 m/s.

This sample uses the existing Deferred wide-water surface without a local PIC patch. The terrain and river settings are stored in the editable map manifest.

## Edit the map after creation

1. Open **Map Editor**, select **Wide River** under **Map List**, and open it.
2. Under **Terrain**, click **Pick Brush Center** and click the riverbed or bank in the viewport. Set the radius and height change, then press **Raise** or **Lower**.
3. Under **Wide Water**, select **river**, edit the width, water level or flow, and click **Apply Water Settings**. Keep the region set as the default to load it in gameplay.
4. Click **Save**, then reopen **Wide River** in Tracked Vehicle mode to see the saved changes.

Validated by launching the map in the Fluid-enabled Release executable. The runtime log reported the expected default water dimensions, level, and flow. The screenshot shows the river and both banks from the spawn area. The application exited after capture.
