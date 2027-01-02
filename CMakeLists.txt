cmake_minimum_required(VERSION 3.25)

project(TankPhysicsSandbox LANGUAGES CXX)

include(CTest)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    # CMake and Visual Studio can compile one target with /MP. /FS serializes
    # writes to its shared PDB and prevents C1041 during clean rebuilds.
    add_compile_options(/FS)
endif()

# â”€â”€ Jolt Physics â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
set(DOUBLE_PRECISION OFF)
set(GENERATE_DEBUG_SYMBOLS ON)
set(INTERPROCEDURAL_OPTIMIZATION ON)
set(CPP_RTTI_ENABLED OFF)
set(CPP_EXCEPTIONS_ENABLED OFF)
set(USE_SSE4_1 ON)
set(USE_SSE4_2 ON)
set(USE_AVX ON)
set(USE_AVX2 ON)
set(USE_AVX512 OFF)
set(USE_LZCNT ON)
set(USE_TZCNT ON)
set(USE_F16C ON)
set(USE_FMADD ON)
set(USE_STATIC_MSVC_RUNTIME_LIBRARY OFF)
set(ENABLE_ALL_WARNINGS OFF)
set(OVERRIDE_CXX_FLAGS OFF)
set(JPH_USE_DX12 OFF CACHE BOOL "Disable Jolt's optional DX12 debug renderer." FORCE)
add_subdirectory(External/JoltPhysics/Build External/JoltPhysics)

# â”€â”€ RtPbrSurvey (D3D12 renderer) â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
set(TANK_RENDERER_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/External/RtPbrSurvey" CACHE PATH
    "RtPbrSurvey source directory, normally the pinned submodule.")

option(TANK_ENABLE_FLUID "Build the optional GPU fluid coupling host." OFF)
if(TANK_ENABLE_FLUID)
    set(fluid_dir "${CMAKE_CURRENT_SOURCE_DIR}/External/RtFluidSurvey")
    if(NOT EXISTS "${fluid_dir}/RtFluidJolt/CMakeLists.txt")
        message(FATAL_ERROR "Initialize External/RtFluidSurvey before enabling TANK_ENABLE_FLUID.")
    endif()
    set(RTFLUID_JOLT_TARGET Jolt)
    add_subdirectory("${fluid_dir}/RtFluidEngine" deps/RtFluidEngine)
    add_subdirectory("${fluid_dir}/RtFluidJolt" deps/RtFluidJolt)
    set(RTPBRSURVEY_ENABLE_WATER_SURFACE ON)
endif()
add_subdirectory("${TANK_RENDERER_SOURCE_DIR}" External/RtPbrSurvey)


find_package(nlohmann_json CONFIG REQUIRED)

add_library(TankDiagnostics STATIC src/Diagnostics/Log.cpp src/Diagnostics/Log.h)
target_include_directories(TankDiagnostics PUBLIC src)
if(MSVC)
    target_compile_options(TankDiagnostics PRIVATE /W4 /permissive- /utf-8)
endif()

add_library(TankMapCore STATIC
    src/Map/GltfRoles.cpp
    src/Map/GltfRoles.h
    src/Map/GltfHitMesh.cpp
    src/Map/GltfHitMesh.h
    src/Map/MapEditing.cpp
    src/Map/MapEditing.h
    src/Map/MapClearCondition.cpp
    src/Map/MapClearCondition.h
    src/Map/MapAssetCatalog.cpp
    src/Map/MapAssetCatalog.h
    src/Map/MapFolder.cpp
    src/Map/MapCatalog.cpp
    src/Map/MapFolder.h
    src/Map/MapHierarchy.cpp
    src/Map/MapSelection.cpp
    src/Map/MapSelection.h
    src/Map/MapHierarchy.h
    src/Map/MapManifest.cpp
    src/Map/RiverSpline.cpp
    src/Map/RiverSpline.h
    src/Map/MapManifest.h
)
target_include_directories(TankMapCore PUBLIC src)
target_link_libraries(TankMapCore PRIVATE nlohmann_json::nlohmann_json)
if(MSVC)
    target_compile_options(TankMapCore PRIVATE /W4 /permissive-)
endif()

add_library(TankPhysicsCore STATIC
    src/Physics/TankCollisionProfile.cpp
    src/Physics/TankCollisionProfile.h
    src/Physics/TankCollisionProfileJson.cpp
    src/Physics/TankCollisionProfileJson.h
    src/Physics/TankJoltShape.cpp
    src/Physics/TankJoltShape.h
    src/Physics/TankHitRegionQuery.cpp
    src/Physics/TankHitRegionQuery.h
    src/Physics/EnemyAttackType.h
    src/Physics/EnemyEditorJson.cpp
    src/Physics/EnemyEditorJson.h
    src/Physics/CombatSettings.cpp
    src/Physics/CombatSettings.h
    src/Physics/PlayerCombatState.cpp
    src/Physics/PlayerCombatState.h
    src/Physics/AssaultWeapon.cpp
    src/Physics/AssaultWeapon.h
    src/Physics/BoxDropTest.cpp
    src/Physics/BoxDropTest.h
    src/Physics/PhysicsTypes.h
    src/Physics/PhysicsEnvironmentSettings.h
    src/Physics/PhysicsEnvironmentSettingsJson.cpp
    src/Physics/PhysicsEnvironmentSettingsJson.h
    src/Physics/MapDefinition.cpp
    src/Physics/MapDefinition.h
    src/Physics/MapDefinitionJson.cpp
    src/Physics/MapDefinitionJson.h
    src/Physics/MobilityTypes.h
    src/Physics/MobilityStateMachine.cpp
    src/Physics/MobilityStateMachine.h
    src/Physics/PhysicsWorld.cpp
    src/Physics/PhysicsWorld.h
    src/Physics/SpecialActionRecognizer.cpp
    src/Physics/SpecialActionRecognizer.h
    src/Physics/SpecialMoveTypes.h
    src/Physics/SpecialMoveStateMachine.cpp
    src/Physics/SpecialMoveStateMachine.h
    src/Physics/RollingObstructionDetector.cpp
    src/Physics/RollingObstructionDetector.h
    src/Physics/RollingRecoveryController.cpp
    src/Physics/RollingRecoveryController.h
    src/Physics/RollingSafetyCoordinator.cpp
    src/Physics/RollingSafetyCoordinator.h
    src/Physics/RollingSpeedOptimizer.cpp
    src/Physics/RollingSpeedOptimizer.h
    src/Physics/RollingSpeedTuning.h
    src/Physics/RollingProfile.cpp
    src/Physics/RollingProfile.h
    src/Physics/MortarProfile.cpp
    src/Physics/MortarProfile.h
    src/Physics/MortarAimController.cpp
    src/Physics/MortarAimController.h
    src/Physics/MortarAimIntegration.cpp
    src/Physics/MortarAimIntegration.h
    src/Physics/SpecialActionInputAdapter.h
    src/Physics/SpecialMoveInputProcessor.h
    src/Physics/MortarCameraCue.h
    src/Physics/RollingSafetyStateMapper.h
    src/Rendering/MortarRangeCue.h
    src/Rendering/MortarRangeGeometry.h
    src/Physics/StaticMeshShape.cpp
    src/Physics/StaticMeshShape.h
    src/Physics/TankController.cpp
    src/Physics/TankController.h
    src/Physics/ImpactMarkBuffer.h
    src/Physics/TankMotionObservation.cpp
    src/Physics/TankMotionObservation.h
    src/Physics/TankSettingsJson.cpp
    src/Physics/TankSettingsJson.h
    src/Physics/TankTypes.h
    src/Physics/TestObstacleLayout.cpp
    src/Physics/TestObstacleLayout.h
    src/Physics/EnemyNavigationSetup.cpp
    src/Physics/EnemyNavigationSetup.h
    src/Physics/NavigationGrid.cpp
    src/Physics/NavigationGrid.h
    src/Physics/SimpleNavigationMovement.cpp
    src/Physics/SimpleNavigationMovement.h
    src/Physics/TrackedVehicleTest.cpp
    src/Physics/TrackedVehicleTest.h
)

target_include_directories(TankPhysicsCore
    PUBLIC
        src
)

target_link_libraries(TankPhysicsCore
    PUBLIC
        Jolt
    PRIVATE
        TankDiagnostics
        TankMapCore
        nlohmann_json::nlohmann_json
)

add_library(TankInputCore STATIC
    src/Input/GamepadState.h
    src/Input/TankInputMapper.cpp
    src/Input/TankInputMapper.h
)

target_include_directories(TankInputCore
    PUBLIC
        src
)

add_library(TankInputMappingJson STATIC
    src/Input/InputDeviceProfiles.h
    src/Input/InputDeviceProfilesJson.cpp
    src/Input/InputDeviceProfilesJson.h
    src/Input/TankInputMappingJson.cpp
    src/Input/TankInputMappingJson.h
)
target_include_directories(TankInputMappingJson PUBLIC src)
target_link_libraries(TankInputMappingJson PUBLIC TankInputCore nlohmann_json::nlohmann_json)

set(TANK_GAMEINPUT_VERSION "3.5.270" CACHE STRING "Microsoft.GameInput NuGet version.")
set(TANK_GAMEINPUT_PACKAGE_DIR
    "${CMAKE_CURRENT_SOURCE_DIR}/packages/Microsoft.GameInput.${TANK_GAMEINPUT_VERSION}"
    CACHE PATH
    "Microsoft.GameInput NuGet package directory.")
set(TANK_GAMEINPUT_INCLUDE_DIR "${TANK_GAMEINPUT_PACKAGE_DIR}/native/include")
set(TANK_GAMEINPUT_LIBRARY "${TANK_GAMEINPUT_PACKAGE_DIR}/native/lib/x64/GameInput.lib")
set(TANK_GAMEINPUT_RUNTIME "${TANK_GAMEINPUT_PACKAGE_DIR}/redist/x64/GameInputRedist.dll")

if(NOT EXISTS "${TANK_GAMEINPUT_INCLUDE_DIR}/GameInput.h" OR
   NOT EXISTS "${TANK_GAMEINPUT_LIBRARY}" OR
   NOT EXISTS "${TANK_GAMEINPUT_RUNTIME}")
    message(FATAL_ERROR
        "Microsoft.GameInput NuGet package was not found. "
        "Run scripts/Restore-GameInput.ps1.")
endif()

add_library(TankWindowsInput STATIC
    src/Platform/Windows/WindowsGamepad.cpp
    src/Platform/Windows/WindowsGamepad.h
)

target_include_directories(TankWindowsInput
    PUBLIC
        src
    PRIVATE
        "${TANK_GAMEINPUT_INCLUDE_DIR}"
)

target_compile_definitions(TankWindowsInput PRIVATE USING_GAMEINPUT)

target_link_libraries(TankWindowsInput
    PUBLIC
        "${TANK_GAMEINPUT_LIBRARY}"
        dinput8
        dxguid
)

# â”€â”€ TankSandbox executable â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
add_executable(TankSandbox
    src/App/MapEditorMode.cpp
    src/App/MapEditorMode.h
    src/App/ExternalUndoEdit.h
    src/App/CameraEditState.h
    src/App/UndoHistory.h
    src/App/SnapshotUndoEdit.h
    src/App/ManifestUndoEdit.h
    src/App/TankSettingsUndo.h
    src/App/MapFolderRegistryStore.cpp
    src/App/MapFolderRegistryStore.h
    src/Platform/Windows/MapFolderPicker.cpp
    src/Platform/Windows/MapFolderPicker.h
    src/main.cpp
    src/App/BoxDropMode.cpp
    src/App/BoxDropMode.h
    src/App/CameraController.cpp
    src/App/CameraController.h
    src/App/CameraSettingsStore.cpp
    src/App/CameraSettingsStore.h
    src/App/UiLayoutSettingsStore.cpp
    src/App/UiLayoutSettingsStore.h
    src/App/UiVisibilityUndo.h
    src/App/TankSettingsStore.cpp
    src/App/TankSettingsStore.h
    src/App/RollingSpeedOptimizationSession.cpp
    src/App/RollingSpeedOptimizationSession.h
    src/App/RollingProfileSlotSelection.h
    src/App/RollingProfileStore.cpp
    src/App/RollingProfileStore.h
    src/App/MortarProfileStore.cpp
    src/App/MortarProfileStore.h
    src/App/TankVisualSettingsStore.cpp
    src/App/TankVisualSettingsStore.h
    src/App/TrackedVehicleMode.cpp
    src/App/TrackedVehicleMode.h
    src/Rendering/BoxDropScenePresenter.h
    src/Rendering/BoxDropScenePresenter.cpp
    src/Rendering/MapEditorScenePresenter.cpp
    src/Rendering/MapEditorScenePresenter.h
    src/Rendering/MapVisualLoader.cpp
    src/Rendering/MapVisualLoader.h
    src/Rendering/CameraSettings.h
    src/Rendering/CameraSettingsJson.cpp
    src/Rendering/TankVisualSettings.h
    src/Rendering/TankVisualSettingsJson.cpp
    src/Rendering/TankVisualSettingsJson.h
    src/Rendering/TankModelExporter.cpp
    src/Rendering/TankModelExporter.h
    src/Rendering/PhysicsDebugOverlay.h
    src/Rendering/PhysicsDebugOverlay.cpp
    src/Rendering/TrackedVehicleScenePresenter.h
    src/Rendering/ImpactMarkGeometry.h
    src/Rendering/TrackedVehicleScenePresenter.cpp
    src/Diagnostics/Log.h
    src/Platform/Windows/DebugLogSink.cpp
    src/Platform/Windows/DebugLogSink.h
    src/Ui/SceneTreeUI.cpp
    src/Ui/SceneTreeUI.h
    src/Ui/OutputPanel.cpp
    src/Ui/OutputPanel.h
    src/Ui/CameraPanel.cpp
    src/Ui/CameraPanel.h
    src/Ui/RendererSettingsPanel.cpp
    src/Ui/RendererSettingsPanel.h
    src/Ui/EnemyUnitEditorWindow.cpp
    src/Ui/EnemyUnitEditorWindow.h
    src/Ui/TankCollisionProfileEditor.cpp
    src/Ui/TankCollisionProfileEditor.h
    src/Ui/PerformancePanel.cpp
    src/Ui/PerformancePanel.h
    src/App/PerformanceMeter.h
    src/App/PerformanceReport.h
    src/Ui/TrackedVehiclePanel.cpp
    src/Ui/TrackedVehiclePanel.h
    src/TankSandboxApp.cpp
    src/TankSandboxApp.h
    src/stdafx.h
)

target_precompile_headers(TankSandbox
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src/stdafx.h"
)

set_target_properties(TankSandbox PROPERTIES
    WIN32_EXECUTABLE TRUE
    VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
)

# ALL_BUILD is a CMake utility target and cannot be launched. Select the game executable for F5.
set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT TankSandbox)

target_include_directories(TankSandbox
    PRIVATE
        External/JoltPhysics
        "${TINYGLTF_INCLUDE_DIR}"
)

target_link_libraries(TankSandbox
    PRIVATE
        TankMapCore
        ole32
        shell32
        uuid
        TankPhysicsCore
        TankDiagnostics
        TankInputCore
        TankInputMappingJson
        TankWindowsInput
        Jolt
        RtPbrSurvey::SceneRenderer
)

target_compile_definitions(TankSandbox
    PRIVATE
        WIN32 _WINDOWS _UNICODE UNICODE
        TANK_SOURCE_CONFIG_DIR="${CMAKE_CURRENT_SOURCE_DIR}/Config"
        TANK_SOURCE_ASSETS_MAP_DIR="${CMAKE_CURRENT_SOURCE_DIR}/Assets/Map"
)

if(MSVC)
    target_compile_options(TankSandbox PRIVATE /W4 /permissive /utf-8)
endif()

# â”€â”€ D3D12 Agility SDK â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
rtpbrsurvey_copy_runtime_files(TankSandbox)

if(TANK_ENABLE_FLUID)
    add_library(TankFluidHost STATIC src/App/FluidCoupling.cpp src/App/FluidCoupling.h)
    target_link_libraries(TankFluidHost PUBLIC TankPhysicsCore RtFluid::Jolt PRIVATE d3d12)
    target_include_directories(TankFluidHost PUBLIC src)
    target_sources(TankSandbox PRIVATE src/App/WaterTestMode.cpp src/App/WaterTestMode.h
        src/App/StageWater.cpp src/App/StageWater.h)
    target_compile_definitions(TankSandbox PRIVATE TANK_ENABLE_FLUID)
    target_link_libraries(TankSandbox PRIVATE TankFluidHost)
    if(BUILD_TESTING)
        add_executable(FluidCouplingTests tests/FluidCouplingTests.cpp)
        target_link_libraries(FluidCouplingTests PRIVATE TankFluidHost d3d12 dxgi)
    endif()
endif()


add_custom_command(TARGET TankSandbox POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${TANK_GAMEINPUT_RUNTIME}"
        "$<TARGET_FILE_DIR:TankSandbox>/GameInputRedist.dll"
    COMMENT "Copying pinned GameInput runtime ${TANK_GAMEINPUT_VERSION}"
)

add_custom_command(TARGET TankSandbox POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/Assets/Map"
        "$<TARGET_FILE_DIR:TankSandbox>/Assets/Map"
    COMMENT "Copying Map editor assets"
)

add_custom_command(TARGET TankSandbox POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/Assets/TankModels"
        "$<TARGET_FILE_DIR:TankSandbox>/Assets/TankModels"
    COMMENT "Copying Tank model assets"
)

add_executable(TankPhysicsCli
    src/cli/TankPhysicsCli.cpp
)

target_link_libraries(TankPhysicsCli
    PRIVATE
        TankMapCore
        ole32
        shell32
        uuid
        TankPhysicsCore
)

if(MSVC)
    target_compile_options(TankPhysicsCli PRIVATE /W4 /permissive-)
endif()

if(BUILD_TESTING)
    add_executable(TankHitRegionQueryTests tests/TankHitRegionQueryTests.cpp)
    target_link_libraries(TankHitRegionQueryTests PRIVATE TankPhysicsCore)
    if(MSVC)
        target_compile_options(TankHitRegionQueryTests PRIVATE /W4 /permissive- /utf-8)
    endif()
    add_test(NAME TankPhysics.TankHitRegionQuery COMMAND TankHitRegionQueryTests)

    add_executable(UndoHistoryTests tests/UndoHistoryTests.cpp)
    target_include_directories(UndoHistoryTests PRIVATE src)
    if(MSVC)
        target_compile_options(UndoHistoryTests PRIVATE /W4 /permissive- /utf-8)
    endif()
    add_test(NAME TankApp.UndoHistory COMMAND UndoHistoryTests)

    add_executable(TankSettingsUndoTests tests/TankSettingsUndoTests.cpp)
    target_include_directories(TankSettingsUndoTests PRIVATE src)
    if(MSVC)
        target_compile_options(TankSettingsUndoTests PRIVATE /W4 /permissive- /utf-8)
    endif()
    add_test(NAME TankApp.TankSettingsUndo COMMAND TankSettingsUndoTests)

    add_executable(MapSelectionTests tests/MapSelectionTests.cpp)
    target_link_libraries(MapSelectionTests PRIVATE TankMapCore)
    add_test(NAME TankMap.Selection COMMAND MapSelectionTests)
    add_executable(MapUndoHistoryTests tests/MapUndoHistoryTests.cpp)
    target_link_libraries(MapUndoHistoryTests PRIVATE TankMapCore)
    if(MSVC)
        target_compile_options(MapUndoHistoryTests PRIVATE /W4 /permissive- /utf-8)
    endif()
    add_test(NAME TankApp.MapUndoHistory COMMAND MapUndoHistoryTests
        "${CMAKE_CURRENT_SOURCE_DIR}/Assets/Map/WideRiver/Manifest.json"
        "${CMAKE_CURRENT_SOURCE_DIR}/Assets/Map/CurvedRiver/Manifest.json")

    add_executable(LogTests tests/LogTests.cpp)
    target_link_libraries(LogTests PRIVATE TankDiagnostics)
    if(MSVC)
        target_compile_options(LogTests PRIVATE /W4 /permissive- /utf-8)
    endif()
    add_test(NAME TankDiagnostics.Log COMMAND LogTests)
    add_executable(MapEditingTests tests/MapEditingTests.cpp)
    target_link_libraries(MapEditingTests PRIVATE TankMapCore)
    if(MSVC)
        target_compile_options(MapEditingTests PRIVATE /W4 /permissive-)
    endif()
    add_test(NAME TankMap.Editing COMMAND MapEditingTests)

    add_executable(MapClearConditionTests tests/MapClearConditionTests.cpp)
    target_link_libraries(MapClearConditionTests PRIVATE TankMapCore)
    if(MSVC)
        target_compile_options(MapClearConditionTests PRIVATE /W4 /permissive-)
    endif()
    add_test(NAME TankMap.ClearCondition COMMAND MapClearConditionTests)

    add_executable(GltfRolesTests tests/GltfRolesTests.cpp)
    target_link_libraries(GltfRolesTests PRIVATE TankMapCore nlohmann_json::nlohmann_json)
    if(MSVC)
        target_compile_options(GltfRolesTests PRIVATE /W4 /permissive-)
    endif()
    add_test(NAME TankMap.GltfRoles COMMAND GltfRolesTests)

    add_executable(GltfHitMeshTests tests/GltfHitMeshTests.cpp)
    target_link_libraries(GltfHitMeshTests PRIVATE TankMapCore)
    if(MSVC)
        target_compile_options(GltfHitMeshTests PRIVATE /W4 /permissive-)
    endif()
    add_test(NAME TankMap.GltfHitMesh COMMAND GltfHitMeshTests)

    add_executable(GltfNodeMeshTests
        "${TANK_RENDERER_SOURCE_DIR}/Tests/GltfNodeMeshTests.cpp")
    target_link_libraries(GltfNodeMeshTests PRIVATE RtPbrSurvey::SceneRenderer)
    if(MSVC)
        target_compile_options(GltfNodeMeshTests PRIVATE /permissive)
    endif()
    add_test(NAME TankRendering.GltfNodeMesh COMMAND GltfNodeMeshTests)

    add_executable(MapVisualLoaderTests
        src/Rendering/MapEditorScenePresenter.cpp
        src/Rendering/MapVisualLoader.cpp
        tests/MapVisualLoaderTests.cpp)
    target_include_directories(MapVisualLoaderTests PRIVATE src)
    target_compile_definitions(MapVisualLoaderTests PRIVATE
        TANK_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(MapVisualLoaderTests PRIVATE TankMapCore RtPbrSurvey::SceneRenderer)
    if(MSVC)
        target_compile_options(MapVisualLoaderTests PRIVATE /W4 /permissive-)
    endif()
    add_test(NAME TankRendering.MapVisualLoader COMMAND MapVisualLoaderTests)

    add_executable(MapAssetCatalogTests tests/MapAssetCatalogTests.cpp)
    target_link_libraries(MapAssetCatalogTests PRIVATE TankMapCore)
    if(MSVC)
        target_compile_options(MapAssetCatalogTests PRIVATE /W4 /permissive-)
    endif()
    add_test(NAME TankMap.AssetCatalog COMMAND MapAssetCatalogTests)

    add_executable(MapCatalogTests tests/MapCatalogTests.cpp)
    target_link_libraries(MapCatalogTests PRIVATE TankMapCore)
    add_test(NAME TankMap.Catalog COMMAND MapCatalogTests)

    add_executable(MapFolderTests tests/MapFolderTests.cpp)
    target_link_libraries(MapFolderTests PRIVATE TankMapCore)
    if(MSVC)
        target_compile_options(MapFolderTests PRIVATE /W4 /permissive-)
    endif()
    add_test(NAME TankMap.Folder COMMAND MapFolderTests)

    add_executable(GateTests tests/GateTests.cpp)
    target_link_libraries(GateTests PRIVATE TankPhysicsCore TankMapCore)
    target_compile_definitions(GateTests PRIVATE TANK_TEST_GATE_ASSETS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/Assets/Map/Templates")
    add_test(NAME TankPhysics.Gates COMMAND GateTests)

    add_executable(MapManifestTests tests/MapManifestTests.cpp)
    target_link_libraries(MapManifestTests PRIVATE TankMapCore nlohmann_json::nlohmann_json)
    if(MSVC)
        target_compile_options(MapManifestTests PRIVATE /W4 /permissive-)
    endif()
    add_test(NAME TankMap.Manifest COMMAND MapManifestTests)

    add_executable(MapDefinitionTests tests/MapDefinitionTests.cpp)
    target_link_libraries(MapDefinitionTests PRIVATE TankPhysicsCore)
    add_test(NAME TankPhysics.MapDefinition COMMAND MapDefinitionTests)

    add_executable(StaticMeshShapeTests tests/StaticMeshShapeTests.cpp)
    target_link_libraries(StaticMeshShapeTests PRIVATE TankPhysicsCore TankMapCore)
    if(MSVC)
        target_compile_options(StaticMeshShapeTests PRIVATE /W4 /permissive-)
    endif()
    add_test(NAME TankPhysics.StaticMeshShape COMMAND StaticMeshShapeTests)

    add_executable(ManifestTrackedVehicleTests tests/ManifestTrackedVehicleTests.cpp)
    target_link_libraries(ManifestTrackedVehicleTests PRIVATE TankPhysicsCore TankMapCore)
    if(MSVC)
        target_compile_options(ManifestTrackedVehicleTests PRIVATE /W4 /permissive-)
    endif()
    add_test(NAME TankPhysics.ManifestTrackedVehicle COMMAND ManifestTrackedVehicleTests)

    add_executable(TankModelExporterTests
        src/Rendering/TankModelExporter.cpp
        tests/TankModelExporterTests.cpp
    )
    target_precompile_headers(TankModelExporterTests PRIVATE src/stdafx.h)
    target_include_directories(TankModelExporterTests PRIVATE
        src
        "${TINYGLTF_INCLUDE_DIR}")
    target_link_libraries(TankModelExporterTests PRIVATE
        TankPhysicsCore
        RtPbrSurvey::SceneRenderer)
    add_test(NAME TankRendering.ModelExporter COMMAND TankModelExporterTests)

    add_executable(CameraSettingsStoreTests
        src/App/CameraSettingsStore.cpp
        src/Rendering/CameraSettingsJson.cpp
        tests/CameraSettingsStoreTests.cpp
    )
    target_include_directories(CameraSettingsStoreTests PRIVATE src)
    target_link_libraries(CameraSettingsStoreTests PRIVATE nlohmann_json::nlohmann_json)

    add_executable(MapFolderRegistryStoreTests
        src/App/MapFolderRegistryStore.cpp
        tests/MapFolderRegistryStoreTests.cpp
    )
    target_include_directories(MapFolderRegistryStoreTests PRIVATE src)
    target_link_libraries(MapFolderRegistryStoreTests PRIVATE nlohmann_json::nlohmann_json)

    add_executable(UiLayoutSettingsStoreTests
        src/App/UiLayoutSettingsStore.cpp
        tests/UiLayoutSettingsStoreTests.cpp
    )
    target_include_directories(UiLayoutSettingsStoreTests PRIVATE src)
    target_link_libraries(UiLayoutSettingsStoreTests PRIVATE nlohmann_json::nlohmann_json)

    add_executable(DriveTelemetryTests tests/DriveTelemetryTests.cpp)
    target_include_directories(DriveTelemetryTests PRIVATE src)
    if(MSVC)
        target_compile_options(DriveTelemetryTests PRIVATE /W4 /permissive- /utf-8)
    endif()

    add_executable(TankSettingsStoreTests
        src/App/TankSettingsStore.cpp
        tests/TankSettingsStoreTests.cpp
    )
    target_include_directories(TankSettingsStoreTests PRIVATE src)
    target_link_libraries(TankSettingsStoreTests PRIVATE TankPhysicsCore nlohmann_json::nlohmann_json)

    add_executable(RollingProfileStoreTests
        src/App/RollingProfileStore.cpp
        tests/RollingProfileStoreTests.cpp
    )
    target_include_directories(RollingProfileStoreTests PRIVATE src)
    target_link_libraries(RollingProfileStoreTests PRIVATE TankPhysicsCore nlohmann_json::nlohmann_json)

    add_executable(MortarProfileStoreTests
        src/App/MortarProfileStore.cpp
        tests/MortarProfileStoreTests.cpp
    )
    target_include_directories(MortarProfileStoreTests PRIVATE src)
    target_link_libraries(MortarProfileStoreTests PRIVATE TankPhysicsCore nlohmann_json::nlohmann_json)

    add_executable(TankVisualSettingsStoreTests
        src/App/TankVisualSettingsStore.cpp
        src/Rendering/TankVisualSettingsJson.cpp
        tests/TankVisualSettingsStoreTests.cpp
    )
    target_include_directories(TankVisualSettingsStoreTests PRIVATE src)
    target_link_libraries(TankVisualSettingsStoreTests PRIVATE nlohmann_json::nlohmann_json)

    add_test(
        NAME TankApp.CameraSettingsStore
        COMMAND CameraSettingsStoreTests
    )
    add_test(
        NAME TankApp.MapFolderRegistryStore
        COMMAND MapFolderRegistryStoreTests
    )
    add_test(
        NAME TankApp.UiLayoutSettingsStore
        COMMAND UiLayoutSettingsStoreTests
    )
    add_test(NAME TankUi.DriveTelemetry COMMAND DriveTelemetryTests)
    add_test(
        NAME TankApp.TankSettingsStore
        COMMAND TankSettingsStoreTests
    )
    add_test(
        NAME TankApp.RollingProfileStore
        COMMAND RollingProfileStoreTests
    )
    add_test(NAME TankApp.MortarProfileStore COMMAND MortarProfileStoreTests)
    add_test(
        NAME TankApp.TankVisualSettingsStore
        COMMAND TankVisualSettingsStoreTests
    )

    add_executable(TankControllerTests
        tests/TankControllerTests.cpp
    )
    target_link_libraries(TankControllerTests
        PRIVATE
            TankPhysicsCore
    )
    if(MSVC)
        target_compile_options(TankControllerTests PRIVATE /W4 /permissive-)
    endif()

    add_executable(TankMotionObservationTests
        tests/TankMotionObservationTests.cpp
    )
    target_link_libraries(TankMotionObservationTests
        PRIVATE
            TankPhysicsCore
    )
    if(MSVC)
        target_compile_options(TankMotionObservationTests PRIVATE /W4 /permissive-)
    endif()

    add_executable(MobilityStateMachineTests
        tests/MobilityStateMachineTests.cpp
    )
    target_link_libraries(MobilityStateMachineTests
        PRIVATE
            TankPhysicsCore
    )
    if(MSVC)
        target_compile_options(MobilityStateMachineTests PRIVATE /W4 /permissive-)
    endif()

    add_executable(SpecialActionRecognizerTests
        tests/SpecialActionRecognizerTests.cpp
    )
    target_link_libraries(SpecialActionRecognizerTests PRIVATE TankPhysicsCore)
    if(MSVC)
        target_compile_options(SpecialActionRecognizerTests PRIVATE /W4 /permissive-)
    endif()

    add_executable(SpecialMoveTypesTests
        tests/SpecialMoveTypesTests.cpp
    )
    target_link_libraries(SpecialMoveTypesTests PRIVATE TankPhysicsCore)
    if(MSVC)
        target_compile_options(SpecialMoveTypesTests PRIVATE /W4 /permissive-)
    endif()

    add_executable(SpecialMoveStateMachineTests
        tests/SpecialMoveStateMachineTests.cpp
    )
    target_link_libraries(SpecialMoveStateMachineTests PRIVATE TankPhysicsCore)
    if(MSVC)
        target_compile_options(SpecialMoveStateMachineTests PRIVATE /W4 /permissive-)
    endif()

    add_executable(SpecialMoveIntegrationTests
        tests/SpecialMoveIntegrationTests.cpp
    )
    target_link_libraries(SpecialMoveIntegrationTests PRIVATE TankPhysicsCore)
    if(MSVC)
        target_compile_options(SpecialMoveIntegrationTests PRIVATE /W4 /permissive-)
    endif()

    add_executable(RollingObstructionDetectorTests
        tests/RollingObstructionDetectorTests.cpp
    )
    target_link_libraries(RollingObstructionDetectorTests PRIVATE TankPhysicsCore)
    if(MSVC)
        target_compile_options(RollingObstructionDetectorTests PRIVATE /W4 /permissive-)
    endif()

    add_executable(RollingRecoveryControllerTests
        tests/RollingRecoveryControllerTests.cpp
    )
    target_link_libraries(RollingRecoveryControllerTests PRIVATE TankPhysicsCore)
    if(MSVC)
        target_compile_options(RollingRecoveryControllerTests PRIVATE /W4 /permissive-)
    endif()

    add_executable(RollingSafetyCoordinatorTests
        tests/RollingSafetyCoordinatorTests.cpp
    )
    target_link_libraries(RollingSafetyCoordinatorTests PRIVATE TankPhysicsCore)
    if (MSVC)
        target_compile_options(RollingSafetyCoordinatorTests PRIVATE /W4 /permissive-)
    endif()

    add_executable(MortarAimControllerTests
        tests/MortarAimControllerTests.cpp
    )
    target_link_libraries(MortarAimControllerTests PRIVATE TankPhysicsCore)
    if (MSVC)
        target_compile_options(MortarAimControllerTests PRIVATE /W4 /permissive-)
    endif()

    add_executable(MortarAimIntegrationTests
        tests/MortarAimIntegrationTests.cpp
    )
    target_link_libraries(MortarAimIntegrationTests PRIVATE TankPhysicsCore)
    if (MSVC)
        target_compile_options(MortarAimIntegrationTests PRIVATE /W4 /permissive-)
    endif()

    add_executable(MortarProjectileTests
        tests/MortarProjectileTests.cpp
    )
    target_link_libraries(MortarProjectileTests PRIVATE TankPhysicsCore)
    if (MSVC)
        target_compile_options(MortarProjectileTests PRIVATE /W4 /permissive-)
    endif()

    add_executable(SpecialActionInputAdapterTests
        tests/SpecialActionInputAdapterTests.cpp
    )
    target_link_libraries(SpecialActionInputAdapterTests PRIVATE TankPhysicsCore)
    if (MSVC)
        target_compile_options(SpecialActionInputAdapterTests PRIVATE /W4 /permissive-)
    endif()

    add_executable(SpecialMoveInputProcessorTests
        tests/SpecialMoveInputProcessorTests.cpp
    )
    target_link_libraries(SpecialMoveInputProcessorTests PRIVATE TankPhysicsCore)
    if (MSVC)
        target_compile_options(SpecialMoveInputProcessorTests PRIVATE /W4 /permissive-)
    endif()

    add_executable(MortarCameraCueTests tests/MortarCameraCueTests.cpp)
    target_link_libraries(MortarCameraCueTests PRIVATE TankPhysicsCore)
    if(MSVC)
        target_compile_options(MortarCameraCueTests PRIVATE /W4 /permissive-)
    endif()
    add_executable(MortarRangeCueTests tests/MortarRangeCueTests.cpp)
    target_link_libraries(MortarRangeCueTests PRIVATE TankPhysicsCore)
    if(MSVC)
        target_compile_options(MortarRangeCueTests PRIVATE /W4 /permissive-)
    endif()
    add_executable(MortarRangeGeometryTests tests/MortarRangeGeometryTests.cpp)
    target_link_libraries(MortarRangeGeometryTests PRIVATE TankPhysicsCore)
    if(MSVC)
        target_compile_options(MortarRangeGeometryTests PRIVATE /W4 /permissive-)
    endif()
    add_executable(RollingSafetyStateMapperTests tests/RollingSafetyStateMapperTests.cpp)
    target_link_libraries(RollingSafetyStateMapperTests PRIVATE TankPhysicsCore)
    if(MSVC)
        target_compile_options(RollingSafetyStateMapperTests PRIVATE /W4 /permissive-)
    endif()

    add_executable(PhysicsWorldTests
        tests/PhysicsWorldTests.cpp
    )
    target_link_libraries(PhysicsWorldTests
        PRIVATE
            TankPhysicsCore
    )
    if(MSVC)
        target_compile_options(PhysicsWorldTests PRIVATE /W4 /permissive-)
    endif()

    add_executable(BoxDropPlaybackTests tests/BoxDropPlaybackTests.cpp)
    target_include_directories(BoxDropPlaybackTests PRIVATE src)
    if(MSVC)
        target_compile_options(BoxDropPlaybackTests PRIVATE /W4 /permissive-)
    endif()

    add_executable(TankSettingsJsonTests
        tests/TankSettingsJsonTests.cpp
    )
    target_link_libraries(TankSettingsJsonTests
        PRIVATE
            TankPhysicsCore
    )
    if(MSVC)
        target_compile_options(TankSettingsJsonTests PRIVATE /W4 /permissive-)
    endif()

    add_executable(TankInputMappingJsonTests
        tests/TankInputMappingJsonTests.cpp
    )
    target_link_libraries(TankInputMappingJsonTests PRIVATE TankInputMappingJson)
    if(MSVC)
        target_compile_options(TankInputMappingJsonTests PRIVATE /W4 /permissive-)
    endif()

    add_test(
        NAME TankPhysics.BoxDrop
        COMMAND TankPhysicsCli --test box-drop --steps 300 --dt 0.0166667
    )
    set_tests_properties(TankPhysics.BoxDrop PROPERTIES
        PASS_REGULAR_EXPRESSION "PASS box-drop"
    )

    add_test(NAME TankPhysics.BoxDropPlayback COMMAND BoxDropPlaybackTests)

    add_test(
        NAME TankPhysics.TopologyMapCli
        COMMAND TankPhysicsCli
            --test map
            --map "${CMAKE_CURRENT_SOURCE_DIR}/Assets/Map/topology_course.json"
            --settle-steps 180
            --steps 300
            --dt 0.0166667
            --throttle 1
            --min-forward-distance 5
            --min-final-y 0
    )
    set_tests_properties(TankPhysics.TopologyMapCli PROPERTIES
        PASS_REGULAR_EXPRESSION "PASS map"
    )

    add_test(
        NAME TankPhysics.MobilityMapCli
        COMMAND TankPhysicsCli
            --test map
            --map "${CMAKE_CURRENT_SOURCE_DIR}/Assets/Map/mobility_course.json"
            --tank-settings "${CMAKE_CURRENT_SOURCE_DIR}/tests/data/tank_mobility.json"
            --settle-steps 180
            --steps 480
            --dt 0.0166667
            --throttle 1
            --min-forward-distance 45
            --min-final-y 0
    )
    set_tests_properties(TankPhysics.MobilityMapCli PROPERTIES
        PASS_REGULAR_EXPRESSION "PASS map"
    )

    add_test(
        NAME TankPhysics.AllMapFilesCli
        COMMAND TankPhysicsCli
            --test maps
            --map-directory "${CMAKE_CURRENT_SOURCE_DIR}/Assets/Map"
    )
    set_tests_properties(TankPhysics.AllMapFilesCli PROPERTIES
        PASS_REGULAR_EXPRESSION "PASS maps"
    )

    add_test(
        NAME TankPhysics.MobilityEvaluationCli
        COMMAND TankPhysicsCli
            --test mobility
            --tank-settings "${CMAKE_CURRENT_SOURCE_DIR}/tests/data/tank_mobility.json"
            --settle-steps 180
            --dt 0.0166667
    )
    set_tests_properties(TankPhysics.MobilityEvaluationCli PROPERTIES
        PASS_REGULAR_EXPRESSION "PASS mobility"
    )

    add_test(
        NAME TankPhysics.MobilitySlopeCli
        COMMAND TankPhysicsCli
            --test mobility-slope
            --tank-settings "${CMAKE_CURRENT_SOURCE_DIR}/tests/data/tank_mobility.json"
            --dt 0.0166667
    )
    set_tests_properties(TankPhysics.MobilitySlopeCli PROPERTIES
        PASS_REGULAR_EXPRESSION "PASS mobility-slope"
    )

    add_test(
        NAME TankPhysics.MobilityStepCli
        COMMAND TankPhysicsCli
            --test mobility-step
            --tank-settings "${CMAKE_CURRENT_SOURCE_DIR}/tests/data/tank_mobility.json"
            --dt 0.0166667
    )
    set_tests_properties(TankPhysics.MobilityStepCli PROPERTIES
        PASS_REGULAR_EXPRESSION "PASS mobility-step"
    )

    add_test(
        NAME TankPhysics.MobilityOrientationCli
        COMMAND TankPhysicsCli
            --test mobility-orientation
            --tank-settings "${CMAKE_CURRENT_SOURCE_DIR}/tests/data/tank_mobility.json"
            --dt 0.0166667
    )
    set_tests_properties(TankPhysics.MobilityOrientationCli PROPERTIES
        PASS_REGULAR_EXPRESSION "PASS mobility-orientation"
    )

    add_test(
        NAME TankPhysics.MobilityAllCli
        COMMAND TankPhysicsCli
            --test mobility-all
            --tank-settings "${CMAKE_CURRENT_SOURCE_DIR}/tests/data/tank_mobility.json"
            --settle-steps 180
            --dt 0.0166667
    )
    set_tests_properties(TankPhysics.MobilityAllCli PROPERTIES
        PASS_REGULAR_EXPRESSION "PASS mobility-all"
    )

    add_test(
        NAME TankPhysics.TankControllerBoundary
        COMMAND TankControllerTests
    )

    add_test(
        NAME TankPhysics.TankMotionObservation
        COMMAND TankMotionObservationTests
    )

    add_test(
        NAME TankPhysics.MobilityStateMachine
        COMMAND MobilityStateMachineTests
    )

    add_test(
        NAME TankPhysics.SpecialActionRecognizer
        COMMAND SpecialActionRecognizerTests
    )

    add_test(
        NAME TankPhysics.SpecialMoveTypes
        COMMAND SpecialMoveTypesTests
    )

    add_test(
        NAME TankPhysics.SpecialMoveStateMachine
        COMMAND SpecialMoveStateMachineTests
    )

    add_test(
        NAME TankPhysics.SpecialMoveIntegration
        COMMAND SpecialMoveIntegrationTests
    )

    add_test(
        NAME TankPhysics.RollingObstructionDetector
        COMMAND RollingObstructionDetectorTests
    )

    add_test(
        NAME TankPhysics.RollingRecoveryController
        COMMAND RollingRecoveryControllerTests
    )
    add_test(
        NAME TankPhysics.RollingSafetyCoordinator
        COMMAND RollingSafetyCoordinatorTests
    )
    add_test(
        NAME TankPhysics.MortarAimController
        COMMAND MortarAimControllerTests
    )
    add_test(
        NAME TankPhysics.MortarAimIntegration
        COMMAND MortarAimIntegrationTests
    )
    add_test(
        NAME TankPhysics.MortarProjectile
        COMMAND MortarProjectileTests
    )
    add_test(
        NAME TankPhysics.SpecialActionInputAdapter
        COMMAND SpecialActionInputAdapterTests
    )
    add_test(
        NAME TankPhysics.SpecialMoveInputProcessor
        COMMAND SpecialMoveInputProcessorTests
    )
    add_test(NAME TankPhysics.MortarCameraCue COMMAND MortarCameraCueTests)
    add_test(NAME TankPhysics.MortarRangeCue COMMAND MortarRangeCueTests)
    add_test(NAME TankPhysics.MortarRangeGeometry COMMAND MortarRangeGeometryTests)
    add_test(NAME TankPhysics.RollingSafetyStateMapper COMMAND RollingSafetyStateMapperTests)

    add_test(
        NAME TankPhysics.PhysicsWorld
        COMMAND PhysicsWorldTests
    )

    add_test(
        NAME TankPhysics.TankSettingsJson
        COMMAND TankSettingsJsonTests
    )
    add_test(
        NAME TankPhysics.TankInputMappingJson
        COMMAND TankInputMappingJsonTests
    )

    add_executable(PhysicsEnvironmentSettingsJsonTests
        tests/PhysicsEnvironmentSettingsJsonTests.cpp
    )
    target_link_libraries(PhysicsEnvironmentSettingsJsonTests
        PRIVATE
            TankPhysicsCore
    )
    if(MSVC)
        target_compile_options(PhysicsEnvironmentSettingsJsonTests PRIVATE /W4 /permissive-)
    endif()

    add_test(
        NAME TankPhysics.PhysicsEnvironmentSettingsJson
        COMMAND PhysicsEnvironmentSettingsJsonTests
    )

    add_executable(MapDefinitionJsonTests
        tests/MapDefinitionJsonTests.cpp
    )
    target_link_libraries(MapDefinitionJsonTests PRIVATE TankPhysicsCore)
    if(MSVC)
        target_compile_options(MapDefinitionJsonTests PRIVATE /W4 /permissive-)
    endif()
    add_test(
        NAME TankPhysics.MapDefinitionJson
        COMMAND MapDefinitionJsonTests
    )

    add_executable(TankVisualSettingsJsonTests
        src/Rendering/TankVisualSettingsJson.cpp
        tests/TankVisualSettingsJsonTests.cpp
    )
    target_include_directories(TankVisualSettingsJsonTests PRIVATE src)
    target_link_libraries(TankVisualSettingsJsonTests PRIVATE nlohmann_json::nlohmann_json)
    if(MSVC)
        target_compile_options(TankVisualSettingsJsonTests PRIVATE /W4 /permissive-)
    endif()
    add_test(
        NAME TankRendering.TankVisualSettingsJson
        COMMAND TankVisualSettingsJsonTests
    )

    add_executable(RendererCpuTimingTests tests/RendererCpuTimingTests.cpp)
    target_include_directories(RendererCpuTimingTests PRIVATE "${TANK_RENDERER_SOURCE_DIR}")
    add_test(NAME TankApp.RendererCpuTiming COMMAND RendererCpuTimingTests)

    add_executable(PerformanceReportTests tests/PerformanceReportTests.cpp)
    target_include_directories(PerformanceReportTests PRIVATE src "${TANK_RENDERER_SOURCE_DIR}")
    target_link_libraries(PerformanceReportTests PRIVATE TankDiagnostics)
    add_test(NAME TankApp.PerformanceReport COMMAND PerformanceReportTests)

    add_executable(PerformanceMeterTests tests/PerformanceMeterTests.cpp)
    target_include_directories(PerformanceMeterTests PRIVATE src "${TANK_RENDERER_SOURCE_DIR}")
    add_test(NAME TankApp.PerformanceMeter COMMAND PerformanceMeterTests)

    add_executable(GameViewportTests tests/GameViewportTests.cpp)
    target_include_directories(GameViewportTests PRIVATE src "${TANK_RENDERER_SOURCE_DIR}")
    target_link_libraries(GameViewportTests PRIVATE nlohmann_json::nlohmann_json)
    add_test(NAME TankApp.GameViewport COMMAND GameViewportTests)

    add_executable(CameraSettingsJsonTests
        src/Rendering/CameraSettingsJson.cpp
        tests/CameraSettingsJsonTests.cpp
    )
    target_include_directories(CameraSettingsJsonTests PRIVATE src)
    target_link_libraries(CameraSettingsJsonTests PRIVATE nlohmann_json::nlohmann_json)
    if(MSVC)
        target_compile_options(CameraSettingsJsonTests PRIVATE /W4 /permissive-)
    endif()
    add_test(
        NAME TankRendering.CameraSettingsJson
        COMMAND CameraSettingsJsonTests
    )

    add_executable(CameraControlTests
        src/App/CameraController.cpp
        src/App/CameraSettingsStore.cpp
        src/Rendering/CameraSettingsJson.cpp
        tests/CameraControlTests.cpp
    )
    target_include_directories(CameraControlTests PRIVATE src)
    target_compile_definitions(CameraControlTests PRIVATE
        TANK_SOURCE_CONFIG_DIR="${CMAKE_CURRENT_SOURCE_DIR}/Config"
    )
    target_precompile_headers(CameraControlTests PRIVATE src/stdafx.h)
    target_link_libraries(CameraControlTests
        PRIVATE
            TankPhysicsCore
            RtPbrSurvey::SceneRenderer
            nlohmann_json::nlohmann_json
    )
    if(MSVC)
        target_compile_options(CameraControlTests PRIVATE /W4 /permissive)
    endif()
    add_test(
        NAME TankApp.CameraControl
        COMMAND CameraControlTests
    )

    add_executable(TankModelAssetTests
        tests/TankModelAssetTests.cpp
    )
    target_link_libraries(TankModelAssetTests
        PRIVATE
            RtPbrSurvey::SceneRenderer
    )
    if(MSVC)
        target_compile_options(TankModelAssetTests PRIVATE /W4 /permissive-)
    endif()
    add_test(
        NAME TankRendering.ModelAsset
        COMMAND TankModelAssetTests
            "${CMAKE_CURRENT_SOURCE_DIR}/Assets/TankModels/TankModel-2026-08-27-v001.glb"
    )

    add_executable(TestObstacleLayoutTests
        tests/TestObstacleLayoutTests.cpp
    )
    target_link_libraries(TestObstacleLayoutTests
        PRIVATE
            TankPhysicsCore
    )
    if(MSVC)
        target_compile_options(TestObstacleLayoutTests PRIVATE /W4 /permissive-)
    endif()

    add_test(
        NAME TankPhysics.TestObstacleLayout
        COMMAND TestObstacleLayoutTests
    )

    add_executable(TankInputMapperTests
        tests/TankInputMapperTests.cpp
    )
    target_link_libraries(TankInputMapperTests
        PRIVATE
            TankInputCore
    )
    if(MSVC)
        target_compile_options(TankInputMapperTests PRIVATE /W4 /permissive-)
    endif()

    add_test(
        NAME TankInput.Mapper
        COMMAND TankInputMapperTests
    )

    add_executable(TrackedVehicleTests
        tests/TrackedVehicleTests.cpp
    )
    target_link_libraries(TrackedVehicleTests
        PRIVATE
            TankPhysicsCore
    )
    if(MSVC)
        target_compile_options(TrackedVehicleTests PRIVATE /W4 /permissive-)
    endif()

    add_executable(TrackedVehicleForwardTests
        tests/TrackedVehicleForwardTests.cpp
    )
    target_link_libraries(TrackedVehicleForwardTests
        PRIVATE
            TankPhysicsCore
    )
    if(MSVC)
        target_compile_options(TrackedVehicleForwardTests PRIVATE /W4 /permissive-)
    endif()

    add_executable(TrackedVehiclePowerTests
        tests/TrackedVehiclePowerTests.cpp
    )
    target_link_libraries(TrackedVehiclePowerTests PRIVATE TankPhysicsCore)
    if(MSVC)
        target_compile_options(TrackedVehiclePowerTests PRIVATE /W4 /permissive-)
    endif()

    add_executable(TrackedVehicleCoastingTests
        tests/TrackedVehicleCoastingTests.cpp
    )
    target_link_libraries(TrackedVehicleCoastingTests
        PRIVATE
            TankPhysicsCore
    )
    if(MSVC)
        target_compile_options(TrackedVehicleCoastingTests PRIVATE /W4 /permissive-)
    endif()

    add_executable(MobilityObservationCharacterizationTests
        tests/MobilityObservationCharacterizationTests.cpp
    )
    target_link_libraries(MobilityObservationCharacterizationTests
        PRIVATE
            TankPhysicsCore
    )
    if(MSVC)
        target_compile_options(MobilityObservationCharacterizationTests PRIVATE /W4 /permissive-)
    endif()

    add_executable(TrackedVehicleSteeringTests
        tests/TrackedVehicleSteeringTests.cpp
    )
    target_link_libraries(TrackedVehicleSteeringTests
        PRIVATE
            TankPhysicsCore
    )
    if(MSVC)
        target_compile_options(TrackedVehicleSteeringTests PRIVATE /W4 /permissive-)
    endif()

    add_executable(TrackedVehiclePivotTests
        tests/TrackedVehiclePivotTests.cpp
    )
    target_link_libraries(TrackedVehiclePivotTests
        PRIVATE
            TankPhysicsCore
    )
    if(MSVC)
        target_compile_options(TrackedVehiclePivotTests PRIVATE /W4 /permissive-)
    endif()

    add_executable(TrackedVehicleStationaryTurnTests
        tests/TrackedVehicleStationaryTurnTests.cpp
    )
    target_link_libraries(TrackedVehicleStationaryTurnTests
        PRIVATE
            TankPhysicsCore
    )
    if(MSVC)
        target_compile_options(TrackedVehicleStationaryTurnTests PRIVATE /W4 /permissive-)
    endif()

    add_executable(TrackedVehicleInvertedTests
        tests/TrackedVehicleInvertedTests.cpp
    )
    target_link_libraries(TrackedVehicleInvertedTests
        PRIVATE
            TankPhysicsCore
    )
    if(MSVC)
        target_compile_options(TrackedVehicleInvertedTests PRIVATE /W4 /permissive-)
    endif()

    add_executable(TrackedVehicleRollTests
        tests/TrackedVehicleRollTests.cpp
    )
    target_link_libraries(TrackedVehicleRollTests
        PRIVATE
            TankPhysicsCore
    )
    if(MSVC)
        target_compile_options(TrackedVehicleRollTests PRIVATE /W4 /permissive-)
    endif()

    add_executable(TrackedVehicleRollSpeedTests tests/TrackedVehicleRollSpeedTests.cpp
        src/App/RollingSpeedOptimizationSession.cpp)
    target_link_libraries(TrackedVehicleRollSpeedTests PRIVATE TankPhysicsCore nlohmann_json::nlohmann_json)
    target_compile_definitions(TrackedVehicleRollSpeedTests PRIVATE ROLL_SPEED_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")

    add_test(NAME TankPhysics.RollingSpeedOptimization COMMAND TrackedVehicleRollSpeedTests)
    set_tests_properties(TankPhysics.RollingSpeedOptimization PROPERTIES TIMEOUT 180)

    add_executable(TrackedVehicleRollGifTrace
        tests/TrackedVehicleRollGifTrace.cpp
    )
    target_link_libraries(TrackedVehicleRollGifTrace
        PRIVATE
            TankPhysicsCore
    )
    if(MSVC)
        target_compile_options(TrackedVehicleRollGifTrace PRIVATE /W4 /permissive-)
    endif()

    add_executable(TrackedVehicleRideHeightTests
        tests/TrackedVehicleRideHeightTests.cpp
    )
    target_link_libraries(TrackedVehicleRideHeightTests
        PRIVATE
            TankPhysicsCore
    )
    if(MSVC)
        target_compile_options(TrackedVehicleRideHeightTests PRIVATE /W4 /permissive-)
    endif()

    add_executable(TrackedVehicleRecoilTests
        tests/TrackedVehicleRecoilTests.cpp
    )
    target_link_libraries(TrackedVehicleRecoilTests PRIVATE TankPhysicsCore)
    if(MSVC)
        target_compile_options(TrackedVehicleRecoilTests PRIVATE /W4 /permissive-)
    endif()

    add_executable(AssaultWeaponTests tests/AssaultWeaponTests.cpp)
    add_executable(AssaultDestructibleTests tests/AssaultDestructibleTests.cpp)
    add_executable(AssaultProjectileTests tests/AssaultProjectileTests.cpp)
    add_executable(AssaultAimAssistTests tests/AssaultAimAssistTests.cpp)
    target_link_libraries(AssaultAimAssistTests PRIVATE TankPhysicsCore)
    add_test(NAME TankPhysics.AssaultAimAssist COMMAND AssaultAimAssistTests)
    add_executable(EnemyTankVisualTests
        tests/EnemyTankVisualTests.cpp
        src/Rendering/TrackedVehicleScenePresenter.cpp
        src/Rendering/PhysicsDebugOverlay.cpp)
    target_include_directories(EnemyTankVisualTests PRIVATE src)
    target_link_libraries(EnemyTankVisualTests PRIVATE TankPhysicsCore RtPbrSurvey::SceneRenderer)
    add_test(NAME TankRendering.EnemyTankVisual COMMAND EnemyTankVisualTests)
    add_executable(ImpactMarkTests tests/ImpactMarkTests.cpp)
    target_link_libraries(ImpactMarkTests PRIVATE TankPhysicsCore RtPbrSurvey::SceneRenderer)
    if(MSVC)
        target_compile_options(ImpactMarkTests PRIVATE /W4 /permissive-)
    endif()
    target_link_libraries(AssaultProjectileTests PRIVATE TankPhysicsCore)
    if(MSVC)
        target_compile_options(AssaultProjectileTests PRIVATE /W4 /permissive-)
    endif()
    target_link_libraries(AssaultDestructibleTests PRIVATE TankPhysicsCore)
    if(MSVC)
        target_compile_options(AssaultDestructibleTests PRIVATE /W4 /permissive-)
    endif()
    target_link_libraries(AssaultWeaponTests PRIVATE TankPhysicsCore)
    if(MSVC)
        target_compile_options(AssaultWeaponTests PRIVATE /W4 /permissive-)
    endif()

    add_test(
        NAME TankPhysics.TrackedVehicleNeutral
        COMMAND TrackedVehicleTests
    )

    add_test(
        NAME TankPhysics.TrackedVehicleForward
        COMMAND TrackedVehicleForwardTests
    )

    add_test(
        NAME TankPhysics.TrackedVehiclePower
        COMMAND TrackedVehiclePowerTests
    )

    add_test(
        NAME TankPhysics.TrackedVehicleCoasting
        COMMAND TrackedVehicleCoastingTests
    )

    add_test(
        NAME TankPhysics.MobilityObservationCharacterization
        COMMAND MobilityObservationCharacterizationTests
    )

    add_test(
        NAME TankPhysics.TrackedVehicleSteering
        COMMAND TrackedVehicleSteeringTests
    )

    add_test(
        NAME TankPhysics.TrackedVehiclePivot
        COMMAND TrackedVehiclePivotTests
    )

    add_test(
        NAME TankPhysics.TrackedVehicleStationaryTurn
        COMMAND TrackedVehicleStationaryTurnTests
    )

    add_test(
        NAME TankPhysics.TrackedVehicleInverted
        COMMAND TrackedVehicleInvertedTests
    )

    add_test(
        NAME TankPhysics.TrackedVehicleRoll
        COMMAND TrackedVehicleRollTests
    )

    add_test(
        NAME TankPhysics.TrackedVehicleRollGifTrace
        COMMAND TrackedVehicleRollGifTrace
    )

    add_test(
        NAME TankPhysics.TrackedVehicleRideHeight
        COMMAND TrackedVehicleRideHeightTests
    )

    add_test(
        NAME TankPhysics.TrackedVehicleRecoil
        COMMAND TrackedVehicleRecoilTests
    )

    add_test(NAME TankPhysics.AssaultWeapon COMMAND AssaultWeaponTests)
    add_test(NAME TankPhysics.AssaultDestructible COMMAND AssaultDestructibleTests)
    add_test(NAME TankPhysics.AssaultProjectile COMMAND AssaultProjectileTests)
    add_test(NAME TankRendering.ImpactMark COMMAND ImpactMarkTests)

    add_executable(TrackedVehicleFrictionTests
        tests/TrackedVehicleFrictionTests.cpp
    )
    target_link_libraries(TrackedVehicleFrictionTests PRIVATE TankPhysicsCore)
    if(MSVC)
        target_compile_options(TrackedVehicleFrictionTests PRIVATE /W4 /permissive-)
    endif()
    add_test(
        NAME TankPhysics.TrackedVehicleFriction
        COMMAND TrackedVehicleFrictionTests
    )

    add_executable(TrackedVehicleRampTests
        tests/TrackedVehicleRampTests.cpp
    )
    target_link_libraries(TrackedVehicleRampTests PRIVATE TankPhysicsCore)
    if(MSVC)
        target_compile_options(TrackedVehicleRampTests PRIVATE /W4 /permissive-)
    endif()
    add_test(
        NAME TankPhysics.TrackedVehicleRamp
        COMMAND TrackedVehicleRampTests
    )

    add_executable(TrackedVehicleStepTests
        tests/TrackedVehicleStepTests.cpp
    )
    target_link_libraries(TrackedVehicleStepTests PRIVATE TankPhysicsCore)
    if(MSVC)
        target_compile_options(TrackedVehicleStepTests PRIVATE /W4 /permissive-)
    endif()
    add_test(
        NAME TankPhysics.TrackedVehicleStep
        COMMAND TrackedVehicleStepTests
    )
endif()

if(BUILD_TESTING)
    foreach(combat_test IN ITEMS EnemyMovementMap NavigationGrid EnemyGroupCommand EnemyGroupBehavior EnemyGroupIntegration CombatSettings PlayerCombatState FixedTurret EnemyAttackType EnemyEditorJson EnemyCombat MortarEnemy EnemySpecialProjectile EnemyMapIntegration)
        add_executable(${combat_test}Tests tests/${combat_test}Tests.cpp)
        target_link_libraries(${combat_test}Tests PRIVATE TankPhysicsCore)
        if(MSVC)
            target_compile_options(${combat_test}Tests PRIVATE /W4 /permissive-)
        endif()
        add_test(NAME TankPhysics.${combat_test} COMMAND ${combat_test}Tests)
    endforeach()
    target_link_libraries(NavigationGridTests PRIVATE nlohmann_json::nlohmann_json)
endif()
