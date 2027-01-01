#pragma once

#include "Input/GamepadState.h"
#include "Input/InputDeviceProfiles.h"
#include "Input/TankInputMapper.h"
#include "Physics/PhysicsEnvironmentSettings.h"
#include "Physics/TankTypes.h"
#include "Physics/EnemyAttackType.h"
#include "Rendering/TankVisualSettings.h"

#include <functional>
#include <string>

namespace Tank::Physics
{
    struct TrackedDriverInput;
    struct TrackedVehicleTestState;
}

namespace Tank::App { class RollingSpeedOptimizationSession; }
namespace Tank::App { class TankSettingsUndo; }

namespace Ui
{
    struct TrackedVehiclePanelContext
    {
        bool* showContactLoads = nullptr;
        Tank::App::RollingSpeedOptimizationSession* rollingOptimizer = nullptr;
        Tank::App::TankSettingsUndo* settingsUndo = nullptr;
        const Tank::Physics::TrackedVehicleTestState* state = nullptr;
        const Tank::Physics::TrackedDriverInput* driverInput = nullptr;
        Tank::Input::GamepadState gamepadState = {};
        bool gamepadAvailable = false;
        float cpuFrameTimeMs = 0.0f;
        float peakCpuFrameTimeMs = 0.0f;
        float averageCpuFrameTimeMs = 0.0f;
        float p95CpuFrameTimeMs = 0.0f;
        float p99CpuFrameTimeMs = 0.0f;
        float physicsStepTimeMs = 0.0f;
        float physicsStepPeakTimeMs = 0.0f;
        float sceneUpdateTimeMs = 0.0f;
        float sceneUpdatePeakTimeMs = 0.0f;
        const std::string* activeMapName = nullptr;
        float analogLeftTrack = 0.0f;
        float analogRightTrack = 0.0f;
        float analogRoll = 0.0f;
        float leftLeverX = 0.0f;
        float rightLeverX = 0.0f;
        bool analogTracksConnected = false;
        bool analogTracksArmed = false;

        bool* physicsDebugOverlay = nullptr;
        bool* cameraWindowVisible = nullptr;
        bool* performanceMeterVisible = nullptr;
        bool* telemetryWindowVisible = nullptr;
        bool* rollingParametersWindowVisible = nullptr;
        bool* mortarParametersWindowVisible = nullptr;
        bool* gamepadInputWindowVisible = nullptr;
        bool* renderSettingsWindowVisible = nullptr;
        bool* outputWindowVisible = nullptr;
        bool* mapHitMeshOverlay = nullptr;
        bool* mapVisualMeshes = nullptr;
        bool* mapMarkersVisible = nullptr;
        bool manifestMapActive = false;
        bool manifestMapMissingVisuals = false;
        bool manifestMapHasClearAreas = false;
        bool mapCleared = false;
        const std::string* clearedAreaName = nullptr;
        bool* trackShoeDisplay = nullptr;
        bool* showTrackProxies = nullptr;
        bool* showDummyModel = nullptr;
        bool* showDummyWheels = nullptr;
        bool* showGltfBody = nullptr;
        bool* showGltfCannon = nullptr;
        bool* showGltfSide = nullptr;
        const std::string* tankModelLoadStatus = nullptr;
        bool* trackedVehiclePaused = nullptr;
        bool* trackedVehicleSingleStep = nullptr;
        bool* rollingCheatWindowVisible = nullptr;
        bool* rollingCheatWindowJapanese = nullptr;
        float* rollingCheatFontScale = nullptr;
        int* tankSettingsSlot = nullptr;
        int* rollingProfileSlot = nullptr;
        int* mortarProfileSlot = nullptr;
        bool* rollingProfileAutoLoadAndReset = nullptr;
        bool* mortarProfileAutoLoadAndReset = nullptr;
        bool* tankSettingsAutoLoad = nullptr;
        bool* tankVisualSettingsAutoLoad = nullptr;
        bool* tankVisualMaterialApplyPending = nullptr;
        std::string* tankSettingsStatus = nullptr;
        std::string* rollingProfileStatus = nullptr;
        std::string* mortarProfileStatus = nullptr;
        const std::string* inputMappingStatus = nullptr;
        std::string* tankVisualSettingsStatus = nullptr;
        std::string* envSettingsStatus = nullptr;
        std::string* tankModelExportPath = nullptr;
        std::string* tankModelExportStatus = nullptr;
        bool* tankModelExportBinary = nullptr;

        Tank::Physics::EnemyEditorSettings* enemyEditor = nullptr;
        std::string* enemyEditorJsonPath = nullptr;
        Tank::Physics::TankSettings* tankSettings = nullptr;
        Tank::Input::TankInputMappingSettings* inputMappingSettings = nullptr;
        Tank::Input::InputDeviceProfile* inputDeviceProfile = nullptr;
        Tank::Input::InputDeviceProfiles* inputDeviceProfiles = nullptr;
        std::function<Tank::Input::InputDeviceProfile*()> resolveInputDeviceProfile;
        std::function<void(const Tank::Input::InputDeviceProfiles&)> restoreInputDeviceProfiles;
        const Tank::Physics::TankSettings* appliedTankSettings = nullptr;
        Tank::Physics::PhysicsEnvironmentSettings* envSettings = nullptr;
        const Tank::Physics::PhysicsEnvironmentSettings* appliedEnvSettings = nullptr;
        Tank::Rendering::TankVisualSettings* visualSettings = nullptr;

        std::function<void()> updateScene;
        std::function<void()> enterTrackedVehicleMode;
        std::function<void()> resetTrackedVehicle;
        std::function<void()> fireRecoil;
        std::function<void()> fireAssault;
        std::function<void()> continueGame;
        std::function<void()> applyMaterials;
        std::function<void()> saveTankSettings;
        std::function<void()> saveRollingProfile;
        std::function<void()> saveMortarProfile;
        std::function<void()> saveInputMappingSettings;
        std::function<void()> loadInputMappingSettings;
        std::function<void()> loadTankSettings;
        std::function<void()> loadRollingProfile;
        std::function<void()> loadAndApplyRollingProfile;
        std::function<void()> loadMortarProfile;
        std::function<void()> loadAndApplyMortarProfile;
        std::function<void()> saveTankVisualSettings;
        std::function<void()> loadTankVisualSettings;
        std::function<void()> saveEnvSettings;
        std::function<void()> loadEnvSettings;
        std::function<void()> exportTankModel;
        std::function<void()> resetFrameTimingPeaks;
    };

    void DrawTrackedVehiclePanel(TrackedVehiclePanelContext& ctx);
}
