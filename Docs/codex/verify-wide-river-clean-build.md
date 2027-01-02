# Verify a clean Wide River checkout

A fresh GitHub clone of TankPhysicsSandbox branch `codex/verify-wide-river-editing` at `85a85fa` succeeded. Recursive submodule initialization checked out JoltPhysics. GitHub returned `not our ref` for both of these pinned commits:

| Submodule | Required commit |
| --- | --- |
| RtFluidSurvey | `6555c0cdc7391a1eb6f1307c9301546634c13b62` |
| RtPbrSurvey | `fff4f7ff3dd868e9bad5c94a2d37e681bdc2a5aa` |

Fluid-enabled configure and build were blocked before CMake. The two commits need reachable GitHub refs. After publishing them, retry recursive submodule initialization, configure VS2022 x64 with `TANK_ENABLE_FLUID=ON`, and build and launch Wide River from the new checkout.

## After publishing the dependency commits

Both commits were pushed to `codex/tank-wide-river-dependency` in their respective GitHub repositories. Recursive initialization in the verification checkout succeeded for all four gitlinks, including the nested RtPbrSurvey at `f892c82`.

VS2022 x64 configured with `TANK_ENABLE_FLUID=ON` and the default renderer submodule. Release built TankSandbox and MapUndoHistoryTests. The Wide River editing test passed. Running the newly built executable loaded the 24 m by 128 m water surface at 0.8 m/s and exited after capture.

The checkout and build directory were new. Configuration used this machine's existing vcpkg dependencies and NuGet packages. The GameInput restore script detected system version 4.0.306.0 instead of the pinned 3.5.270. The build used the available pinned package via `TANK_GAMEINPUT_PACKAGE_DIR`. A full dependency installation on a machine without preinstalled tools and packages was not verified.
