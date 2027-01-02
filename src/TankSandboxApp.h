#pragma once

#include "Platform/IApplication.h"
#include "Platform/CommandLineOptions.h"
#include "Platform/WindowInfo.h"

#include <d3d12.h>
#include <dxgi1_6.h>
#include <d3d12sdklayers.h>

#include "App/BoxDropMode.h"
#ifdef TANK_ENABLE_FLUID
#include "App/WaterTestMode.h"
#endif
#include "App/MapEditorMode.h"
#include "App/CameraController.h"
#include "App/GameViewport.h"
#include "App/PerformanceMeter.h"
#include "App/CameraSettingsStore.h"
#include "App/UiLayoutSettingsStore.h"
#include "App/UndoHistory.h"
#include "App/TankSettingsStore.h"
#include "App/TankVisualSettingsStore.h"
#include "App/TrackedVehicleMode.h"
#include "Engine/Rhi/Dx12/GraphicsDevice.h"
#include "Camera/DebugCameraController.h"
#include "Runtime/SceneRenderer.h"
#include "Runtime/SceneRendererDebugUi.h"
#include "Runtime/SceneRendererSettings.h"
#include "Runtime/CaptureSessionUi.h"
#include "Rendering/CameraSettings.h"
#include "Rendering/MapEditorScenePresenter.h"
#include "Ui/ImGuiSystem.h"
#include "Ui/CameraPanel.h"
#include "Ui/OutputPanel.h"
#include "Ui/RendererSettingsPanel.h"
#include "Ui/TrackedVehiclePanel.h"
#include "Physics/PhysicsEnvironmentSettings.h"
#include "Physics/MapDefinition.h"
#include "Physics/MapDefinitionJson.h"
#include "Map/MapManifest.h"
#include "Rendering/TankVisualSettings.h"
#include "Platform/Windows/WindowsGamepad.h"
#include "Scene/SceneBuilder.h"

#include <array>
#include <chrono>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

class TankSandboxApp : public Platform::IApplication
{
public:
    TankSandboxApp(UINT width, UINT height, std::wstring name);

    void ParseCommandLineArgs(WCHAR* argv[], int argc) override;

    void OnInit() override;
    void OnDestroy() override;
    bool OnCloseRequested() override;
    void OnKeyDown(UINT8 key) override;
    void OnKeyUp(UINT8 key) override;
    void OnMouseDown(UINT8 button, int x, int y) override;
    void OnMouseUp(UINT8 button, int x, int y) override;
    void OnMouseMove(int x, int y) override;
    void OnMouseWheel(int wheelDelta) override;
    void OnWindowSizeChanged(UINT width, UINT height) override;
    void OnIdle() override;

    UINT GetWidth() const override { return m_windowInfo.width; }
    UINT GetHeight() const override { return m_windowInfo.height; }
    const WCHAR* GetTitle() const override { return m_windowInfo.title.c_str(); }

private:
    enum class AppMode
    {
        TopMenu,
        PhysicsBoxDrop,
#ifdef TANK_ENABLE_FLUID
        WaterTest,
#endif
        PhysicsTrackedVehicle,
        MapEditor,
    };

    void InitializeImGui();
    void UpdateUiFrame();
    void DrawGameViewportControls();
    void PrepareGameViewport();
    bool GameViewportContains(int x, int y) const;
    Tank::App::GameViewportSettings m_gameViewport;
    std::string m_gameViewportStatus;
    void DrawToolUi();
    void RequestScreenshot();
    void RequestScreenshot(const std::filesystem::path& path);
    void UpdateScreenshotResult();
    void DrawCaptureSessionUi();
    void StartCommandLineCapture();
    void UpdateCaptureSession();
    void ToggleCaptureSessionShortcut();
    void DrawCaptureRoiOverlay();
    void CaptureRollTestFrame();
    bool SaveRendererSettings();
    bool LoadRendererSettings();
    void ResetRendererSettings();
    bool SaveCameraSettings();
    bool LoadCameraSettings();
    Tank::App::UiLayoutSettings CaptureUiLayoutSettings();
    void ApplyUiLayoutSettings(const Tank::App::UiLayoutSettings& settings);
    void LoadUiLayoutSettings();
    void SaveUiLayoutSettings();
    void PersistUiLayoutSettingsIfChanged();
    void DrawTopMenuUi();
    void DumpPerformanceReport(const Tank::App::PerformanceSummary& summary);
    void ReloadCustomMaps();
    bool LoadAutoMap();
    void EnterTrackedVehicleMode();
    void EnterBoxDropMode();
#ifdef TANK_ENABLE_FLUID
    void EnterWaterTest();
#endif
    void ActivateOrbitCamera(Engine::Scene& scene, const DirectX::XMFLOAT3& pivot);
    void ApplyActiveCameraScene();
    Engine::CameraState* ActiveCamera();
    Engine::Scene* ActiveScene();
    bool EnsureDebugCameraForMouse();
    bool HasInputFocus() const;
    void ClearVehicleInputState();
    void FlushD3d12DebugLog();
    void LogFps(float cpuFrameTimeMs);
    void FinishFrameBenchmark();

    static constexpr DXGI_FORMAT kSwapChainFormat = DXGI_FORMAT_R10G10B10A2_UNORM;
    static constexpr UINT kImGuiDescriptorCount = 100;

    Platform::WindowInfo m_windowInfo;
    Platform::CommandLineOptions m_commandLineOptions;
    GraphicsDevice m_graphicsDevice;
    ComPtr<ID3D12DescriptorHeap> m_imguiHeap;
    Engine::ImGuiSystem m_imguiSystem;
    RtPbrSurvey::SceneRenderer m_sceneRenderer;
    RtPbrSurvey::DebugCameraController m_debugCameraController;
    // The UI frame continues while hidden so application shortcuts and
    // renderer frame state remain active.
    bool m_toolUiVisible = true;
    bool m_toolUiToggleChordHeld = false;
    AppMode m_appMode = AppMode::TopMenu;
    Tank::Physics::MapId m_selectedMap =
        Tank::Physics::MapId::ObstacleField;
    struct CustomMapEntry
    {
        std::string fileName;
        Tank::Physics::MapDocument document;
    };
    std::vector<CustomMapEntry> m_customMaps;
    std::optional<size_t> m_selectedCustomMap;
    struct ManifestMapEntry
    {
        std::filesystem::path folder;
        Tank::Map::Manifest document;
    };
    std::vector<ManifestMapEntry> m_manifestMaps;
    std::optional<size_t> m_selectedManifestMap;
    std::string m_customMapStatus;

    // Mode state
    BoxDropMode m_boxDropMode;
#ifdef TANK_ENABLE_FLUID
    Tank::App::WaterTestMode m_waterTestMode;
    int m_waterDepthPreset = 2;
    bool m_waterAutoPlay = false;
    bool m_waterValidate = false;
    bool m_stageWaterCrossing = false;
    bool m_stageWaterProfile = false;
    bool m_stageWaterProfileDry = false;
    enum class WideWaterDemo { None, River, Pond, Hybrid };
    WideWaterDemo m_wideWaterDemo = WideWaterDemo::None;
    std::string m_requestedWideWater;
    bool m_wideWavesEnabled = true;
    bool m_widePicInlet = false;
    float m_widePicBaseFlowZ = 0.0f;
    bool m_adaptivePic = false;
    bool m_widePicOutlet = false;
    bool m_outletWaveSent = false;
    bool m_outletWaveReached = false;
    float m_wideLastContact = -1.0f;
    bool m_widePassedPicBounds = false;
    std::optional<Engine::WideWaterSurface> m_wideSurface;
    std::vector<Tank::Map::RiverSample> m_wideRiverSamples;
    std::array<float, 2> m_wideWaveStart{};
    void UpdateWideWater();
    bool m_stageFoam = true;
    struct WaterPressureDisplay
    {
        bool enabled = false;
        int layer = -1;
        bool operator==(const WaterPressureDisplay&) const = default;
    };
    WaterPressureDisplay m_waterPressureDisplay;
    struct WaterBedDisplay
    {
        int mode = 0;
        bool bounds = false;
        bool operator==(const WaterBedDisplay&) const = default;
    };
    WaterBedDisplay m_waterBedDisplay;
    bool m_waterBoundaryVelocity = false;
    bool m_waterPressureReaction = false;
    bool m_stageSplash = true;
    int m_stageWaterProfileStep = 0;
    UINT64 m_stageWaterRendererFrame = 0;
    Microsoft::WRL::ComPtr<IDXGIAdapter3> m_stageWaterProfileAdapter;
    Tank::App::WaterTestMode::Run m_waterRun = Tank::App::WaterTestMode::Run::Straight;
#endif
    MapEditorMode m_mapEditorMode;
    Tank::Rendering::MapEditorScenePresenter m_mapEditorScenePresenter;
    TrackedVehicleMode m_trackedVehicleMode;
    bool m_initialRollingProfileApplied = false;
    bool m_initialMortarProfileApplied = false;

    // Platform input (owned here to avoid mixing platform input with physics mode)
    Tank::Platform::Windows::WindowsGamepad m_gamepad;
    bool m_moveForward = false;
    bool m_moveBackward = false;
    bool m_turnLeft = false;
    bool m_turnRight = false;
    bool m_pivotTurnLeft = false;
    bool m_pivotTurnRight = false;
    bool m_rollLeft = false;
    bool m_rollRight = false;
    bool m_brake = false;
    bool m_assaultFire = false;
    bool m_mortar = false;
    bool m_debugAssaultFire = false;
    bool m_stepForwardShortcutHeld = false;
    // Camera
    Tank::App::CameraController m_cameraController;

    // UI panel contexts
    Ui::OutputPanel m_outputPanel;
    Ui::CameraPanelContext m_cameraPanelCtx;
    Ui::RendererSettingsPanelContext m_rendererPanelCtx;
    Ui::TrackedVehiclePanelContext m_trackedVehiclePanelCtx;
    Tank::App::PerformanceHistory m_performanceHistory;
    Tank::App::PerformanceClock::time_point m_previousFrameStart = {};
    int m_performanceMode = -1;
    float m_peakCpuFrameTimeMs = 0.0f;
    static constexpr size_t kFrameTimingSampleCount = 300;
    std::array<float, kFrameTimingSampleCount> m_cpuFrameTimeSamples = {};
    size_t m_cpuFrameTimeSampleIndex = 0;
    size_t m_cpuFrameTimeSamplesRecorded = 0;
    float m_averageCpuFrameTimeMs = 0.0f;
    float m_p95CpuFrameTimeMs = 0.0f;
    float m_p99CpuFrameTimeMs = 0.0f;
    UINT64 m_benchmarkWarmupFrames = 120;
    UINT64 m_benchmarkMeasureFrames = 0;
    UINT64 m_benchmarkElapsedFrames = 0;
    std::filesystem::path m_benchmarkOutputPath;
    std::vector<float> m_benchmarkCpuFrameTimes;
    bool m_benchmarkTrackShoesOff = false;
    bool m_benchmarkTrackShoesOn = false;
    bool m_benchmarkShadowsOff = false;
    bool m_benchmarkShadowsOn = false;
    bool m_benchmarkReflectionsOff = false;
    bool m_benchmarkReflectionsOn = false;

    // Renderer state
    bool m_cameraWindowVisible = true;
    bool m_performanceMeterVisible = true;
    Tank::App::UndoHistory m_topMenuUiHistory;
    bool m_renderSettingsWindowVisible = true;
    Tank::App::UiLayoutSettings m_lastSavedUiLayoutSettings;
    RtPbrSurvey::SceneRendererSettings m_defaultRendererSettings;
    RtPbrSurvey::EnvironmentMappingUiState m_environmentMappingUi;
    std::string m_rendererSettingsStatus;
    std::string m_screenshotStatus;
    RtPbrSurvey::CaptureSessionUiState m_captureUi;
    std::chrono::steady_clock::time_point m_captureClockStart = std::chrono::steady_clock::now();
    double m_captureSimulationSeconds = 0.0;
    std::uint64_t m_captureRenderFrame = 0;
    bool m_captureCliRunning = false;
    bool m_captureWasActive = false;
    bool m_captureClosePending = false;
    std::optional<RtPbrSurvey::CaptureSessionConfig> m_cliCaptureConfig;
    std::size_t m_legacyScreenshotsPending = 0;

    // Auto scene entry and screenshot for CLI.
    std::optional<AppMode> m_autoSceneMode;
    std::optional<std::filesystem::path> m_autoMapPath;
    std::optional<std::string> m_autoMapName;
    UINT64 m_autoCaptureFrameCount = 0;
    UINT64 m_autoFramesElapsed = 0;
    bool m_quitAfterCapture = false;
    bool m_windowCloseApproved = false;

    // Deterministic rendered rolling capture for GIF generation.
    bool m_rollCaptureEnabled = false;
    bool m_rollCaptureInitialized = false;
    float m_rollCaptureSign = 1.0f;
    UINT64 m_rollCaptureRollCount = 1;
    UINT64 m_rollCaptureIssuedRollCount = 0;
    bool m_rollCaptureReturnAtDecisionAngle = false;
    bool m_rollCaptureReturnIssued = false;
    UINT64 m_rollCaptureWarmupFrames = 180;
    UINT64 m_rollCaptureFrameCount = 90;
    UINT64 m_rollCaptureIntervalFrames = 2;
    UINT64 m_rollCaptureSimulationFrames = 0;
    UINT64 m_rollCaptureRequestedFrames = 0;
    UINT64 m_rollCaptureCompletedFrames = 0;
    std::filesystem::path m_rollCaptureDirectory;

    // Debug logging to file (-LogToFile).
    ComPtr<ID3D12InfoQueue> m_d3d12InfoQueue;
    FILE* m_logFile = nullptr;
    UINT64 m_fpsLogFrameCounter = 0;
};
