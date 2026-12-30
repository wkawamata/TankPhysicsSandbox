# Verify a clean Wide River checkout

A fresh GitHub clone of TankPhysicsSandbox branch `codex/verify-wide-river-editing` at `85a85fa` succeeded. Recursive submodule initialization checked out JoltPhysics. GitHub returned `not our ref` for both of these pinned commits:

| Submodule | Required commit |
| --- | --- |
| RtFluidSurvey | `6555c0cdc7391a1eb6f1307c9301546634c13b62` |
| RtPbrSurvey | `fff4f7ff3dd868e9bad5c94a2d37e681bdc2a5aa` |

Fluid-enabled configure and build were blocked before CMake. The two commits need reachable GitHub refs. After publishing them, retry recursive submodule initialization, configure VS2022 x64 with `TANK_ENABLE_FLUID=ON`, and build and launch Wide River from the new checkout.
