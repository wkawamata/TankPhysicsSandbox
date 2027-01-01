#include "TankSandboxApp.h"
#include "App/EditorCameraViews.h"
#include "Platform/Windows/DebugLogSink.h"
#include "Input/TankInputMapper.h"
#include "Map/MapManifest.h"
#include "Map/MapCatalog.h"
#include "Ui/MapListUi.h"
#include "Platform/Win32Application.h"
#include "Scene/SceneBuilder.h"
#include "imgui.h"
#include "imgui_internal.h"
#include <third_party/ImGuizmo/ImGuizmo.h>
#include "imgui_impl_dx12.h"

#include <Camera/DebugCameraController.h>
#include <Engine/Rhi/Dx12/GraphicsDevice.h>
#include <Engine/RtPbrSurveyEngine.h>
#include <GltfLoader.h>
#include <Platform/CommandLineOptions.h>
#include <Platform/WindowInfo.h>
#include <Runtime/SceneRendererDebugUi.h>
#include <Runtime/SceneRendererSettings.h>
#include <Scene/Scene.h>
#include <Shared/Error.h>
#include <Shared/Screenshot.h>
#include <ImGuiWidgets.h>

#include <DirectXMath.h>
#include <DirectXMathConvert.inl>
#include <DirectXMathMatrix.inl>
#include <DirectXMathVector.inl>
#include <Windows.h>
#include <combaseapi.h>
#include <corecrt.h>
#include <d3d12.h>
#include <d3d12sdklayers.h>
#include <fcntl.h>
#include <io.h>
#include <libloaderapi.h>
#include <minwinbase.h>
#include <share.h>
#include <sys/stat.h>
#include <sysinfoapi.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <tuple>
#include "App/GameViewportJson.h"
#include "App/PerformanceReport.h"
#include "Ui/PerformancePanel.h"
#include "App/UiVisibilityUndo.h"
#include <ios>
#include <iterator>
#include <limits>
#include <optional>
#include <string>
#include <stdexcept>
#include <system_error>
#include <vector>

#include "Physics/TankTypes.h"
#include "Physics/TestObstacleLayout.h"
#include "Rendering/CameraSettings.h"
#include "Input/GamepadState.h"

using namespace DirectX;

namespace
{
    constexpr const char* kRendererSettingsPath = "Config/renderer_debug.json";
    constexpr const wchar_t* kTankModelAssetPath =
        L"Assets/TankModels/TankModel-2026-08-27-v001.glb";

    std::filesystem::path ResolveRuntimePath(const std::filesystem::path& relativePath)
    {
        std::array<wchar_t, 32768> executablePath = {};
        const DWORD length = GetModuleFileNameW(
            nullptr,
            executablePath.data(),
            static_cast<DWORD>(executablePath.size()));
        if (length == 0 || length >= executablePath.size())
        {
            return relativePath;
        }
        return std::filesystem::path(executablePath.data()).parent_path() /
            relativePath;
    }

    std::filesystem::path ResolveMapAssetsDirectory()
    {
        const std::filesystem::path sourceAssetsDirectory =
            TANK_SOURCE_ASSETS_MAP_DIR;
        std::error_code errorCode;
        if (std::filesystem::exists(sourceAssetsDirectory, errorCode))
        {
            return sourceAssetsDirectory;
        }
        return ResolveRuntimePath("Assets/Map");
    }

    bool LoadMapDocument(
        const std::filesystem::path& path,
        Tank::Physics::MapDocument& document,
        std::string& error)
    {
        std::ifstream input(path, std::ios::binary);
        if (!input)
        {
            error = "cannot open " + path.string();
            return false;
        }
        const std::istreambuf_iterator<char> begin(input);
        const std::istreambuf_iterator<char> end;
        const std::string json(begin, end);
        if (!Tank::Physics::DeserializeMapDocument(json, document, &error))
        {
            error = path.filename().string() + ": " + error;
            return false;
        }
        return true;
    }

    bool LoadManifestDocument(
        const std::filesystem::path& folder,
        Tank::Map::Manifest& document,
        std::string& error)
    {
        std::ifstream input(folder / "Manifest.json", std::ios::binary);
        if (!input)
        {
            error = "Manifest.json cannot be opened";
            return false;
        }
        const std::string json((std::istreambuf_iterator<char>(input)),
            std::istreambuf_iterator<char>());
        if (!Tank::Map::DeserializeManifest(json, document, error))
            return false;
        return true;
    }
}

TankSandboxApp::TankSandboxApp(UINT width, UINT height, std::wstring name)
    : m_windowInfo(Platform::CreateWindowInfo(width, height, name))
    , m_sceneRenderer(m_graphicsDevice)
{
}

void TankSandboxApp::ParseCommandLineArgs(WCHAR* argv[], int argc)
{
    m_commandLineOptions = Platform::ParseCommandLineOptions(argv, argc);
    if (m_commandLineOptions.useWarpDevice)
    {
        m_windowInfo.title += L" (WARP)";
    }

    for (int i = 1; i < argc; i++)
    {
        const std::wstring arg(argv[i]);

        if (arg == L"--scene" && i + 1 < argc)
        {
            const std::wstring scene(argv[i + 1]);
            if (scene == L"box-drop")
            {
                m_autoSceneMode = AppMode::PhysicsBoxDrop;
            }
#ifdef TANK_ENABLE_FLUID
            else if (scene == L"water-test")
            {
                m_autoSceneMode = AppMode::WaterTest;
            }
#endif
            else if (scene == L"tracked-vehicle")
            {
                m_autoSceneMode = AppMode::PhysicsTrackedVehicle;
            }
            i++;
        }
#ifdef TANK_ENABLE_FLUID
        else if (arg == L"--water-play")
            m_waterAutoPlay = true;
        else if (arg == L"--stage-water-crossing")
            m_stageWaterCrossing = true;
        else if (arg == L"--stage-water-profile" || arg == L"--stage-water-profile-dry")
        {
            m_stageWaterProfile = true;
            m_stageWaterProfileDry = arg == L"--stage-water-profile-dry";
            m_stageWaterCrossing = true;
        }
        else if (arg == L"--stage-wide-river" || arg == L"--stage-wide-pond")
            m_wideWaterDemo = arg == L"--stage-wide-river" ? WideWaterDemo::River : WideWaterDemo::Pond;
        else if (arg == L"--stage-wide-hybrid")
            m_wideWaterDemo = WideWaterDemo::Hybrid;
        else if (arg == L"--stage-wide-boundary" || arg == L"--stage-wide-adaptive")
        {
            m_wideWaterDemo = WideWaterDemo::Hybrid;
            m_widePicInlet = true;
            m_adaptivePic = arg == L"--stage-wide-adaptive";
        }
        else if (arg == L"--stage-wide-feedback")
        {
            m_wideWaterDemo = WideWaterDemo::Hybrid;
            m_widePicInlet = true;
            m_widePicOutlet = true;
        }
        else if (arg == L"--wide-water")
        {
            if (i + 1 >= argc) throw std::invalid_argument("--wide-water requires a surface ID");
            const auto utf8 = std::filesystem::path(argv[++i]).u8string();
            m_requestedWideWater.assign(utf8.begin(), utf8.end());
            if (m_requestedWideWater.empty()) throw std::invalid_argument("--wide-water requires a surface ID");
        }
        else if (arg == L"--no-wide-waves")
            m_wideWavesEnabled = false;
        else if (arg == L"--no-stage-foam")
            m_stageFoam = false;
        else if (arg == L"--no-stage-splash")
            m_stageSplash = false;
        else if (arg == L"--water-bed-debug" || arg == L"--water-depth-debug")
        {
            m_waterBedDisplay.mode = arg == L"--water-bed-debug" ? 1 : 2;
            m_waterBedDisplay.bounds = true;
        }
        else if (arg == L"--water-reaction-debug")
            m_waterPressureReaction = true;
        else if (arg == L"--water-wall-velocity-debug")
            m_waterBoundaryVelocity = true;
        else if (arg == L"--water-pressure-debug")
            m_waterPressureDisplay.enabled = true;
        else if (arg == L"--water-validate")
            m_waterValidate = true;
        else if (arg == L"--water-run" && i + 1 < argc)
        {
            const std::wstring preset(argv[++i]);
            using Run = Tank::App::WaterTestMode::Run;
            if (preset == L"straight") m_waterRun = Run::Straight;
            else if (preset == L"turn") m_waterRun = Run::Turn;
            else if (preset == L"fast") m_waterRun = Run::Fast;
            else throw std::invalid_argument("--water-run requires straight, turn, or fast.");
        }
        else if (arg == L"--water-depth" && i + 1 < argc)
        {
            const std::wstring value(argv[++i]);
            if (value.size() != 1 || value[0] < L'0' || value[0] > L'3')
                throw std::invalid_argument("--water-depth requires a preset number from 0 to 3.");
            m_waterDepthPreset = value[0] - L'0';
        }
#endif
        else if (arg == L"--capture-after-frames" && i + 1 < argc)
        {
            m_autoCaptureFrameCount = _wtoi64(argv[i + 1]);
            i++;
        }
        else if (arg == L"--roll-capture-dir" && i + 1 < argc)
        {
            m_rollCaptureDirectory = argv[++i];
            m_rollCaptureEnabled = true;
            m_autoSceneMode = AppMode::PhysicsTrackedVehicle;
        }
        else if (arg == L"--roll-capture-sign" && i + 1 < argc)
        {
            m_rollCaptureSign = _wtof(argv[++i]) < 0.0f ? -1.0f : 1.0f;
        }
        else if (arg == L"--roll-capture-roll-count" && i + 1 < argc)
        {
            m_rollCaptureRollCount = (std::max)(
                UINT64{1}, static_cast<UINT64>(_wtoi64(argv[++i])));
        }
        else if (arg == L"--roll-capture-return-at-decision-angle")
        {
            m_rollCaptureReturnAtDecisionAngle = true;
        }
        else if (arg == L"--roll-capture-frames" && i + 1 < argc)
        {
            m_rollCaptureFrameCount = _wtoi64(argv[++i]);
        }
        else if (arg == L"--roll-capture-interval" && i + 1 < argc)
        {
            m_rollCaptureIntervalFrames = (std::max)(
                UINT64{1}, static_cast<UINT64>(_wtoi64(argv[++i])));
        }
        else if (arg == L"--map-name")
        {
            if (i + 1 >= argc) throw std::invalid_argument("--map-name requires a map name");
            const auto utf8 = std::filesystem::path(argv[++i]).u8string();
            m_autoMapName = std::string(utf8.begin(), utf8.end());
        }
        else if (arg == L"--map" && i + 1 < argc)
        {
            m_autoMapPath = std::filesystem::path(argv[++i]);
        }
        else if (arg == L"--quit-after-capture")
        {
            m_quitAfterCapture = true;
        }
        else if (arg == L"--physics-debug-overlay")
        {
            m_trackedVehicleMode.SetPhysicsDebugOverlayDefault(true);
        }
        else if (arg == L"--debug-assault-fire")
        {
            m_debugAssaultFire = true;
        }
        else if (arg == L"--benchmark-frames" && i + 1 < argc)
        {
            m_benchmarkMeasureFrames = _wtoi64(argv[++i]);
        }
        else if (arg == L"--benchmark-output" && i + 1 < argc)
        {
            m_benchmarkOutputPath = argv[++i];
        }
        else if (arg == L"--benchmark-track-shoes-off")
        {
            m_benchmarkTrackShoesOff = true;
        }
        else if (arg == L"--benchmark-track-shoes-on")
        {
            m_benchmarkTrackShoesOn = true;
        }
        else if (arg == L"--benchmark-shadows-off")
        {
            m_benchmarkShadowsOff = true;
        }
        else if (arg == L"--benchmark-shadows-on")
        {
            m_benchmarkShadowsOn = true;
        }
        else if (arg == L"--benchmark-reflections-off")
        {
            m_benchmarkReflectionsOff = true;
        }
        else if (arg == L"--benchmark-reflections-on")
        {
            m_benchmarkReflectionsOn = true;
        }
    }
    if (m_commandLineOptions.captureSessionEnabled)
    {
        if (m_rollCaptureEnabled || m_autoCaptureFrameCount > 0 || m_benchmarkMeasureFrames > 0 ||
            !m_commandLineOptions.capturePath.empty())
        {
            throw std::invalid_argument("Capture Session cannot be combined with legacy capture or benchmark automation.");
        }
        if (!m_autoSceneMode)
        {
            m_autoSceneMode = AppMode::PhysicsTrackedVehicle;
        }
        RtPbrSurvey::CaptureSessionConfig config;
        std::string error;
        RtPbrSurvey::CaptureSession validation;
        if (!Platform::BuildCaptureSessionConfig(m_commandLineOptions, config, error) ||
            !validation.Start(config, error))
        {
            throw std::invalid_argument("Capture Session: " + error);
        }
        m_cliCaptureConfig = config;
    }
}

void TankSandboxApp::OnInit()
{
    Tank::Diagnostics::SetLogSink(Tank::Platform::Windows::DebugLogSink);
    Tank::Diagnostics::Write(Tank::Diagnostics::LogLevel::Info, "Application",
        "Tank Sandbox を起動しました。Output: F9で表示切替");
    GraphicsDeviceDesc deviceDesc = {};
    deviceDesc.hwnd = Win32Application::GetHwnd();
    deviceDesc.swapChainWidth = GetWidth();
    deviceDesc.swapChainHeight = GetHeight();
    deviceDesc.bufferCount = 2;
    deviceDesc.swapChainFormat = kSwapChainFormat;
    deviceDesc.useWarpDevice = m_commandLineOptions.useWarpDevice;
    RtPbrSurvey::SceneRendererHostDesc rendererHostDesc = {};
    rendererHostDesc.applicationName = L"TankPhysicsSandbox";
    rendererHostDesc.engineVersion = "1.0.0";
    RtPbrSurvey::SceneRenderer::ConfigureGraphicsDevice(deviceDesc, rendererHostDesc);
    m_graphicsDevice.Initialize(deviceDesc);

    // Open debug log file and query ID3D12InfoQueue for D3D12 message capture.
    if (!m_commandLineOptions.logFilePath.empty())
    {
        int fd = -1;
        errno_t err = _wsopen_s(&fd, m_commandLineOptions.logFilePath.c_str(),
            _O_WRONLY | _O_CREAT | _O_TRUNC | _O_TEXT,
            _SH_DENYNO, _S_IREAD | _S_IWRITE);
        if (err == 0 && fd != -1)
        {
            m_logFile = _fdopen(fd, "wt");
        }
        if (m_logFile)
        {
            fprintf(m_logFile, "[STATUS] Log file opened at %ls\n", m_commandLineOptions.logFilePath.c_str());
            fprintf(m_logFile,
                "[ROLL_CAPTURE] enabled=%d directory=%ls sign=%.0f count=%llu frames=%llu interval=%llu\n",
                m_rollCaptureEnabled ? 1 : 0,
                m_rollCaptureDirectory.c_str(),
                m_rollCaptureSign,
                static_cast<unsigned long long>(m_rollCaptureRollCount),
                static_cast<unsigned long long>(m_rollCaptureFrameCount),
                static_cast<unsigned long long>(m_rollCaptureIntervalFrames));
            fflush(m_logFile);
            m_graphicsDevice.Device()->QueryInterface(IID_PPV_ARGS(&m_d3d12InfoQueue));
            if (m_d3d12InfoQueue)
            {
                fprintf(m_logFile, "[STATUS] ID3D12InfoQueue obtained successfully\n");
                m_d3d12InfoQueue->SetMessageCountLimit(100000);
            }
            else
            {
                fprintf(m_logFile, "[STATUS] ID3D12InfoQueue QueryInterface failed\n");
            }
            fflush(m_logFile);
        }
    }

    InitializeImGui();
    if (m_logFile)
    {
        fprintf(m_logFile, "[ROLL_CAPTURE] InitializeImGui complete\n");
        fflush(m_logFile);
    }

    m_sceneRenderer.Initialize(GetWidth(), GetHeight());
    if (m_logFile)
    {
        fprintf(m_logFile, "[ROLL_CAPTURE] SceneRenderer initialization complete\n");
        fflush(m_logFile);
    }
    m_trackedVehicleMode.LoadTankModelAsset(
        ResolveRuntimePath(kTankModelAssetPath));
    if (m_logFile)
    {
        fprintf(m_logFile, "[ROLL_CAPTURE] Tank model asset loaded\n");
        fflush(m_logFile);
    }

    m_sceneRenderer.SetToolUiHandler([this]()
        {
            if (m_toolUiVisible)
            {
                DrawToolUi();
                if (m_performanceMeterVisible) Ui::DrawPerformancePanel(m_performanceHistory,
                    [this](const auto& summary) { DumpPerformanceReport(summary); });
            }
        });

    Engine::SceneBuilder builder;
    // SceneRenderer currently requires non-empty geometry when resources are loaded.
    const uint32_t bootstrapMaterial = builder.AddSolidColorMaterial(0, 0, 0, 0);
    builder.AppendCube(1.0f, kGltfVertexMaterialFromInstance);
    builder.AddInstance(XMMatrixIdentity(), bootstrapMaterial);

    // Camera looking at the cube from close range.
    Engine::CameraState camera;
    camera.pos = { 0.0f, 0.0f, -3.0f };
    camera.gazePoint = { 0.0f, 0.0f, 0.0f };
    camera.fov = 60.0f;
    camera.nearZ = 0.1f;
    camera.farZ = 10000.0f;
    builder.SetCamera(camera);

    m_sceneRenderer.SetBackBufferClearColor({ 0.53f, 0.74f, 0.95f, 1.0f });

    // Disable skybox, boost IBL.
    RtPbrSurveyEngine::LightingParams lighting;
    lighting.skyboxEnabled = false;
    lighting.iblIntensity = 1.0f;
    m_sceneRenderer.SetLightingParams(lighting);

    // Enable shadows by default; benchmark flags can override this setting.
    auto shadowSettings = m_sceneRenderer.GetShadowSettings();
    shadowSettings.enabled = true;
    shadowSettings.normalBias = 0.05f;
    m_sceneRenderer.SetShadowSettings(shadowSettings);

    m_sceneRenderer.SetScene(builder.GetScene());
    m_sceneRenderer.ReloadSceneResources(builder.GetScene());
    m_sceneRenderer.SetDisplayInstanceCount(0);

    m_defaultRendererSettings = m_sceneRenderer.CaptureSettings();
    ReloadCustomMaps();
    LoadRendererSettings();
    if (m_benchmarkTrackShoesOff || m_benchmarkTrackShoesOn)
    {
        m_trackedVehicleMode.TrackShoeDisplay() = m_benchmarkTrackShoesOn;
    }
    if (m_benchmarkShadowsOff || m_benchmarkShadowsOn)
    {
        auto benchmarkShadows = m_sceneRenderer.GetShadowSettings();
        benchmarkShadows.enabled = m_benchmarkShadowsOn;
        m_sceneRenderer.SetShadowSettings(benchmarkShadows);
    }
    if (m_benchmarkReflectionsOff || m_benchmarkReflectionsOn)
    {
        auto benchmarkReflections = m_sceneRenderer.GetHybridReflectionSettings();
        benchmarkReflections.enabled = m_benchmarkReflectionsOn;
        m_sceneRenderer.SetHybridReflectionSettings(benchmarkReflections);
    }
    m_environmentMappingUi.lighting = m_sceneRenderer.GetLightingParams();
    m_environmentMappingUi.iblEnabled =
        m_environmentMappingUi.lighting.diffuseIblEnabled ||
        m_environmentMappingUi.lighting.specularIblEnabled;
    if (m_trackedVehicleMode.TankSettingsAutoLoad())
    {
        m_trackedVehicleMode.LoadTankSettings(false, m_sceneRenderer, m_cameraController);
    }
    if (m_trackedVehicleMode.TankVisualSettingsAutoLoad())
    {
        m_trackedVehicleMode.LoadTankVisualSettings(false, m_sceneRenderer);
    }
    m_gamepad.Initialize(Win32Application::GetHwnd());
    m_trackedVehicleMode.LoadInputMappingSettings();
    LoadUiLayoutSettings();
    m_lastSavedUiLayoutSettings = CaptureUiLayoutSettings();

    m_cameraPanelCtx.cameraController = &m_cameraController;
    m_cameraPanelCtx.cameraRestored = [this]()
    {
        m_debugCameraController.ResetInputState();
        m_debugCameraController.InitObjectViewerFromCamera();
    };
    m_cameraPanelCtx.setCamera = [this](const Engine::CameraState& c) { m_sceneRenderer.SetCamera(c); };
    m_cameraPanelCtx.activateOrbitCamera = [this](Engine::Scene& scene, const DirectX::XMFLOAT3& pivot)
        { ActivateOrbitCamera(scene, pivot); };
    m_cameraPanelCtx.saveCamera = [this]() { SaveCameraSettings(); };
    m_cameraPanelCtx.loadCamera = [this]() { LoadCameraSettings(); };

    m_rendererPanelCtx.settingsStatus = &m_rendererSettingsStatus;
    m_rendererPanelCtx.screenshotStatus = &m_screenshotStatus;
    m_rendererPanelCtx.windowVisible = &m_renderSettingsWindowVisible;
    m_rendererPanelCtx.saveSettings = [this]() { SaveRendererSettings(); };
    m_rendererPanelCtx.loadSettings = [this]() { LoadRendererSettings(); };
    m_rendererPanelCtx.resetSettings = [this]() { ResetRendererSettings(); };
    m_rendererPanelCtx.requestScreenshot = [this]() { RequestScreenshot(); };
    m_rendererPanelCtx.drawCaptureSession = [this]() { DrawCaptureSessionUi(); };
    m_rendererPanelCtx.drawRendererDebugContents = [this]()
    {
        const RtPbrSurveyEngine::LightingParams currentLighting =
            m_sceneRenderer.GetLightingParams();
        m_environmentMappingUi.lighting.lights = currentLighting.lights;
        m_environmentMappingUi.lighting.primaryShadowLightId = currentLighting.primaryShadowLightId;
        m_environmentMappingUi.lighting.directLightEnabled = currentLighting.directLightEnabled;
        m_environmentMappingUi.lighting.emissiveEnabled = currentLighting.emissiveEnabled;
        RtPbrSurvey::SceneRendererDebugUi::DrawContents(
            m_sceneRenderer,
            &m_environmentMappingUi);
    };

    m_trackedVehiclePanelCtx.state = &m_trackedVehicleMode.Test().State();
    m_trackedVehiclePanelCtx.showContactLoads = &m_trackedVehicleMode.ShowContactLoads();
    m_trackedVehiclePanelCtx.activeMapName = &m_trackedVehicleMode.ActiveMapName();
    m_trackedVehiclePanelCtx.physicsDebugOverlay = &m_trackedVehicleMode.PhysicsDebugOverlay();
    m_trackedVehiclePanelCtx.cameraWindowVisible = &m_cameraWindowVisible;
    m_trackedVehiclePanelCtx.performanceMeterVisible = &m_performanceMeterVisible;
    m_trackedVehiclePanelCtx.telemetryWindowVisible =
        &m_trackedVehicleMode.TelemetryWindowVisible();
    m_trackedVehiclePanelCtx.rollingParametersWindowVisible =
        &m_trackedVehicleMode.RollingParametersWindowVisible();
    m_trackedVehiclePanelCtx.mortarParametersWindowVisible =
        &m_trackedVehicleMode.MortarParametersWindowVisible();
    m_trackedVehiclePanelCtx.gamepadInputWindowVisible =
        &m_trackedVehicleMode.GamepadInputWindowVisible();
    m_trackedVehiclePanelCtx.renderSettingsWindowVisible = &m_renderSettingsWindowVisible;
    m_trackedVehiclePanelCtx.outputWindowVisible = &m_outputPanel.open;
    m_trackedVehiclePanelCtx.mapHitMeshOverlay = &m_trackedVehicleMode.MapHitMeshOverlay();
    m_trackedVehiclePanelCtx.mapVisualMeshes = &m_trackedVehicleMode.MapVisualMeshes();
    m_trackedVehiclePanelCtx.mapMarkersVisible = &m_trackedVehicleMode.MapMarkersVisible();
    m_trackedVehiclePanelCtx.trackShoeDisplay = &m_trackedVehicleMode.TrackShoeDisplay();
    m_trackedVehiclePanelCtx.showTrackProxies = &m_trackedVehicleMode.ShowTrackProxies();
    m_trackedVehiclePanelCtx.showDummyModel = &m_trackedVehicleMode.ShowDummyModel();
    m_trackedVehiclePanelCtx.showDummyWheels = &m_trackedVehicleMode.ShowDummyWheels();
    m_trackedVehiclePanelCtx.showGltfBody = &m_trackedVehicleMode.ShowGltfBody();
    m_trackedVehiclePanelCtx.showGltfCannon = &m_trackedVehicleMode.ShowGltfCannon();
    m_trackedVehiclePanelCtx.showGltfSide = &m_trackedVehicleMode.ShowGltfSide();
    m_trackedVehiclePanelCtx.tankModelLoadStatus =
        &m_trackedVehicleMode.TankModelLoadStatus();
    m_trackedVehiclePanelCtx.trackedVehiclePaused = &m_trackedVehicleMode.Paused();
    m_trackedVehiclePanelCtx.trackedVehicleSingleStep = &m_trackedVehicleMode.SingleStep();
    m_trackedVehiclePanelCtx.rollingCheatWindowVisible =
        &m_trackedVehicleMode.RollingCheatWindowVisible();
    m_trackedVehiclePanelCtx.rollingCheatWindowJapanese =
        &m_trackedVehicleMode.RollingCheatWindowJapanese();
    m_trackedVehiclePanelCtx.rollingCheatFontScale =
        &m_trackedVehicleMode.RollingCheatFontScale();
    m_trackedVehiclePanelCtx.tankSettingsSlot = &m_trackedVehicleMode.TankSettingsSlot();
    m_trackedVehiclePanelCtx.rollingOptimizer = &m_trackedVehicleMode.RollingOptimizer();
    m_trackedVehiclePanelCtx.rollingProfileSlot = &m_trackedVehicleMode.RollingProfileSlot();
    m_trackedVehiclePanelCtx.mortarProfileSlot = &m_trackedVehicleMode.MortarProfileSlot();
    m_trackedVehiclePanelCtx.rollingProfileAutoLoadAndReset =
        &m_trackedVehicleMode.RollingProfileAutoLoadAndReset();
    m_trackedVehiclePanelCtx.mortarProfileAutoLoadAndReset =
        &m_trackedVehicleMode.MortarProfileAutoLoadAndReset();
    m_trackedVehiclePanelCtx.tankSettingsAutoLoad = &m_trackedVehicleMode.TankSettingsAutoLoad();
    m_trackedVehiclePanelCtx.tankVisualSettingsAutoLoad = &m_trackedVehicleMode.TankVisualSettingsAutoLoad();
    m_trackedVehiclePanelCtx.tankVisualMaterialApplyPending = &m_trackedVehicleMode.TankVisualMaterialApplyPending();
    m_trackedVehiclePanelCtx.tankSettingsStatus = &m_trackedVehicleMode.TankSettingsStatus();
    m_trackedVehiclePanelCtx.rollingProfileStatus = &m_trackedVehicleMode.RollingProfileStatus();
    m_trackedVehiclePanelCtx.mortarProfileStatus = &m_trackedVehicleMode.MortarProfileStatus();
    m_trackedVehiclePanelCtx.tankVisualSettingsStatus = &m_trackedVehicleMode.TankVisualSettingsStatus();
    m_trackedVehiclePanelCtx.envSettingsStatus = &m_trackedVehicleMode.EnvSettingsStatus();
    m_trackedVehiclePanelCtx.tankModelExportPath =
        &m_trackedVehicleMode.TankModelExportPath();
    m_trackedVehiclePanelCtx.tankModelExportStatus =
        &m_trackedVehicleMode.TankModelExportStatus();
    m_trackedVehiclePanelCtx.tankModelExportBinary =
        &m_trackedVehicleMode.TankModelExportBinary();
    m_trackedVehiclePanelCtx.enemyEditor = &m_trackedVehicleMode.EnemyEditor();
    m_trackedVehiclePanelCtx.enemyEditorJsonPath = &m_trackedVehicleMode.EnemyEditorJsonPath();
    m_trackedVehiclePanelCtx.tankSettings = &m_trackedVehicleMode.Settings();
    m_trackedVehiclePanelCtx.settingsUndo = &m_trackedVehicleMode.SettingsUndo();
    m_trackedVehiclePanelCtx.inputMappingSettings = &m_trackedVehicleMode.InputMappingSettings();
    m_trackedVehiclePanelCtx.inputDeviceProfiles = &m_trackedVehicleMode.InputDeviceProfiles();
    m_trackedVehiclePanelCtx.resolveInputDeviceProfile = [this]()
    {
        return m_trackedVehicleMode.ActiveInputDeviceProfile();
    };
    m_trackedVehiclePanelCtx.restoreInputDeviceProfiles = [this](const auto& profiles)
    {
        m_trackedVehicleMode.RestoreInputDeviceProfiles(profiles);
    };
    m_trackedVehiclePanelCtx.inputMappingStatus =
        &m_trackedVehicleMode.InputMappingStatus();
    m_trackedVehiclePanelCtx.appliedTankSettings = &m_trackedVehicleMode.AppliedSettings();
    m_trackedVehiclePanelCtx.envSettings = &m_trackedVehicleMode.EnvSettings();
    m_trackedVehiclePanelCtx.appliedEnvSettings = &m_trackedVehicleMode.AppliedEnvSettings();
    m_trackedVehiclePanelCtx.visualSettings = &m_trackedVehicleMode.VisualSettings();
    m_trackedVehiclePanelCtx.updateScene = [this]()
    {
        m_trackedVehicleMode.UpdateScene(m_sceneRenderer);
    };
    m_trackedVehiclePanelCtx.enterTrackedVehicleMode = [this]() { EnterTrackedVehicleMode(); };
    m_trackedVehiclePanelCtx.resetTrackedVehicle = [this]()
    {
        m_trackedVehicleMode.Reset(m_sceneRenderer, m_cameraController);
    };
    m_trackedVehiclePanelCtx.fireRecoil = [this]()
    {
        m_trackedVehicleMode.FireRecoil();
    };
    m_trackedVehiclePanelCtx.continueGame = [this]()
    {
        if (m_trackedVehicleMode.TestState().playerCombat.phase != Tank::Physics::PlayerCombatPhase::GameOver) return;
        ClearVehicleInputState();
        m_trackedVehicleMode.Reset(m_sceneRenderer, m_cameraController);
        m_trackedVehicleMode.Test().RequireNeutralInput();
    };
    m_trackedVehiclePanelCtx.fireAssault = [this]()
    {
        m_trackedVehicleMode.FireAssault();
    };
    m_trackedVehiclePanelCtx.applyMaterials = [this]()
    {
        m_trackedVehicleMode.ApplyMaterials(m_sceneRenderer);
    };
    m_trackedVehiclePanelCtx.saveTankSettings = [this]()
    {
        m_trackedVehicleMode.SaveTankSettings();
    };
    m_trackedVehiclePanelCtx.saveRollingProfile = [this]()
    {
        m_trackedVehicleMode.SaveRollingProfile();
    };
    m_trackedVehiclePanelCtx.saveMortarProfile = [this]()
    {
        m_trackedVehicleMode.SaveMortarProfile();
    };
    m_trackedVehiclePanelCtx.saveInputMappingSettings = [this]()
    {
        m_trackedVehicleMode.SaveInputMappingSettings();
    };
    m_trackedVehiclePanelCtx.loadInputMappingSettings = [this]()
    {
        m_trackedVehicleMode.LoadInputMappingSettings();
    };
    m_trackedVehiclePanelCtx.loadTankSettings = [this]()
    {
        m_trackedVehicleMode.LoadTankSettings(true, m_sceneRenderer, m_cameraController);
    };
    m_trackedVehiclePanelCtx.loadRollingProfile = [this]()
    {
        m_trackedVehicleMode.LoadRollingProfile(
            false,
            m_sceneRenderer,
            m_cameraController);
    };
    m_trackedVehiclePanelCtx.loadAndApplyRollingProfile = [this]()
    {
        m_trackedVehicleMode.LoadRollingProfile(
            true,
            m_sceneRenderer,
            m_cameraController);
    };
    m_trackedVehiclePanelCtx.loadMortarProfile = [this]()
    {
        m_trackedVehicleMode.LoadMortarProfile(false, m_sceneRenderer, m_cameraController);
    };
    m_trackedVehiclePanelCtx.loadAndApplyMortarProfile = [this]()
    {
        m_trackedVehicleMode.LoadMortarProfile(true, m_sceneRenderer, m_cameraController);
    };
    m_trackedVehiclePanelCtx.saveTankVisualSettings = [this]()
    {
        m_trackedVehicleMode.SaveTankVisualSettings();
    };
    m_trackedVehiclePanelCtx.loadTankVisualSettings = [this]()
    {
        m_trackedVehicleMode.LoadTankVisualSettings(true, m_sceneRenderer);
    };
    m_trackedVehiclePanelCtx.saveEnvSettings = [this]()
    {
        m_trackedVehicleMode.SaveEnvironmentSettings();
    };
    m_trackedVehiclePanelCtx.loadEnvSettings = [this]()
    {
        if (m_trackedVehicleMode.LoadEnvironmentSettings())
        {
            EnterTrackedVehicleMode();
        }
    };
    m_trackedVehiclePanelCtx.exportTankModel = [this]()
    {
        m_trackedVehicleMode.ExportTankModel();
    };
    m_trackedVehiclePanelCtx.resetFrameTimingPeaks = [this]()
    {
        m_peakCpuFrameTimeMs = m_sceneRenderer.CpuFrameTimeMs();
        m_cpuFrameTimeSamples.fill(0.0f);
        m_cpuFrameTimeSampleIndex = 0;
        m_cpuFrameTimeSamplesRecorded = 0;
        m_averageCpuFrameTimeMs = 0.0f;
        m_p95CpuFrameTimeMs = 0.0f;
        m_p99CpuFrameTimeMs = 0.0f;
        m_trackedVehicleMode.ResetFrameTimingPeaks();
    };

    if (m_autoSceneMode.has_value())
    {
        if (*m_autoSceneMode == AppMode::PhysicsTrackedVehicle &&
            (m_autoMapPath || m_autoMapName) && !LoadAutoMap())
        {
            m_autoSceneMode.reset();
            if (m_cliCaptureConfig)
            {
                throw std::runtime_error("Capture Session: unable to load the requested map.");
            }
            return;
        }
        switch (*m_autoSceneMode)
        {
        case AppMode::PhysicsBoxDrop:
            EnterBoxDropMode();
            break;
#ifdef TANK_ENABLE_FLUID
        case AppMode::WaterTest:
            EnterWaterTest();
            if (m_appMode != AppMode::WaterTest)
                throw std::runtime_error(m_waterTestMode.Status());
            break;
#endif
        case AppMode::PhysicsTrackedVehicle:
            EnterTrackedVehicleMode();
            if (m_logFile)
            {
                fprintf(m_logFile, "[ROLL_CAPTURE] Tracked vehicle mode entered\n");
                fflush(m_logFile);
            }
            break;
        }
    }
    StartCommandLineCapture();
}

void TankSandboxApp::StartCommandLineCapture()
{
    if (!m_cliCaptureConfig)
    {
        return;
    }
    const auto& config = *m_cliCaptureConfig;
    std::string error;
    if (!m_sceneRenderer.StartCaptureSession(config, error))
    {
        throw std::runtime_error("Capture Session: " + error);
    }
    m_captureCliRunning = true;
    m_captureUi.outputDirectory = config.outputDirectory.string();
    m_captureUi.outputSubdirectory = config.outputSubdirectory.string();
    m_captureUi.baseName = config.baseName;
    m_captureUi.outputFormat = static_cast<int>(config.outputFormat);
    m_captureUi.gifRepeatMode = static_cast<int>(config.gifRepeatMode);
    m_captureUi.gifRepeatCount = config.gifRepeatCount;
    m_captureUi.gifDisposal = static_cast<int>(config.gifDisposal);
    const auto uiInt = [](std::uint64_t value)
    {
        return static_cast<int>((std::min)(value,
            static_cast<std::uint64_t>((std::numeric_limits<int>::max)())));
    };
    m_captureUi.framesPerSecond = uiInt(config.framesPerSecond);
    m_captureUi.warmupFrames = uiInt(config.warmupFrames);
    m_captureUi.fixedStep = config.clock == RtPbrSurvey::CaptureSessionClock::FixedStep;
    m_captureUi.useFrameLimit = config.frameLimit.has_value();
    m_captureUi.frameLimit = uiInt(config.frameLimit.value_or(60));
    m_captureUi.useDurationLimit = config.durationSeconds.has_value();
    m_captureUi.durationSeconds = static_cast<float>(config.durationSeconds.value_or(1.0));
    m_captureUi.useRegion = config.region.has_value();
    if (config.region)
    {
        m_captureUi.regionX = uiInt(config.region->x);
        m_captureUi.regionY = uiInt(config.region->y);
        m_captureUi.regionWidth = uiInt(config.region->width);
        m_captureUi.regionHeight = uiInt(config.region->height);
    }
}

void TankSandboxApp::DrawCaptureSessionUi()
{
    const bool legacyCapture = m_legacyScreenshotsPending > 0 || m_rollCaptureEnabled ||
        m_autoCaptureFrameCount > 0 || m_benchmarkMeasureFrames > 0;
    if (legacyCapture)
    {
        ImGui::TextWrapped("Capture Session is unavailable while legacy capture or benchmark automation is running.");
    }
    ImGui::BeginDisabled(legacyCapture || m_captureClosePending);
    RtPbrSurvey::CaptureSessionUi::Draw(m_sceneRenderer, m_captureUi);
    ImGui::EndDisabled();
    ImGui::TextUnformatted("F8: Start Capture Session / Stop active session");
    ImGui::TextWrapped("Fixed-step follows the 60 Hz host simulation. Pausing vehicle physics also pauses its capture clock.");
}

void TankSandboxApp::ToggleCaptureSessionShortcut()
{
    const RtPbrSurvey::CaptureSessionStatus& status = m_sceneRenderer.GetCaptureSessionStatus();
    if (RtPbrSurvey::CaptureSessionUi::IsActive(status))
    {
        m_sceneRenderer.StopCaptureSession();
        m_captureUi.message = "Capture session is draining queued output.";
        return;
    }

    const bool legacyCapture = m_legacyScreenshotsPending > 0 || m_rollCaptureEnabled ||
        m_autoCaptureFrameCount > 0 || m_benchmarkMeasureFrames > 0;
    if (legacyCapture || m_captureClosePending)
    {
        m_captureUi.message = "Capture session is unavailable while another capture operation is running.";
        return;
    }

    std::string error;
    m_captureUi.message = m_sceneRenderer.StartCaptureSession(
        RtPbrSurvey::CaptureSessionUi::BuildConfig(m_captureUi), error) ?
        "Capture session started." : "Unable to start capture session: " + error;
}

void TankSandboxApp::DrawCaptureRoiOverlay()
{
    RtPbrSurvey::CaptureSessionUi::DrawRegionOverlay(m_sceneRenderer.GetCaptureSessionStatus(), m_captureUi,
                                                   m_windowInfo.width, m_windowInfo.height);
}

void TankSandboxApp::UpdateCaptureSession()
{
    const bool active = RtPbrSurvey::CaptureSessionUi::IsActive(m_sceneRenderer.GetCaptureSessionStatus());
    if (!m_captureCliRunning && !m_captureClosePending && !m_captureWasActive && !active)
    {
        return;
    }
    m_captureWasActive = active;
    const double elapsed = std::chrono::duration<double>(
        std::chrono::steady_clock::now() - m_captureClockStart).count();
    const auto previousAccepted = m_sceneRenderer.GetCaptureSessionStatus().acceptedFrameCount;
    RtPbrSurvey::CaptureSessionUi::Update(m_sceneRenderer,
        {m_captureRenderFrame, elapsed, m_captureSimulationSeconds});
    const auto& status = m_sceneRenderer.GetCaptureSessionStatus();
    if (m_logFile && status.acceptedFrameCount != previousAccepted)
    {
        fprintf(m_logFile, "[CAPTURE_FRAME] index=%llu simulation=%.9f render=%llu\n",
            static_cast<unsigned long long>(status.acceptedFrameCount - 1),
            m_captureSimulationSeconds, static_cast<unsigned long long>(m_captureRenderFrame));
    }
    if (status.state == RtPbrSurvey::CaptureSessionState::Completed ||
        status.state == RtPbrSurvey::CaptureSessionState::Failed)
    {
        const bool failed = status.state == RtPbrSurvey::CaptureSessionState::Failed;
        const std::string message = failed ? "Capture failed: " + status.error :
            "Capture completed: saved " + std::to_string(status.savedFrameCount) +
            ", dropped " + std::to_string(status.droppedFrameCount);
        m_screenshotStatus = message;
        Tank::Diagnostics::Write(failed ? Tank::Diagnostics::LogLevel::Error :
            Tank::Diagnostics::LogLevel::Info, "Capture", message.c_str());
        if (m_logFile)
        {
            fprintf(m_logFile, "[CAPTURE] %s\n", message.c_str());
            fflush(m_logFile);
        }
        if (m_captureCliRunning &&
            (m_commandLineOptions.exitAfterCapture || m_quitAfterCapture))
        {
            PostQuitMessage(failed ? 1 : 0);
        }
        m_captureCliRunning = false;
        m_captureWasActive = false;
        if (m_captureClosePending)
        {
            m_captureClosePending = false;
            PostMessage(Win32Application::GetHwnd(), WM_CLOSE, 0, 0);
        }
    }
}

void TankSandboxApp::OnDestroy()
{
    SaveUiLayoutSettings();
    Tank::Diagnostics::SetLogSink(nullptr);
#ifdef TANK_ENABLE_FLUID
    if (m_appMode == AppMode::WaterTest)
        m_waterTestMode.Exit(m_sceneRenderer);
#endif
#ifdef TANK_ENABLE_FLUID
    m_trackedVehicleMode.StopStageWater(m_sceneRenderer);
#endif
    m_sceneRenderer.Shutdown();
    if (m_logFile)
    {
        FlushD3d12DebugLog();
        fclose(m_logFile);
        m_logFile = nullptr;
    }
    m_d3d12InfoQueue.Reset();
}

bool TankSandboxApp::OnCloseRequested()
{
    if (m_windowCloseApproved || m_appMode != AppMode::MapEditor ||
        !m_mapEditorMode.HasUnsavedChanges())
    {
        if (RtPbrSurvey::CaptureSessionUi::IsActive(m_sceneRenderer.GetCaptureSessionStatus()))
        {
            m_captureClosePending = true;
            m_sceneRenderer.StopCaptureSession();
            return false;
        }
        return true;
    }

    m_mapEditorMode.RequestApplicationExit();
    return false;
}

void TankSandboxApp::OnKeyDown(UINT8 key)
{
    if (m_captureUi.selectingRegion)
    {
        if (key == VK_ESCAPE)
        {
            RtPbrSurvey::CaptureSessionUi::CancelRegionSelection(m_captureUi);
        }
        return;
    }
    if (key == VK_F9)
    {
        m_outputPanel.open = !m_outputPanel.open;
        return;
    }
    if (m_appMode != AppMode::TopMenu &&
        m_appMode != AppMode::PhysicsBoxDrop &&
        !ImGui::GetIO().WantCaptureKeyboard && !ImGui::GetIO().WantTextInput &&
        key >= '1' && key <= '4')
    {
        const int slot = static_cast<int>(key - '1');
        if (m_cameraController.SelectSlot(slot, true))
        {
            LoadCameraSettings();
        }
        return;
    }

    if (key == VK_F12)
    {
        RequestScreenshot();
    }
    else if (key == VK_F8)
    {
        ToggleCaptureSessionShortcut();
    }
    else if (key == VK_F7 && m_appMode == AppMode::PhysicsBoxDrop)
    {
        m_boxDropMode.Reset(m_sceneRenderer);
    }
    else if (key == VK_ESCAPE)
    {
        if (m_appMode == AppMode::MapEditor)
        {
            m_mapEditorMode.RequestExit();
            return;
        }
        if (m_appMode != AppMode::TopMenu)
        {
#ifdef TANK_ENABLE_FLUID
            if (m_appMode == AppMode::WaterTest)
                m_waterTestMode.Exit(m_sceneRenderer);
#endif
            m_appMode = AppMode::TopMenu;
            m_boxDropMode.Exit();
            m_trackedVehicleMode.Exit(m_sceneRenderer);
#ifdef TANK_ENABLE_FLUID
            m_wideSurface.reset();
            m_sceneRenderer.EngineForDebugTools().SetWideWater(std::nullopt);
#endif
            m_sceneRenderer.SetScene(Engine::Scene{});
        }
        else
        {
            PostQuitMessage(0);
        }
    }
    else if (m_appMode == AppMode::PhysicsTrackedVehicle && key == 'R')
    {
        m_trackedVehicleMode.Reset(m_sceneRenderer, m_cameraController);
    }
    else if (m_appMode == AppMode::PhysicsBoxDrop && key == 'P')
    {
        m_boxDropMode.TogglePaused();
    }
    else if (m_appMode == AppMode::PhysicsBoxDrop && key == 'N' && m_boxDropMode.Paused())
    {
        m_boxDropMode.RequestSingleStep();
    }
    else if (m_appMode == AppMode::PhysicsTrackedVehicle && key == 'P')
    {
        m_trackedVehicleMode.Paused() = !m_trackedVehicleMode.Paused();
    }
    else if (m_appMode == AppMode::PhysicsTrackedVehicle && key == 'N' && m_trackedVehicleMode.Paused())
    {
        m_trackedVehicleMode.SingleStep() = true;
    }
    else if (m_appMode == AppMode::PhysicsTrackedVehicle && key == 'F')
    {
        if (!m_stepForwardShortcutHeld && m_trackedVehicleMode.Paused())
        {
            m_trackedVehicleMode.SingleStep() = true;
        }
        m_stepForwardShortcutHeld = true;
    }
    else if (m_appMode == AppMode::PhysicsTrackedVehicle && key == VK_SPACE)
    {
        m_assaultFire = true;
    }
    else if (m_appMode == AppMode::PhysicsTrackedVehicle && key == 'X')
    {
        m_mortar = true;
    }
    else if (key == 'W') m_moveForward = true;
    else if (key == 'S') m_moveBackward = true;
    else if (key == 'A') m_turnRight = true;
    else if (key == 'D') m_turnLeft = true;
    else if (key == 'Z' && !(GetKeyState(VK_CONTROL) & 0x8000)) m_pivotTurnRight = true;
    else if (key == 'C') m_pivotTurnLeft = true;
    else if (key == 'Q') m_rollLeft = true;
    else if (key == 'E') m_rollRight = true;
    else if (key == 'B') m_brake = true;
}

void TankSandboxApp::OnKeyUp(UINT8 key)
{
    if (key == 'W') m_moveForward = false;
    else if (key == 'S') m_moveBackward = false;
    else if (key == 'A') m_turnRight = false;
    else if (key == 'D') m_turnLeft = false;
    else if (key == 'Z') m_pivotTurnRight = false;
    else if (key == 'C') m_pivotTurnLeft = false;
    else if (key == 'Q') m_rollLeft = false;
    else if (key == 'E') m_rollRight = false;
    else if (key == 'B') m_brake = false;
    else if (key == 'F') m_stepForwardShortcutHeld = false;
    else if (key == VK_SPACE) m_assaultFire = false;
    else if (key == 'X') m_mortar = false;
}

bool TankSandboxApp::EnsureDebugCameraForMouse()
{
    if (m_captureUi.selectingRegion || m_appMode == AppMode::TopMenu ||
        (m_toolUiVisible && ImGui::GetIO().WantCaptureMouse))
    {
        return false;
    }
    const bool altDown = (GetAsyncKeyState(VK_MENU) & 0x8000) != 0;
    Engine::CameraState* camera = ActiveCamera();
    if (camera == nullptr)
    {
        return false;
    }
    if (m_appMode == AppMode::MapEditor)
    {
        if (m_mapEditorMode.PlacementGizmoCapturesMouse())
        {
            m_debugCameraController.ResetInputState();
            return false;
        }
        return true;
    }
    if (m_cameraController.IsDebugSlot())
    {
        return true;
    }

    const Tank::App::CameraController::MouseControlMode mouseMode =
        m_cameraController.GetMouseControlMode();
    if (mouseMode == Tank::App::CameraController::MouseControlMode::Gameplay ||
        (mouseMode == Tank::App::CameraController::MouseControlMode::AltGesture &&
            !altDown))
    {
        return false;
    }

    Engine::Scene* scene = ActiveScene();
    if (scene == nullptr)
    {
        return false;
    }

    const bool preservePositionFollow = m_cameraController.FollowEnabled() &&
        m_appMode == AppMode::PhysicsTrackedVehicle;
    m_cameraController.CancelTransition();
    if (preservePositionFollow)
    {
        m_cameraController.AdoptCurrentFollowPose(
            m_trackedVehicleMode.TestState(), *camera);
    }
    const Tank::Rendering::CameraSettings debugSettings =
        m_cameraController.CaptureSettings(*camera, preservePositionFollow);
    m_cameraController.SetSlotSettings(
        Tank::App::CameraController::kDebugSlot,
        debugSettings);
    m_cameraController.SelectSlot(
        Tank::App::CameraController::kDebugSlot,
        false);
    m_cameraController.SetTankYawChaseEnabled(!preservePositionFollow);
    m_cameraController.SetFollowEnabled(preservePositionFollow);
    ActivateOrbitCamera(*scene, camera->gazePoint);
    return true;
}

bool TankSandboxApp::HasInputFocus() const
{
    const HWND foregroundWindow = GetForegroundWindow();
    if (foregroundWindow == nullptr)
    {
        return false;
    }

    DWORD foregroundProcessId = 0;
    GetWindowThreadProcessId(foregroundWindow, &foregroundProcessId);
    return foregroundProcessId == GetCurrentProcessId();
}

void TankSandboxApp::ClearVehicleInputState()
{
    m_moveForward = false;
    m_moveBackward = false;
    m_turnLeft = false;
    m_turnRight = false;
    m_pivotTurnLeft = false;
    m_pivotTurnRight = false;
    m_rollLeft = false;
    m_rollRight = false;
    m_brake = false;
    m_assaultFire = false;
    m_mortar = false;
    m_stepForwardShortcutHeld = false;
}

void TankSandboxApp::OnMouseDown(UINT8 button, int x, int y)
{
    if (m_appMode == AppMode::MapEditor && button == VK_LBUTTON && !(GetAsyncKeyState(VK_MENU)&0x8000)) return;
    if (!GameViewportContains(x, y)) return;
    if (EnsureDebugCameraForMouse())
    {
        m_debugCameraController.OnMouseDown(button, x, y);
    }
}

void TankSandboxApp::OnMouseUp(UINT8 button, int x, int y)
{
    // Always end a camera gesture, including releases over ImGui windows.
    if (EnsureDebugCameraForMouse())
    {
        m_debugCameraController.OnMouseUp(button, x, y);
        ApplyActiveCameraScene();
    }
    else m_debugCameraController.ResetInputState();
}

void TankSandboxApp::OnMouseMove(int x, int y)
{
    if (!GameViewportContains(x, y)) { m_debugCameraController.ResetInputState(); return; }
    if (EnsureDebugCameraForMouse())
    {
        m_debugCameraController.OnMouseMove(x, y);
        ApplyActiveCameraScene();
    }
}

void TankSandboxApp::OnMouseWheel(int wheelDelta)
{
    POINT cursor;
    if (GetCursorPos(&cursor) && ScreenToClient(Win32Application::GetHwnd(), &cursor) &&
        !GameViewportContains(cursor.x, cursor.y)) return;
    if (EnsureDebugCameraForMouse())
    {
        Engine::CameraState* camera = ActiveCamera();
        if (camera != nullptr &&
            camera->projection == Engine::CameraProjection::Orthographic)
        {
            const float steps = static_cast<float>(wheelDelta) / static_cast<float>(WHEEL_DELTA);
            camera->orthographicHeight = std::clamp(
                camera->orthographicHeight - steps, 1.0f, 200.0f);
            ApplyActiveCameraScene();
        }
        else
        {
            m_debugCameraController.OnMouseWheel(wheelDelta, false);
            ApplyActiveCameraScene();
        }
    }
}

void TankSandboxApp::OnWindowSizeChanged(UINT width, UINT height)
{
    m_windowInfo.width = width;
    m_windowInfo.height = height;
    m_windowInfo.aspectRatio = static_cast<float>(width) / static_cast<float>(height);
    m_debugCameraController.SetWindowSize(width, height);
    m_sceneRenderer.RequestResize(width, height);
}

void TankSandboxApp::OnIdle()
{
    using Tank::App::CpuPhase;
    using Tank::App::ElapsedMs;
    using Tank::App::PerformanceClock;
    const auto frameStart = PerformanceClock::now();
    Tank::App::PerformanceFrame timing;
    if (m_performanceMode != static_cast<int>(m_appMode))
    {
        m_performanceHistory.Clear();
        m_performanceMode = static_cast<int>(m_appMode);
        m_previousFrameStart = {};
    }
    if (m_previousFrameStart != PerformanceClock::time_point{})
        timing.intervalMs = std::chrono::duration<float, std::milli>(frameStart - m_previousFrameStart).count();
    m_previousFrameStart = frameStart;
    const bool toolUiToggleChordDown =
        (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0 &&
        (GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0;
    if (toolUiToggleChordDown && !m_toolUiToggleChordHeld)
    {
        m_toolUiVisible = !m_toolUiVisible;
    }
    m_toolUiToggleChordHeld = toolUiToggleChordDown;

    // Readback may span multiple render frames. Keep rendering/polling while
    // holding the host's simulation and camera pose for fixed-step captures.
    const bool advanceSimulation = m_sceneRenderer.CanAdvanceCaptureSessionFixedStep();
    const bool hasInputFocus = HasInputFocus();
    if (!hasInputFocus)
    {
        ClearVehicleInputState();
    }

    timing.Phase(CpuPhase::Input) = ElapsedMs(frameStart);
    const auto modeStart = PerformanceClock::now();
    if (advanceSimulation && m_appMode == AppMode::PhysicsBoxDrop && m_boxDropMode.ConsumeSimulationStep())
    {
        m_boxDropMode.Update(m_sceneRenderer);
        timing.Phase(CpuPhase::Simulation) = ElapsedMs(modeStart);
        m_captureSimulationSeconds += 1.0 / 60.0;
    }
#ifdef TANK_ENABLE_FLUID
    else if (advanceSimulation && m_appMode == AppMode::WaterTest)
    {
        if (m_waterTestMode.Update(m_sceneRenderer))
            m_captureSimulationSeconds += 1.0 / 60.0;
        timing.Phase(CpuPhase::Simulation) = ElapsedMs(modeStart);
    }
#endif
    else if (advanceSimulation && m_appMode == AppMode::PhysicsTrackedVehicle)
    {
        m_gamepad.Poll();
        const Tank::Input::GamepadState neutralGamepadState;
        const Tank::Input::GamepadState& vehicleGamepadState =
            hasInputFocus && !m_rollCaptureEnabled
            ? m_gamepad.State() : neutralGamepadState;
        const bool firstCaptureRoll = m_rollCaptureIssuedRollCount == 0 &&
            m_rollCaptureSimulationFrames == m_rollCaptureWarmupFrames;
        // Subsequent inputs are intentionally not scheduled by elapsed time.
        // They wait for the first roll to land and expose its one-shot input
        // latch again, reproducing two distinct player lever actions.
        const Tank::Physics::TrackedVehicleTestState& captureState =
            m_trackedVehicleMode.TestState();
        const bool recoveredForNextCaptureRoll =
            m_rollCaptureIssuedRollCount > 0 &&
            captureState.rollChainAvailable &&
            captureState.rollingPhase == Tank::Physics::RollingPhase::Settling &&
            captureState.motionObservation.totalUpperSurfaceContactCount > 0;
        // The test capture begins upright.  The local-up vector's world Y
        // component therefore directly yields the current roll angle.
        const float bodyUpY = 1.0f - 2.0f *
            (captureState.bodyRotation.x * captureState.bodyRotation.x +
             captureState.bodyRotation.z * captureState.bodyRotation.z);
        constexpr float returnDecisionUpY = 0.258819f; // cos(75 degrees)
        const bool scriptedReturn = m_rollCaptureEnabled &&
            m_rollCaptureReturnAtDecisionAngle &&
            !m_rollCaptureReturnIssued &&
            captureState.rollingPhase == Tank::Physics::RollingPhase::PoweredRoll &&
            bodyUpY <= returnDecisionUpY;
        const bool scriptedRoll = m_rollCaptureEnabled &&
            (scriptedReturn ||
                (m_rollCaptureIssuedRollCount < m_rollCaptureRollCount &&
                    (firstCaptureRoll || recoveredForNextCaptureRoll)));
        {
            const Tank::Input::GamepadState& gp = vehicleGamepadState;
            const Tank::Input::InputDeviceProfile* profile =
                m_trackedVehicleMode.ActiveInputDeviceProfile();
            const std::uint32_t cameraNextButton =
                profile != nullptr ? profile->cameraNextButton : 4;
            const std::uint32_t cameraPreviousButton =
                profile != nullptr ? profile->cameraPreviousButton : 7;
            if (m_cameraController.UpdateButtonStates(
                    gp.connected && cameraNextButton < gp.buttonCount &&
                        gp.rawButtons[cameraNextButton],
                    gp.connected && cameraPreviousButton < gp.buttonCount &&
                        gp.rawButtons[cameraPreviousButton]))
            {
                LoadCameraSettings();
            }
            const float orbitHorizontal =
                (gp.dpadRight ? 1.0f : 0.0f) - (gp.dpadLeft ? 1.0f : 0.0f);
            const float orbitVertical =
                (gp.dpadUp ? 1.0f : 0.0f) - (gp.dpadDown ? 1.0f : 0.0f);
            m_cameraController.UpdateChaseOrbitInput(
                orbitHorizontal,
                orbitVertical,
                TrackedVehicleMode::kPhysicsFixedDt);
        }
        m_trackedVehicleMode.UpdateInput(
            vehicleGamepadState,
            m_moveForward, m_moveBackward,
            m_turnLeft || m_pivotTurnLeft,
            m_turnRight || m_pivotTurnRight,
            m_pivotTurnLeft || m_pivotTurnRight,
            scriptedRoll
                ? (scriptedReturn ? m_rollCaptureSign > 0.0f
                                  : m_rollCaptureSign < 0.0f)
                : m_rollLeft,
            scriptedRoll
                ? (scriptedReturn ? m_rollCaptureSign < 0.0f
                                  : m_rollCaptureSign > 0.0f)
                : m_rollRight,
            m_rollCaptureEnabled ? false : m_brake,
            m_assaultFire || m_debugAssaultFire,
            m_mortar);
#ifdef TANK_ENABLE_FLUID
        if (m_stageWaterCrossing && (m_trackedVehicleMode.HasStageWater() || m_stageWaterProfileDry))
        {
            Tank::Physics::TankInput input;
            input.throttle = 0.65f;
            m_trackedVehicleMode.Test().SetInput(input);
        }
#endif
        const int previousStep = m_trackedVehicleMode.TestState().stepIndex;
        timing.Phase(CpuPhase::Input) += ElapsedMs(modeStart);
        const auto stepStart = PerformanceClock::now();
        m_trackedVehicleMode.Step(m_sceneRenderer, m_cameraController);
        timing.Phase(CpuPhase::Simulation) = m_trackedVehicleMode.PhysicsStepTimeMs();
        timing.Phase(CpuPhase::SceneSync) = m_trackedVehicleMode.SceneUpdateTimeMs();
        timing.Phase(CpuPhase::Camera) = std::max(0.0f, ElapsedMs(stepStart) -
            timing.Phase(CpuPhase::Simulation) - timing.Phase(CpuPhase::SceneSync));
        if (m_trackedVehicleMode.TestState().stepIndex != previousStep)
        {
            m_captureSimulationSeconds += 1.0 / 60.0;
#ifdef TANK_ENABLE_FLUID
            if (m_wideSurface)
                UpdateWideWater();
#endif
        }
        if (m_rollCaptureEnabled)
        {
            if (scriptedRoll)
            {
                if (scriptedReturn)
                {
                    m_rollCaptureReturnIssued = true;
                }
                else
                {
                    ++m_rollCaptureIssuedRollCount;
                }
            }
            ++m_rollCaptureSimulationFrames;
        }
        if (m_cameraController.IsDebugSlot() &&
            m_cameraController.FollowEnabled() &&
            !m_cameraController.TankYawChaseEnabled())
        {
            if (Engine::CameraState* camera = ActiveCamera())
            {
                m_debugCameraController.SetObjectViewerState(
                    m_debugCameraController.ObjectViewerYaw(),
                    m_debugCameraController.ObjectViewerPitch(),
                    m_debugCameraController.ObjectViewerDistance(),
                    camera->gazePoint);
                ApplyActiveCameraScene();
            }
        }

    }
    const auto cameraStart = PerformanceClock::now();
    if (advanceSimulation)
    {
        if (m_appMode == AppMode::TopMenu || m_appMode == AppMode::MapEditor)
        {
            m_captureSimulationSeconds += 1.0 / 60.0;
        }
        if (Engine::CameraState* camera = ActiveCamera())
        {
            m_cameraController.UpdateTransition(TrackedVehicleMode::kPhysicsFixedDt, *camera);
            m_cameraController.UpdateSlotCache(*camera);
            ApplyActiveCameraScene();
        }
    }

    timing.Phase(CpuPhase::Camera) += ElapsedMs(cameraStart);
    const auto uiStart = PerformanceClock::now();
    UpdateUiFrame();
    PrepareGameViewport();
    timing.Phase(CpuPhase::Ui) = ElapsedMs(uiStart);

    // Schedule only after the host has published the scene pose for this frame.
    const auto captureStart = PerformanceClock::now();
    UpdateCaptureSession();
    timing.Phase(CpuPhase::Capture) = ElapsedMs(captureStart);
#ifdef TANK_ENABLE_FLUID
    if (m_trackedVehicleMode.HasStageWater())
    {
        m_sceneRenderer.EngineForDebugTools().SetWaterEffects(m_stageFoam, m_stageSplash);
        m_trackedVehicleMode.SetWaterPressureDebug(m_sceneRenderer, m_waterPressureDisplay.enabled,
            m_waterPressureDisplay.layer);
        m_trackedVehicleMode.SetWaterBedDebug(m_sceneRenderer,
            static_cast<Tank::App::StageWater::BedView>(m_waterBedDisplay.mode), m_waterBedDisplay.bounds);
        m_trackedVehicleMode.SetWaterBoundaryVelocityDebug(m_sceneRenderer, m_waterBoundaryVelocity);
        m_trackedVehicleMode.SetWaterPressureReactionDebug(m_sceneRenderer, m_waterPressureReaction);
    }
#endif
    const auto rendererStart = PerformanceClock::now();

    m_sceneRenderer.RunFrame(
        [this](ID3D12GraphicsCommandList* commandList)
        {
            m_imguiSystem.Render(commandList);
        });
    timing.Phase(CpuPhase::Renderer) = ElapsedMs(rendererStart);
    timing.renderer = m_sceneRenderer.CpuFrameTiming();
    ++m_captureRenderFrame;
    m_peakCpuFrameTimeMs = (std::max)(
        m_peakCpuFrameTimeMs,
        m_sceneRenderer.CpuFrameTimeMs());
    const float cpuFrameTimeMs = m_sceneRenderer.CpuFrameTimeMs();
    if (cpuFrameTimeMs > 0.0f)
    {
        m_cpuFrameTimeSamples[m_cpuFrameTimeSampleIndex] = cpuFrameTimeMs;
        m_cpuFrameTimeSampleIndex =
            (m_cpuFrameTimeSampleIndex + 1) % kFrameTimingSampleCount;
        m_cpuFrameTimeSamplesRecorded = (std::min)(
            m_cpuFrameTimeSamplesRecorded + 1,
            kFrameTimingSampleCount);
        if (m_cpuFrameTimeSamplesRecorded == kFrameTimingSampleCount &&
            m_cpuFrameTimeSampleIndex % 30 == 0)
        {
            std::array<float, kFrameTimingSampleCount> sorted =
                m_cpuFrameTimeSamples;
            std::sort(sorted.begin(), sorted.end());
            float sum = 0.0f;
            for (float sample : sorted)
            {
                sum += sample;
            }
            m_averageCpuFrameTimeMs =
                sum / static_cast<float>(kFrameTimingSampleCount);
            m_p95CpuFrameTimeMs = sorted[284];
            m_p99CpuFrameTimeMs = sorted[296];
        }
    }
    if (m_benchmarkMeasureFrames > 0)
    {
        ++m_benchmarkElapsedFrames;
        if (m_benchmarkElapsedFrames > m_benchmarkWarmupFrames)
        {
            m_benchmarkCpuFrameTimes.push_back(cpuFrameTimeMs);
            if (m_benchmarkCpuFrameTimes.size() >= m_benchmarkMeasureFrames)
            {
                FinishFrameBenchmark();
                PostQuitMessage(0);
            }
        }
    }
    const auto capturePollStart = PerformanceClock::now();
    UpdateScreenshotResult();

    CaptureRollTestFrame();

    if (m_autoCaptureFrameCount > 0)
    {
        m_autoFramesElapsed++;
        if (m_autoFramesElapsed >= m_autoCaptureFrameCount)
        {
#ifdef TANK_ENABLE_FLUID
            if (m_waterValidate && m_appMode == AppMode::WaterTest)
                m_waterTestMode.Pause();
            else if (m_waterValidate && m_appMode == AppMode::PhysicsTrackedVehicle &&
                m_trackedVehicleMode.HasStageWater())
                m_trackedVehicleMode.Paused() = true;
#endif
            RequestScreenshot();
            m_autoCaptureFrameCount = 0;
        }
    }

    if (m_quitAfterCapture && m_autoCaptureFrameCount == 0 &&
        m_screenshotStatus.find("Saved: ") == 0)
    {
#ifdef TANK_ENABLE_FLUID
        if (m_waterValidate && m_appMode == AppMode::WaterTest)
            PostQuitMessage(m_waterTestMode.WriteValidation(m_logFile) ? 0 : 1);
        else if (m_waterValidate && m_appMode == AppMode::PhysicsTrackedVehicle)
        {
            const auto position = m_trackedVehicleMode.TestState().bodyPosition;
            if (m_logFile)
                std::fprintf(m_logFile, "[STAGE WATER] map=%s hull=(%.3f, %.3f, %.3f)\n",
                    m_trackedVehicleMode.ActiveMapName().c_str(), position.x, position.y, position.z);
            PostQuitMessage(m_trackedVehicleMode.ReportStageWater(m_logFile) ? 0 : 1);
        }
        else
#endif
            PostQuitMessage(0);
    }
    if (m_rollCaptureEnabled &&
        m_rollCaptureRequestedFrames == m_rollCaptureFrameCount &&
        m_rollCaptureCompletedFrames == m_rollCaptureFrameCount)
    {
        PostQuitMessage(0);
    }

    if (m_logFile)
    {
        FlushD3d12DebugLog();
        LogFps(m_sceneRenderer.CpuFrameTimeMs());
    }
    timing.Phase(CpuPhase::Capture) += ElapsedMs(capturePollStart);
    std::vector<Tank::App::GpuCheckpoint> gpu;
    for (const auto& checkpoint : m_sceneRenderer.GetUiFrameContext().gpuCheckPoints)
        gpu.push_back({checkpoint.name, checkpoint.timeStamp});
    timing.gpu = Tank::App::ResolveGpuTiming(gpu);
    timing.FinishCpu(ElapsedMs(frameStart));
#ifdef TANK_ENABLE_FLUID
    if (m_stageWaterProfile && m_logFile && m_appMode == AppMode::PhysicsTrackedVehicle)
    {
        const auto& state = m_trackedVehicleMode.TestState();
        if (state.stepIndex != m_stageWaterProfileStep)
        {
            m_stageWaterProfileStep = state.stepIndex;
            if (m_stageWaterProfileAdapter && state.stepIndex % 15 == 0)
            {
                for (const auto group : {DXGI_MEMORY_SEGMENT_GROUP_LOCAL, DXGI_MEMORY_SEGMENT_GROUP_NON_LOCAL})
                {
                    DXGI_QUERY_VIDEO_MEMORY_INFO memory{};
                    if (SUCCEEDED(m_stageWaterProfileAdapter->QueryVideoMemoryInfo(0, group, &memory)))
                        std::fprintf(m_logFile, "[WATER VRAM] %d,%s,%llu,%llu\n", state.stepIndex,
                            group == DXGI_MEMORY_SEGMENT_GROUP_LOCAL ? "local" : "nonlocal",
                            static_cast<unsigned long long>(memory.CurrentUsage),
                            static_cast<unsigned long long>(memory.Budget));
                }
            }
            const auto& water = m_trackedVehicleMode.Water();
            const auto tick = water.LastTiming();
            std::fprintf(m_logFile, "[WATER TICK] %d,%s,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f\n",
                state.stepIndex, water.Active() ? water.LastPhase() : "dry", state.bodyPosition.x,
                timing.intervalMs, timing.Phase(CpuPhase::Simulation), tick.gpuMs, tick.fenceMs, tick.joltMs);
            if (m_waterPressureReaction)
            {
                if (const auto reaction = water.LastPressureReaction())
                {
                    const auto length = [](const DirectX::XMFLOAT3& v) { return std::hypot(v.x, v.y, v.z); };
                    std::fprintf(m_logFile, "[PIC REACTION] %d,%.3f,%.3f,%.3f,%.3f,%.6f,%.3f,%.0f\n",
                        state.stepIndex, length(reaction->rawForce), length(reaction->appliedForce),
                        length(reaction->rawTorque), length(reaction->appliedTorque), reaction->appliedScale,
                        reaction->maxAbsContactPressure, reaction->contactFaceSamples);
                    if (const auto& cell = reaction->peakCell)
                    {
                        std::fprintf(m_logFile, "[PIC PEAK CELL] %d,%u,%u,%u,%u,%.3f,%.3f,%.5f,%.5f,%u,%u,%u\n",
                            state.stepIndex, (*cell)[0], (*cell)[1], (*cell)[2], reaction->peakSubstep,
                            reaction->peakSignedPressure, reaction->peakDiagonal, reaction->peakDivergenceBefore,
                            reaction->peakDivergenceAfter, reaction->peakNeighborKinds,
                            reaction->peakConnectivity / 4, reaction->peakConnectivity % 4);
                    }
                }
            }
        }
        // Work-meter samples describe completed GPU frames and can arrive later than the host sample.
        const auto uiFrame = m_sceneRenderer.GetUiFrameContext();
        const auto& checkpoints = uiFrame.gpuCheckPoints;
        if (timing.gpu.available && !checkpoints.empty() &&
            checkpoints.front().frameId > m_stageWaterRendererFrame)
        {
            m_stageWaterRendererFrame = checkpoints.front().frameId;
            float waterMs = 0;
            float splashMs = 0;
            float wideMs = 0;
            for (const auto& pass : timing.gpu.passes)
            {
                if (pass.name == "Water splat and thickness" || pass.name == "Water depth filter" ||
                    pass.name == "Water HDR composite")
                    waterMs += pass.ms;
                else if (pass.name == "Water splash")
                    splashMs += pass.ms;
                else if (pass.name == "Wide water")
                    wideMs += pass.ms;
            }
            std::fprintf(m_logFile, "[WATER RENDER] %llu,%.4f,%.4f,%.4f,%.4f\n",
                static_cast<unsigned long long>(m_stageWaterRendererFrame), timing.gpu.totalMs, waterMs, splashMs, wideMs);
        }
    }
#endif
    m_performanceHistory.Add(std::move(timing));

}

void TankSandboxApp::FlushD3d12DebugLog()
{
    if (!m_logFile)
    {
        return;
    }

    if (!m_d3d12InfoQueue)
    {
        fprintf(m_logFile, "[STATUS] ID3D12InfoQueue is NULL - no D3D12 debug messages available\n");
        fflush(m_logFile);
        return;
    }

    const UINT64 count = m_d3d12InfoQueue->GetNumStoredMessages();
    for (UINT64 i = 0; i < count; i++)
    {
        SIZE_T len = 0;
        m_d3d12InfoQueue->GetMessage(static_cast<UINT>(i), nullptr, &len);
        std::vector<char> buf(len);
        D3D12_MESSAGE* msg = reinterpret_cast<D3D12_MESSAGE*>(buf.data());
        if (SUCCEEDED(m_d3d12InfoQueue->GetMessage(static_cast<UINT>(i), msg, &len)))
        {
            const char* severity = "INFO";
            switch (msg->Severity)
            {
            case D3D12_MESSAGE_SEVERITY_CORRUPTION: severity = "CORRUPTION"; break;
            case D3D12_MESSAGE_SEVERITY_ERROR:      severity = "ERROR";      break;
            case D3D12_MESSAGE_SEVERITY_WARNING:    severity = "WARNING";    break;
            case D3D12_MESSAGE_SEVERITY_INFO:       severity = "INFO";       break;
            case D3D12_MESSAGE_SEVERITY_MESSAGE:    severity = "MESSAGE";    break;
            }
            fprintf(m_logFile, "[%s] %s\n", severity, msg->pDescription);
        }
    }
    m_d3d12InfoQueue->ClearStoredMessages();
    fflush(m_logFile);
}

void TankSandboxApp::LogFps(float cpuFrameTimeMs)
{
    if (!m_logFile || cpuFrameTimeMs <= 0.0f)
    {
        return;
    }

    const UINT64 interval = m_commandLineOptions.logFpsInterval;
    if (interval == 0)
    {
        return;
    }

    m_fpsLogFrameCounter++;
    if (m_fpsLogFrameCounter % interval == 0)
    {
        fprintf(m_logFile, "[FPS] Frame %llu: %.1f FPS (%.2f ms)\n",
            static_cast<unsigned long long>(m_fpsLogFrameCounter),
            1000.0f / cpuFrameTimeMs,
            cpuFrameTimeMs);
        fflush(m_logFile);
    }
}

void TankSandboxApp::FinishFrameBenchmark()
{
    if (m_benchmarkCpuFrameTimes.empty() || m_benchmarkOutputPath.empty())
    {
        return;
    }

    std::vector<float> sorted = m_benchmarkCpuFrameTimes;
    std::sort(sorted.begin(), sorted.end());
    float sum = 0.0f;
    for (float sample : sorted)
    {
        sum += sample;
    }
    const auto percentile = [&sorted](float fraction)
    {
        const size_t index = (std::min)(
            static_cast<size_t>(fraction * static_cast<float>(sorted.size() - 1)),
            sorted.size() - 1);
        return sorted[index];
    };

    std::error_code errorCode;
    if (!m_benchmarkOutputPath.parent_path().empty())
    {
        std::filesystem::create_directories(
            m_benchmarkOutputPath.parent_path(),
            errorCode);
    }
    std::ofstream output(m_benchmarkOutputPath, std::ios::binary | std::ios::trunc);
    if (!output)
    {
        return;
    }
    output << "{\r\n"
           << "  \"frames\": " << sorted.size() << ",\r\n"
           << "  \"trackShoesEnabled\": "
           << (m_trackedVehicleMode.TrackShoeDisplay() ? "true" : "false") << ",\r\n"
           << "  \"shadowsEnabled\": "
           << (m_sceneRenderer.GetShadowSettings().enabled ? "true" : "false") << ",\r\n"
           << "  \"reflectionsEnabled\": "
           << (m_sceneRenderer.GetHybridReflectionSettings().enabled ? "true" : "false") << ",\r\n"
           << "  \"averageCpuFrameTimeMs\": " << sum / static_cast<float>(sorted.size()) << ",\r\n"
           << "  \"p95CpuFrameTimeMs\": " << percentile(0.95f) << ",\r\n"
           << "  \"p99CpuFrameTimeMs\": " << percentile(0.99f) << ",\r\n"
           << "  \"maximumCpuFrameTimeMs\": " << sorted.back() << ",\r\n"
           << "  \"physicsPeakTimeMs\": " << m_trackedVehicleMode.PhysicsStepPeakTimeMs() << ",\r\n"
           << "  \"sceneUpdatePeakTimeMs\": " << m_trackedVehicleMode.SceneUpdatePeakTimeMs() << "\r\n"
           << "}\r\n";
}

void TankSandboxApp::InitializeImGui()
{
    std::ifstream viewportInput(TANK_SOURCE_CONFIG_DIR "/game_viewport.json", std::ios::binary);
    if (viewportInput)
    {
        const std::string bytes(std::istreambuf_iterator<char>(viewportInput), {});
        if (!Tank::App::DeserializeGameViewport(bytes, m_gameViewport, m_gameViewportStatus))
            m_gameViewportStatus = "Viewport load failed: " + m_gameViewportStatus;
    }
    D3D12_DESCRIPTOR_HEAP_DESC heapDesc = {};
    heapDesc.NumDescriptors = kImGuiDescriptorCount;
    heapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
    heapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
    ThrowIfFailed(m_graphicsDevice.Device()->CreateDescriptorHeap(&heapDesc, IID_PPV_ARGS(&m_imguiHeap)));

    m_imguiSystem.Initialize(
        Win32Application::GetHwnd(),
        m_graphicsDevice,
        m_imguiHeap.Get(),
        2,
        kSwapChainFormat);

    // The sandbox's tuning help offers Japanese and English text. Prefer the
    // Windows Japanese UI font when available, while retaining ImGui's
    // default font as a fallback on systems where it is not installed.
    wchar_t windowsDirectory[MAX_PATH] = {};
    if (GetWindowsDirectoryW(windowsDirectory, MAX_PATH) > 0)
    {
        const std::filesystem::path japaneseFontPath =
            std::filesystem::path(windowsDirectory) / "Fonts" / "meiryo.ttc";
        if (std::filesystem::exists(japaneseFontPath))
        {
            ImGuiIO& io = ImGui::GetIO();
            ImFontConfig fontConfig = {};
            fontConfig.OversampleH = 1;
            fontConfig.OversampleV = 1;
            ImFont* japaneseFont = io.Fonts->AddFontFromFileTTF(
                japaneseFontPath.string().c_str(),
                18.0f,
                &fontConfig,
                io.Fonts->GetGlyphRangesJapanese());
            if (japaneseFont != nullptr)
            {
                io.FontDefault = japaneseFont;
                ImGui_ImplDX12_InvalidateDeviceObjects();
                ImGui_ImplDX12_CreateDeviceObjects();
            }
        }
    }
}

bool TankSandboxApp::GameViewportContains(int x, int y) const
{
    return m_appMode != AppMode::PhysicsTrackedVehicle ||
        Tank::App::ResolveGameViewport(m_gameViewport, m_windowInfo.width, m_windowInfo.height).Contains(float(x), float(y));
}

void TankSandboxApp::DrawGameViewportControls()
{
    const auto before = m_gameViewport;
    ImGui::Checkbox("Custom game viewport", &m_gameViewport.enabled);
    ImGui::BeginDisabled(!m_gameViewport.enabled);
    ImGui::TextWrapped("Size uses window fractions (0-1). Manual position uses a top-left origin; overflow is clipped.");
    ImGui::Combo("Aspect ratio", &m_gameViewport.aspect, "Free rectangle\0" "16:9\0" "4:3\0" "21:9\0" "3:4\0");
    ImGui::Combo("Alignment", &m_gameViewport.alignment, "Manual\0Centering\0Left Top\0");
    ImGui::BeginDisabled(m_gameViewport.alignment != 0);
    ImGuiWidgets::SliderFloatWithControls("Position X", &m_gameViewport.x, 0, 1, 0.01f, 0, "%.3f", ImGuiSliderFlags_AlwaysClamp);
    ImGuiWidgets::SliderFloatWithControls("Position Y", &m_gameViewport.y, 0, 1, 0.01f, 0, "%.3f", ImGuiSliderFlags_AlwaysClamp);
    ImGui::EndDisabled();
    ImGuiWidgets::SliderFloatWithControls("Width", &m_gameViewport.width, 0, 1, 0.01f, 1, "%.3f", ImGuiSliderFlags_AlwaysClamp);
    ImGuiWidgets::SliderFloatWithControls("Height", &m_gameViewport.height, 0, 1, 0.01f, 1, "%.3f", ImGuiSliderFlags_AlwaysClamp);
    // Keep a valid one-pixel viewport even at a zero-width slider endpoint.
    m_gameViewport.width = std::max(m_gameViewport.width, 1.0f / std::max(1u, m_windowInfo.width));
    m_gameViewport.height = std::max(m_gameViewport.height, 1.0f / std::max(1u, m_windowInfo.height));
    ImGui::EndDisabled();
    if (ImGui::Button("Reset viewport")) m_gameViewport = {};
    if (ImGui::Button("Save Viewport"))
    {
        const std::filesystem::path path = TANK_SOURCE_CONFIG_DIR "/game_viewport.json";
        auto temporary = path; temporary += ".tmp";
        std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
        const auto json = Tank::App::SerializeGameViewport(m_gameViewport);
        for (char c : json) {if (c == '\n') output.put('\r'); output.put(c);}
        output << "\r\n"; output.close();
        if (output && MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            m_gameViewportStatus = "Saved Config/game_viewport.json";
        else m_gameViewportStatus = "Could not save viewport settings";
    }
    ImGui::SameLine();
    if (ImGui::Button("Load Viewport"))
    {
        std::ifstream input(TANK_SOURCE_CONFIG_DIR "/game_viewport.json", std::ios::binary);
        const std::string bytes(std::istreambuf_iterator<char>(input), {});
        if (!input || !Tank::App::DeserializeGameViewport(bytes, m_gameViewport, m_gameViewportStatus))
            m_gameViewportStatus = "Viewport load failed: " + m_gameViewportStatus;
        else m_gameViewportStatus = "Loaded viewport settings";
    }
    m_trackedVehicleMode.SettingsUndo().ObserveExternal(before, m_gameViewport, ImGui::GetActiveID(),
        [this](const auto& value) {m_gameViewport = value;}, "Game viewport edit");
    ImGui::TextWrapped("%s", m_gameViewportStatus.c_str());
    const auto frame = m_sceneRenderer.GetUiFrameContext();
    ImGui::Text("Scene output: %u x %u / Internal buffers: %u x %u",
        frame.outputWidth, frame.outputHeight, frame.renderWidth, frame.renderHeight);
    ImGui::TextDisabled("Global game display setting; independent of camera slots. Save Viewport persists it.");
}

void TankSandboxApp::DumpPerformanceReport(const Tank::App::PerformanceSummary& summary)
{
    Tank::App::PerformanceReportContext context;
    switch (m_appMode)
    {
    case AppMode::TopMenu: context.mode = "Top Menu"; break;
    case AppMode::MapEditor: context.mode = "Map Editor"; break;
#ifdef TANK_ENABLE_FLUID
    case AppMode::WaterTest: context.mode = "Water Tank Test"; break;
#endif
    case AppMode::PhysicsBoxDrop:
        context.mode = "Box Drop"; context.paused = m_boxDropMode.Paused() ? "yes" : "no"; break;
    case AppMode::PhysicsTrackedVehicle:
        context.mode = "Tracked Vehicle"; context.map = m_trackedVehicleMode.ActiveMapName();
        context.paused = m_trackedVehicleMode.Paused() ? "yes" : "no"; break;
    }
#ifdef _DEBUG
    context.build = "Debug";
#else
    context.build = "Non-Debug";
#endif
    const wchar_t* adapter = m_graphicsDevice.AdapterDescription().Description;
    const int bytes = WideCharToMultiByte(CP_UTF8, 0, adapter, -1, nullptr, 0, nullptr, nullptr);
    if (bytes > 1)
    {
        context.adapter.resize(static_cast<size_t>(bytes));
        if (WideCharToMultiByte(CP_UTF8, 0, adapter, -1, context.adapter.data(), bytes, nullptr, nullptr) > 0)
            context.adapter.pop_back();
        else context.adapter = "unknown";
    }
    switch (m_sceneRenderer.GetRenderingPath())
    {
    case RtPbrSurveyEngine::RenderingPath::Forward: context.renderingPath = "Forward"; break;
    case RtPbrSurveyEngine::RenderingPath::Deferred: context.renderingPath = "Deferred"; break;
    case RtPbrSurveyEngine::RenderingPath::PathTracing: context.renderingPath = "Path Tracing"; break;
    }
    const auto renderView = m_sceneRenderer.GetRenderViewMode();
    context.renderView = renderView == RtPbrSurveyEngine::RenderViewMode::LightPass
        ? "LightPass" : "Debug view " + std::to_string(static_cast<int>(renderView));
    context.vSync = m_sceneRenderer.EngineForDebugTools().VSyncEnabled();
    context.hybridReflection = m_sceneRenderer.GetHybridReflectionSettings().enabled;
    context.shadows = m_sceneRenderer.GetShadowSettings().enabled;
    const auto& upscaler = m_sceneRenderer.GetTemporalUpscalerSettings();
    context.upscalerEnabled = upscaler.enabled;
    context.upscalerBackend = upscaler.backend == Engine::TemporalUpscalerBackend::Streamline ? "Streamline" : "None";
    switch (upscaler.qualityMode)
    {
    case Engine::TemporalUpscalerQualityMode::Native: context.upscalerQuality = "Native / DLAA"; break;
    case Engine::TemporalUpscalerQualityMode::Quality: context.upscalerQuality = "Quality"; break;
    case Engine::TemporalUpscalerQualityMode::Balanced: context.upscalerQuality = "Balanced"; break;
    case Engine::TemporalUpscalerQualityMode::Performance: context.upscalerQuality = "Performance"; break;
    case Engine::TemporalUpscalerQualityMode::UltraPerformance: context.upscalerQuality = "Ultra Performance"; break;
    }
    const auto renderer = m_sceneRenderer.GetUiFrameContext();
    context.upscalerAvailable = renderer.temporalUpscalerAvailable;
    context.upscalerOutputAvailable = renderer.temporalUpscalerOutputAvailable;
    if (renderer.temporalUpscalerStatusText) context.upscalerStatus = renderer.temporalUpscalerStatusText;
    context.windowWidth = static_cast<int>(m_windowInfo.width);
    context.windowHeight = static_cast<int>(m_windowInfo.height);
    context.viewportEnabled = m_appMode == AppMode::PhysicsTrackedVehicle && m_gameViewport.enabled;
    const auto rect = context.viewportEnabled
        ? Tank::App::ResolveGameViewport(m_gameViewport, context.windowWidth, context.windowHeight)
        : Tank::App::GameViewportRect{0, 0, context.windowWidth, context.windowHeight};
    context.viewportX = rect.x; context.viewportY = rect.y;
    context.viewportWidth = rect.width; context.viewportHeight = rect.height;
    context.outputWidth = renderer.outputWidth; context.outputHeight = renderer.outputHeight;
    context.renderWidth = renderer.renderWidth; context.renderHeight = renderer.renderHeight;

    const std::string report = Tank::App::FormatPerformanceReport(summary, context);
    // One physical line per entry avoids the log buffer's per-entry length cap.
    Tank::App::ForEachPerformanceReportLine(report, [](const std::string& line)
    {
        Tank::Diagnostics::Write(Tank::Diagnostics::LogLevel::Info, "Performance", line);
    });
    // Also support a parent console with redirected stdout. Output and clipboard work without a console.
    if (_fileno(stdout) >= 0)
    {
        std::fwrite(report.data(), 1, report.size(), stdout);
        std::fflush(stdout);
    }
    ImGui::SetClipboardText(report.c_str());
}

void TankSandboxApp::PrepareGameViewport()
{
#ifdef TANK_ENABLE_FLUID
    if (m_stageWaterCrossing && m_appMode == AppMode::PhysicsTrackedVehicle &&
        (m_trackedVehicleMode.HasStageWater() || m_stageWaterProfileDry))
    {
        m_sceneRenderer.SetSceneViewport(0, 0, 0, 0);
        return;
    }
#endif
    if (m_appMode == AppMode::PhysicsTrackedVehicle && m_gameViewport.enabled)
    {
        const auto rect = Tank::App::ResolveGameViewport(m_gameViewport, m_windowInfo.width, m_windowInfo.height);
        m_sceneRenderer.SetSceneViewport(rect.x, rect.y, rect.width, rect.height);
    }
    else
    {
        m_sceneRenderer.SetSceneViewport(0, 0, 0, 0);
    }
}

void TankSandboxApp::UpdateUiFrame()
{
    m_imguiSystem.BeginFrame();
    if (m_toolUiVisible)
    {
        DrawToolUi();
        if (m_performanceMeterVisible) Ui::DrawPerformancePanel(m_performanceHistory,
                    [this](const auto& summary) { DumpPerformanceReport(summary); });
        m_outputPanel.Draw(m_appMode == AppMode::PhysicsTrackedVehicle &&
            m_trackedVehicleMode.MapCleared());
    }

    if (m_appMode == AppMode::MapEditor)
    {
        DrawCaptureRoiOverlay();
        m_imguiSystem.EndFrame();
        PersistUiLayoutSettingsIfChanged();
        return;
    }

    const ImGuiViewport* viewport = ImGui::GetMainViewport();

    m_cameraPanelCtx.settingsUndo = m_appMode == AppMode::PhysicsTrackedVehicle ? &m_trackedVehicleMode.SettingsUndo() : nullptr;
    m_cameraPanelCtx.drawGameViewportControls = [this] { DrawGameViewportControls(); };
    m_cameraPanelCtx.camera = ActiveCamera();
    m_cameraPanelCtx.trackedVehicleActive = (m_appMode == AppMode::PhysicsTrackedVehicle);
    m_cameraPanelCtx.vehicleState = &m_trackedVehicleMode.TestState();
    m_cameraPanelCtx.vehicleScene = &m_trackedVehicleMode.GetScene();

    if (Tank::App::ShouldDrawToolWindow(m_toolUiVisible, m_cameraWindowVisible))
    {
        ImGui::SetNextWindowPos(ImVec2(viewport->Size.x - 950, 10), ImGuiCond_FirstUseEver);
        Ui::DrawCameraPanel(m_cameraPanelCtx);
    }

    if (Tank::App::ShouldDrawToolWindow(m_toolUiVisible, m_renderSettingsWindowVisible))
    {
        const RtPbrSurvey::SceneRenderer::UiFrameContext frameContext =
            m_sceneRenderer.GetUiFrameContext();
        m_rendererPanelCtx.rendererFrameIndex = frameContext.frameIndex;
        m_rendererPanelCtx.rendererCpuFrameTimeMs = frameContext.cpuFrameTime;

        // Tank owns this host window and its fixed controls. RtPbrSurvey owns
        // the child region's renderer diagnostics and settings.
        ImGui::SetNextWindowPos(ImVec2(viewport->Size.x - 430, 10), ImGuiCond_FirstUseEver);
        Ui::DrawRendererSettingsPanel(m_rendererPanelCtx);
        RtPbrSurvey::SceneRendererDebugUi::DrawAuxiliaryWindows(m_sceneRenderer);
    }

    DrawCaptureRoiOverlay();
    m_imguiSystem.EndFrame();
    PersistUiLayoutSettingsIfChanged();
}

void TankSandboxApp::RequestScreenshot()
{
    if (RtPbrSurvey::CaptureSessionUi::IsActive(m_sceneRenderer.GetCaptureSessionStatus()))
    {
        m_screenshotStatus = "Stop the capture session before taking a screenshot.";
        return;
    }
    SYSTEMTIME localTime = {};
    GetLocalTime(&localTime);

    wchar_t fileName[64] = {};
    swprintf_s(
        fileName,
        L"TankSandbox_%04u-%02u-%02u_%02u%02u%02u.png",
        localTime.wYear,
        localTime.wMonth,
        localTime.wDay,
        localTime.wHour,
        localTime.wMinute,
        localTime.wSecond);

    wchar_t executablePath[MAX_PATH] = {};
    const DWORD executablePathLength = GetModuleFileNameW(nullptr, executablePath, MAX_PATH);
    if (executablePathLength == 0 || executablePathLength == MAX_PATH)
    {
        m_screenshotStatus = "Capture failed: cannot resolve executable path";
        return;
    }

    const std::filesystem::path path =
        std::filesystem::path(executablePath).parent_path() / "Screenshots" / fileName;
    RequestScreenshot(path);
    m_screenshotStatus = "Capture requested: " + path.string();
}

void TankSandboxApp::RequestScreenshot(const std::filesystem::path& path)
{
    m_sceneRenderer.RequestScreenshot({ path });
    ++m_legacyScreenshotsPending;
}

void TankSandboxApp::UpdateScreenshotResult()
{
    if (m_legacyScreenshotsPending == 0)
    {
        return;
    }
    const std::optional<RtPbrSurvey::ScreenshotResult> result = m_sceneRenderer.ConsumeScreenshotResult();
    if (!result)
    {
        return;
    }
    --m_legacyScreenshotsPending;

    if (result->succeeded)
    {
        m_screenshotStatus = "Saved: " + result->path.string();
        if (m_rollCaptureEnabled &&
            result->path.filename().string().starts_with("roll_"))
        {
            ++m_rollCaptureCompletedFrames;
        }
    }
    else
    {
        m_screenshotStatus = "Capture failed: " + result->error;
    }
}

void TankSandboxApp::CaptureRollTestFrame()
{
    if (!m_rollCaptureEnabled ||
        m_rollCaptureSimulationFrames < m_rollCaptureWarmupFrames ||
        m_rollCaptureRequestedFrames >= m_rollCaptureFrameCount ||
        (m_rollCaptureSimulationFrames - m_rollCaptureWarmupFrames) %
            m_rollCaptureIntervalFrames != 0)
    {
        return;
    }

    if (!m_rollCaptureInitialized)
    {
        m_rollCaptureDirectory = std::filesystem::absolute(m_rollCaptureDirectory);
        std::filesystem::create_directories(m_rollCaptureDirectory);
        std::ofstream trace(m_rollCaptureDirectory / "trace.csv", std::ios::trunc);
        trace << "frame,x,y,z,qx,qy,qz,qw,rollSign,phase\n";
        m_rollCaptureInitialized = true;
    }

    const auto& state = m_trackedVehicleMode.TestState();
    {
        std::ofstream trace(m_rollCaptureDirectory / "trace.csv", std::ios::app);
        trace << m_rollCaptureRequestedFrames << ',' << state.bodyPosition.x << ','
            << state.bodyPosition.y << ',' << state.bodyPosition.z << ','
            << state.bodyRotation.x << ',' << state.bodyRotation.y << ','
            << state.bodyRotation.z << ',' << state.bodyRotation.w << ','
            << m_rollCaptureSign << ',' << static_cast<int>(state.rollingPhase) << '\n';
    }

    wchar_t fileName[32] = {};
    swprintf_s(fileName, L"roll_%03llu.png",
        static_cast<unsigned long long>(m_rollCaptureRequestedFrames));
    RequestScreenshot(m_rollCaptureDirectory / fileName);
    ++m_rollCaptureRequestedFrames;
}

bool TankSandboxApp::SaveRendererSettings()
{
    const std::filesystem::path path(kRendererSettingsPath);
    std::error_code errorCode;
    std::filesystem::create_directories(path.parent_path(), errorCode);
    if (errorCode)
    {
        m_rendererSettingsStatus = "Save failed: " + errorCode.message();
        return false;
    }

    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output)
    {
        m_rendererSettingsStatus = "Save failed: cannot open file";
        return false;
    }

    output << RtPbrSurvey::SerializeSceneRendererSettings(m_sceneRenderer.CaptureSettings());
    if (!output)
    {
        m_rendererSettingsStatus = "Save failed: cannot write file";
        return false;
    }

    m_rendererSettingsStatus = "Saved";
    return true;
}

bool TankSandboxApp::LoadRendererSettings()
{
    std::ifstream input(kRendererSettingsPath, std::ios::binary);
    if (!input)
    {
        m_rendererSettingsStatus =
            "No saved settings: " +
            std::filesystem::absolute(kRendererSettingsPath).string();
        return false;
    }

    const std::string json((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
    RtPbrSurvey::SceneRendererSettings settings = m_sceneRenderer.CaptureSettings();
    std::string error;
    if (!RtPbrSurvey::DeserializeSceneRendererSettings(json, settings, &error))
    {
        m_rendererSettingsStatus = "Load failed: " + error;
        return false;
    }

    m_sceneRenderer.ApplySettings(settings);
    m_environmentMappingUi.lighting = m_sceneRenderer.GetLightingParams();
    m_environmentMappingUi.iblEnabled =
        m_environmentMappingUi.lighting.diffuseIblEnabled ||
        m_environmentMappingUi.lighting.specularIblEnabled;
    m_rendererSettingsStatus = "Loaded";
    return true;
}

void TankSandboxApp::ResetRendererSettings()
{
    m_sceneRenderer.ApplySettings(m_defaultRendererSettings);
    m_environmentMappingUi.lighting = m_sceneRenderer.GetLightingParams();
    m_environmentMappingUi.iblEnabled =
        m_environmentMappingUi.lighting.diffuseIblEnabled ||
        m_environmentMappingUi.lighting.specularIblEnabled;
    m_rendererSettingsStatus = "Reset to Tank defaults";
}

Tank::App::UiLayoutSettings TankSandboxApp::CaptureUiLayoutSettings()
{
    return {
        m_cameraWindowVisible,
        m_trackedVehicleMode.TelemetryWindowVisible(),
        m_trackedVehicleMode.RollingParametersWindowVisible(),
        m_trackedVehicleMode.GamepadInputWindowVisible(),
        m_renderSettingsWindowVisible,
        m_outputPanel.open,
        m_trackedVehicleMode.RollingCheatWindowVisible(),
        m_trackedVehicleMode.RollingCheatFontScale(),
        m_performanceMeterVisible,
    };
}

void TankSandboxApp::ApplyUiLayoutSettings(const Tank::App::UiLayoutSettings& settings)
{
    m_cameraWindowVisible = settings.cameraWindowVisible;
    m_performanceMeterVisible = settings.performanceMeterVisible;
    m_trackedVehicleMode.TelemetryWindowVisible() = settings.telemetryWindowVisible;
    m_trackedVehicleMode.RollingParametersWindowVisible() = settings.rollingParametersWindowVisible;
    m_trackedVehicleMode.GamepadInputWindowVisible() = settings.gamepadInputWindowVisible;
    m_renderSettingsWindowVisible = settings.renderSettingsWindowVisible;
    m_outputPanel.open = settings.outputWindowVisible;
    m_trackedVehicleMode.RollingCheatWindowVisible() = settings.rollingCheatWindowVisible;
    m_trackedVehicleMode.RollingCheatFontScale() = settings.rollingCheatFontScale;
}

void TankSandboxApp::LoadUiLayoutSettings()
{
    Tank::App::UiLayoutSettings settings = CaptureUiLayoutSettings();
    Tank::App::UiLayoutSettingsStore store(TANK_SOURCE_CONFIG_DIR);
    std::string status;
    if (store.Read(settings, status))
    {
        ApplyUiLayoutSettings(settings);
    }
}

void TankSandboxApp::SaveUiLayoutSettings()
{
    // Automated capture must not rewrite the user's interactive window layout.
    if (m_cliCaptureConfig)
    {
        return;
    }
    const Tank::App::UiLayoutSettings settings = CaptureUiLayoutSettings();
    Tank::App::UiLayoutSettingsStore store(TANK_SOURCE_CONFIG_DIR);
    std::string status;
    if (store.Write(settings, status))
    {
        m_lastSavedUiLayoutSettings = settings;
    }
    else
    {
        Tank::Diagnostics::Write(
            Tank::Diagnostics::LogLevel::Warning,
            "UI",
            status);
    }
}

void TankSandboxApp::PersistUiLayoutSettingsIfChanged()
{
    if (CaptureUiLayoutSettings() != m_lastSavedUiLayoutSettings)
    {
        SaveUiLayoutSettings();
    }
}

bool TankSandboxApp::SaveCameraSettings()
{
    Engine::CameraState* camera = ActiveCamera();
    if (camera == nullptr)
    {
        return false;
    }
    const Tank::Rendering::CameraSettings settings =
        m_cameraController.CaptureSettings(*camera, m_cameraController.FollowEnabled());

    Tank::App::CameraSettingsStore store(
        m_cameraController.SelectedSlot(),
        TANK_SOURCE_CONFIG_DIR);
    std::string writeStatus;
    if (!store.Write(settings, writeStatus))
    {
        return false;
    }
    m_cameraController.SetSlotSettings(
        m_cameraController.SelectedSlot(),
        settings);
    return true;
}

bool TankSandboxApp::LoadCameraSettings()
{
    Engine::CameraState* camera = ActiveCamera();
    if (camera == nullptr)
    {
        return false;
    }

    if (m_cameraController.IsDebugSlot() && m_appMode == AppMode::PhysicsTrackedVehicle)
    {
        const Tank::Physics::TrackedVehicleTestState& state = m_trackedVehicleMode.TestState();
        ActivateOrbitCamera(m_trackedVehicleMode.GetScene(),
            { state.bodyPosition.x, state.bodyPosition.y + 0.5f, state.bodyPosition.z });
        return true;
    }

    if (!m_cameraController.EnsureSlotLoaded(
        m_cameraController.SelectedSlot()))
    {
        return false;
    }
    const Tank::Rendering::CameraSettings* cached =
        m_cameraController.GetCachedSettings();
    if (cached == nullptr)
    {
        return false;
    }
    m_cameraController.SetTankYawChaseEnabled(
        !m_cameraController.IsDebugSlot());
    m_cameraController.ApplySettings(*cached, true, *camera);
    return true;
}

void TankSandboxApp::DrawToolUi()
{
    switch (m_appMode)
    {
    case AppMode::TopMenu:
        DrawTopMenuUi();
        break;
    case AppMode::MapEditor:
    {
        ImGuizmo::BeginFrame();
        m_mapEditorMode.SetAssetValidator([this](const std::filesystem::path& path,
            const Tank::Map::GltfRoles& roles, std::string& error)
            { return m_mapEditorScenePresenter.ValidateVisualAsset(path, roles, error); });
        const bool leaveMapEditor = m_mapEditorMode.DrawUi(Win32Application::GetHwnd(), &m_outputPanel.open);
        if (!leaveMapEditor)
        {
            if (m_mapEditorMode.IsMapOpen())
            {
                bool cameraOpen = m_mapEditorMode.CameraWindowVisible();
                if (Ui::DrawMapEditorCameraWindow(m_mapEditorScenePresenter.GetScene().camera,
                        m_debugCameraController, cameraOpen, [this]() {m_mapEditorMode.RequestFocusSelected();},
                        [this](const auto& before, const auto& after)
                        {
                            m_mapEditorMode.ObserveViewEdit(before, after, ImGui::GetActiveID(),
                                [this](const auto& value)
                                {
                                    Ui::RestoreEditorCamera(value, m_mapEditorScenePresenter.GetScene().camera, m_debugCameraController);
                                    ApplyActiveCameraScene();
                                }, "Editor camera settings");
                        }))
                    ApplyActiveCameraScene();
                m_mapEditorMode.SetCameraWindowVisible(cameraOpen);
                const auto& io = ImGui::GetIO();
                if (!io.WantTextInput && !ImGui::IsAnyItemActive() && !io.KeyCtrl && !io.KeyAlt && !io.KeySuper &&
                    !ImGuizmo::IsUsingAny() && !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel) &&
                    ImGui::IsKeyPressed(ImGuiKey_F, false)) m_mapEditorMode.RequestFocusSelected();
            }
            if (const auto water = m_mapEditorMode.ConsumeWideWaterFocusRequest())
            {
                auto& camera = m_mapEditorScenePresenter.GetScene().camera;
                const auto before = Ui::CaptureEditorCamera(camera, m_debugCameraController);
                const float radius = water->shape == Tank::Map::WideWaterShape::Ellipse
                    ? std::max(water->halfSizeXZ[0], water->halfSizeXZ[1])
                    : std::hypot(water->halfSizeXZ[0], water->halfSizeXZ[1]);
                if (std::isfinite(radius))
                {
                    Tank::App::FocusEditorCamera(camera,
                        {water->centerXZ[0], water->surfaceY, water->centerXZ[1]}, radius, m_windowInfo.aspectRatio);
                    const auto after = Ui::CaptureEditorCamera(camera, m_debugCameraController);
                    const auto restore = [this](const auto& value)
                    {
                        Ui::RestoreEditorCamera(value, m_mapEditorScenePresenter.GetScene().camera, m_debugCameraController);
                        ApplyActiveCameraScene();
                    };
                    restore(after);
                    m_mapEditorMode.ObserveViewEdit(before, after, 0, restore, "Focus wide water");
                }
            }
            m_mapEditorMode.DrawWideWaterOutline(m_mapEditorScenePresenter.GetScene().camera);
            m_mapEditorMode.DrawPlacementGizmo(m_mapEditorScenePresenter.GetScene().camera,
                m_windowInfo.aspectRatio);
            if (m_mapEditorMode.PlacementGizmoCapturesMouse())
                m_debugCameraController.ResetInputState();
            m_mapEditorMode.UpdateViewportPicking([this](float x, float y)
            {
                const auto* viewport = ImGui::GetMainViewport();
                return m_mapEditorScenePresenter.PickScreen(x, y, viewport->Size.x, viewport->Size.y);
            }, [this](const Tank::Map::TerrainPatch& terrain, float x, float y)
            {
                const auto* viewport = ImGui::GetMainViewport();
                return m_mapEditorScenePresenter.PickTerrainScreen(terrain, x, y, viewport->Size.x, viewport->Size.y);
            }, [this](float x0,float y0,float x1,float y1)
            {
                const auto* viewport=ImGui::GetMainViewport();
                return m_mapEditorScenePresenter.PickRectangle(x0,y0,x1,y1,viewport->Size.x,viewport->Size.y);
            });
            m_mapEditorMode.DrawTerrainBrushOutline(m_mapEditorScenePresenter.GetScene().camera);
        }
        if (leaveMapEditor)
        {
            m_mapEditorMode.ConsumeClosedMapFolder();
            ReloadCustomMaps();
            m_sceneRenderer.SetProceduralGridSettings({});
            m_mapEditorScenePresenter.Clear();
            m_sceneRenderer.SetScene(Engine::Scene{});
            m_appMode = AppMode::TopMenu;
        }
        else if (m_mapEditorMode.ConsumeApplicationExitApproval())
        {
            m_windowCloseApproved = true;
            PostMessageW(Win32Application::GetHwnd(), WM_CLOSE, 0, 0);
        }
        else if (m_mapEditorMode.ConsumeSceneReloadRequest())
        {
            const bool focusSelected = m_mapEditorMode.ConsumeFocusSelectedRequest();
            const Tank::Map::MapFolder& map = m_mapEditorMode.Map();
            if (map.IsOpen())
            {
                const Engine::Scene& previousScene = m_mapEditorScenePresenter.GetScene();
                const bool preserveCamera = !previousScene.instances.empty();
                const Engine::CameraState previousCamera = previousScene.camera;
                std::string error;
                const Tank::Rendering::MapEditorGridSettings grid = {
                    m_mapEditorMode.GridSpacingMeters(),
                    m_mapEditorMode.GridHalfCellCount(),
                    m_mapEditorMode.GridLineWidthMeters(),
                    m_mapEditorMode.GridVisible() && !m_mapEditorMode.UsesGpuGrid() };
                const Tank::Rendering::MapEditorPreviewSettings preview = {
                    m_mapEditorMode.SelectedInstanceId(), m_mapEditorMode.HiddenInstanceIds(),
                    m_mapEditorMode.ShowVisualMeshes(), m_mapEditorMode.ShowHitMeshes(),
                    m_mapEditorMode.VisualMeshColor(), m_mapEditorMode.SelectedEnemyId(),
                    m_mapEditorMode.SelectedTreeNodeId(), m_mapEditorMode.SelectedNodeIds() };
                if (m_mapEditorScenePresenter.Rebuild(
                    map.Folder(), map.Document(), grid, preview, error))
                {
                    Engine::Scene& scene = m_mapEditorScenePresenter.GetScene();
                    if (preserveCamera)
                        scene.camera = previousCamera;
                    DirectX::XMFLOAT3 cameraPivot = scene.camera.gazePoint;
                    if (focusSelected)
                    {
                        if (const auto& target = m_mapEditorScenePresenter.SelectedFocusTarget())
                        {
                            Tank::App::FocusEditorCamera(scene.camera, target->center, target->radius, m_windowInfo.aspectRatio);
                            cameraPivot = scene.camera.gazePoint;
                        }
                    }
                    m_sceneRenderer.SetScene(scene);
                    m_sceneRenderer.ReloadSceneResources(scene);
                    m_sceneRenderer.SetDisplayInstanceCount(
                        static_cast<int>(scene.instances.size()));
                    Engine::ProceduralGridDesc gpuGrid;
                    gpuGrid.enabled = m_mapEditorMode.GridVisible() && m_mapEditorMode.UsesGpuGrid();
                    gpuGrid.xzPlane = true;
                    gpuGrid.origin[1] = 0.002f;
                    gpuGrid.spacing = grid.spacingMeters;
                    gpuGrid.halfExtent = static_cast<unsigned int>(grid.halfCellCount);
                    m_sceneRenderer.SetProceduralGridSettings(gpuGrid);
                    const auto editorCamera = scene.camera;
                    ActivateOrbitCamera(scene, cameraPivot);
                    scene.camera = editorCamera;
                    ApplyActiveCameraScene();
                    m_mapEditorMode.SetPreviewWarning(m_mapEditorScenePresenter.Warning());
                }
                else
                {
                    m_mapEditorMode.SetPreviewError(error);
                }
            }
            else
            {
                m_sceneRenderer.SetProceduralGridSettings({});
                m_mapEditorScenePresenter.Clear();
                m_sceneRenderer.SetScene(Engine::Scene{});
                m_sceneRenderer.SetDisplayInstanceCount(0);
            }
        }
        break;
    }
    case AppMode::PhysicsBoxDrop:
        m_boxDropMode.DrawUi(m_sceneRenderer, m_sceneRenderer.CpuFrameTimeMs());
        break;
#ifdef TANK_ENABLE_FLUID
    case AppMode::WaterTest:
        m_waterTestMode.DrawUi(m_sceneRenderer);
        break;
#endif
    case AppMode::PhysicsTrackedVehicle:
        {
#ifdef TANK_ENABLE_FLUID
            if (m_trackedVehicleMode.HasStageWater())
            {
                const ImGuiViewport* viewport = ImGui::GetMainViewport();
                ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + viewport->WorkSize.x - 20.0f,
                    viewport->WorkPos.y + 24.0f), ImGuiCond_Appearing, ImVec2(1.0f, 0.0f));
                if (ImGui::Begin("Water Effects", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
                {
                    ImGui::Checkbox("Foam", &m_stageFoam);
                    ImGui::Checkbox("Splash", &m_stageSplash);
                    const auto before = m_waterPressureDisplay;
                    const bool toggled = ImGui::Checkbox("PIC Pressure", &m_waterPressureDisplay.enabled);
                    if (m_waterPressureDisplay.enabled)
                    {
                        const int maxLayer = m_trackedVehicleMode.Water().PressureLayerCount() - 1;
                        int layer = std::clamp(m_waterPressureDisplay.layer, -1, maxLayer);
                        if (ImGui::SliderInt("Pressure Y layer", &layer, -1, maxLayer,
                            layer < 0 ? "All" : "%d"))
                            m_waterPressureDisplay.layer = layer;
                        ImGui::TextUnformatted("Blue: negative  |  Gray: zero  |  Orange: positive");
                    }
                    m_trackedVehicleMode.SettingsUndo().ObserveExternal(before, m_waterPressureDisplay,
                        toggled ? 0 : ImGui::GetActiveID(),
                        [this](const auto& state) { m_waterPressureDisplay = state; }, "PIC pressure display");
                    const auto bedBefore = m_waterBedDisplay;
                    ImGui::Combo("PIC bed", &m_waterBedDisplay.mode, "Off\0Elevation\0Water depth\0");
                    ImGui::Checkbox("PIC grid bounds", &m_waterBedDisplay.bounds);
                    if (m_waterBedDisplay.mode == 1)
                        ImGui::TextUnformatted("Blue: low bed  |  Orange: high bed");
                    else if (m_waterBedDisplay.mode == 2)
                        ImGui::TextUnformatted("Tan: dry  |  Cyan: shallow  |  Blue: deep");
                    m_trackedVehicleMode.SettingsUndo().ObserveExternal(bedBefore, m_waterBedDisplay, 0,
                        [this](const auto& state) { m_waterBedDisplay = state; }, "PIC bed display");
                    const bool boundaryBefore = m_waterBoundaryVelocity;
                    if (ImGui::Checkbox("PIC hull push velocity", &m_waterBoundaryVelocity))
                        m_trackedVehicleMode.SettingsUndo().ObserveExternal(boundaryBefore, m_waterBoundaryVelocity, 0,
                            [this](bool value) { m_waterBoundaryVelocity = value; }, "PIC hull push velocity");

                    const bool reactionBefore = m_waterPressureReaction;
                    if (ImGui::Checkbox("PIC pressure reaction", &m_waterPressureReaction))
                        m_trackedVehicleMode.SettingsUndo().ObserveExternal(reactionBefore, m_waterPressureReaction, 0,
                            [this](bool value) { m_waterPressureReaction = value; }, "PIC pressure reaction");
                    if (m_waterPressureReaction)
                    {
                        if (const auto reaction = m_trackedVehicleMode.Water().LastPressureReaction())
                        {
                            ImGui::Text("Applied scale: %.1f%%", 100.0f * reaction->appliedScale);
                            ImGui::Text("Force XYZ (N)       Raw / Applied");
                            ImGui::Text("Raw      %+8.0f %+8.0f %+8.0f",
                                reaction->rawForce.x, reaction->rawForce.y, reaction->rawForce.z);
                            ImGui::Text("Applied  %+8.0f %+8.0f %+8.0f",
                                reaction->appliedForce.x, reaction->appliedForce.y, reaction->appliedForce.z);
                            ImGui::TextUnformatted("Torque XYZ (N m) at center of mass");
                            ImGui::Text("Raw      %+8.0f %+8.0f %+8.0f",
                                reaction->rawTorque.x, reaction->rawTorque.y, reaction->rawTorque.z);
                            ImGui::Text("Applied  %+8.0f %+8.0f %+8.0f",
                                reaction->appliedTorque.x, reaction->appliedTorque.y, reaction->appliedTorque.z);
                            ImGui::TextUnformatted("Force arrows: pink raw, cyan applied");
                        }
                        else ImGui::TextUnformatted("No coupled hull sample");
                    }
                }
                ImGui::End();
            }
#endif
            const Tank::Input::GamepadState& gp = m_gamepad.State();
            m_trackedVehiclePanelCtx.gamepadState = gp;
            m_trackedVehiclePanelCtx.inputDeviceProfile =
                m_trackedVehicleMode.ActiveInputDeviceProfile();
            m_trackedVehiclePanelCtx.gamepadAvailable = m_gamepad.IsAvailable();
            m_trackedVehiclePanelCtx.cpuFrameTimeMs = m_sceneRenderer.CpuFrameTimeMs();
            m_trackedVehiclePanelCtx.peakCpuFrameTimeMs = m_peakCpuFrameTimeMs;
            m_trackedVehiclePanelCtx.averageCpuFrameTimeMs = m_averageCpuFrameTimeMs;
            m_trackedVehiclePanelCtx.p95CpuFrameTimeMs = m_p95CpuFrameTimeMs;
            m_trackedVehiclePanelCtx.p99CpuFrameTimeMs = m_p99CpuFrameTimeMs;
            m_trackedVehiclePanelCtx.physicsStepTimeMs =
                m_trackedVehicleMode.PhysicsStepTimeMs();
            m_trackedVehiclePanelCtx.physicsStepPeakTimeMs =
                m_trackedVehicleMode.PhysicsStepPeakTimeMs();
            m_trackedVehiclePanelCtx.sceneUpdateTimeMs =
                m_trackedVehicleMode.SceneUpdateTimeMs();
            m_trackedVehiclePanelCtx.sceneUpdatePeakTimeMs =
                m_trackedVehicleMode.SceneUpdatePeakTimeMs();
            m_trackedVehiclePanelCtx.analogLeftTrack = m_trackedVehicleMode.AnalogLeftTrack();
            m_trackedVehiclePanelCtx.analogRightTrack = m_trackedVehicleMode.AnalogRightTrack();
            m_trackedVehiclePanelCtx.analogRoll = m_trackedVehicleMode.AnalogRoll();
            m_trackedVehiclePanelCtx.leftLeverX =
                m_trackedVehicleMode.Test().Input().leftLeverX;
            m_trackedVehiclePanelCtx.rightLeverX =
                m_trackedVehicleMode.Test().Input().rightLeverX;
            m_trackedVehiclePanelCtx.analogTracksConnected = m_trackedVehicleMode.AnalogTracksConnected();
            m_trackedVehiclePanelCtx.analogTracksArmed = m_trackedVehicleMode.AnalogTracksArmed();
            m_trackedVehiclePanelCtx.manifestMapActive = m_trackedVehicleMode.HasManifestMap();
            m_trackedVehiclePanelCtx.manifestMapMissingVisuals =
                m_trackedVehicleMode.ManifestMissingVisuals();
            m_trackedVehiclePanelCtx.manifestMapHasClearAreas =
                m_trackedVehicleMode.HasClearAreas();
            m_trackedVehiclePanelCtx.mapCleared = m_trackedVehicleMode.MapCleared();
            m_trackedVehiclePanelCtx.clearedAreaName =
                &m_trackedVehicleMode.ClearedAreaName();
            // Vehicle creation/reset can replace the controller that owns this input.
            m_trackedVehiclePanelCtx.driverInput = &m_trackedVehicleMode.Test().DriverInput();
            Ui::DrawTrackedVehiclePanel(m_trackedVehiclePanelCtx);
        }
        break;
    }
}

void TankSandboxApp::DrawTopMenuUi()
{
    ImGui::Begin("Tank Sandbox");
    const auto& io = ImGui::GetIO();
    if (!io.WantTextInput && !ImGui::IsAnyItemActive() &&
        !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel) &&
        io.KeyCtrl && !io.KeyAlt && !io.KeySuper)
    {
        if (ImGui::IsKeyPressed(ImGuiKey_Y, false) || (io.KeyShift && ImGui::IsKeyPressed(ImGuiKey_Z, false)))
            m_topMenuUiHistory.Redo();
        else if (!io.KeyShift && ImGui::IsKeyPressed(ImGuiKey_Z, false)) m_topMenuUiHistory.Undo();
    }
    if (ImGui::CollapsingHeader("Sub Windows", ImGuiTreeNodeFlags_DefaultOpen))
    {
        const auto visibilityCheckbox = [this](const char* label, bool& visible)
        {
            const bool previous = visible;
            if (ImGui::Checkbox(label, &visible))
                Tank::App::RecordUiVisibilityChange(m_topMenuUiHistory, visible, previous);
        };
        visibilityCheckbox("Performance Meter", m_performanceMeterVisible);
        visibilityCheckbox("Camera", m_cameraWindowVisible);
        visibilityCheckbox("Render Settings", m_renderSettingsWindowVisible);
        visibilityCheckbox("Output (F9)", m_outputPanel.open);
        ImGui::BeginDisabled(!m_topMenuUiHistory.CanUndo());
        if (ImGui::Button("Undo##TopMenuWindows")) m_topMenuUiHistory.Undo();
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(!m_topMenuUiHistory.CanRedo());
        if (ImGui::Button("Redo##TopMenuWindows")) m_topMenuUiHistory.Redo();
        ImGui::EndDisabled();
    }
    if (ImGui::Button("Map Editor"))
    {
        ClearVehicleInputState();
        m_sceneRenderer.SetScene(Engine::Scene{});
        m_appMode = AppMode::MapEditor;
        ActivateOrbitCamera(m_mapEditorScenePresenter.GetScene(), { 0.0f, 0.0f, 0.0f });
    }
    ImGui::Separator();
    ImGui::Text("Physics Test Scenes");
    ImGui::Text("Frame: %.1f ms", m_sceneRenderer.CpuFrameTimeMs());
    if (ImGui::Button("Box Drop"))
    {
        EnterBoxDropMode();
    }
#ifdef TANK_ENABLE_FLUID
    if (ImGui::Button("Water Tank Test"))
        EnterWaterTest();
    if (m_appMode == AppMode::TopMenu && !m_waterTestMode.Status().empty())
        ImGui::TextUnformatted(m_waterTestMode.Status().c_str());
#endif
    ImGui::SeparatorText("Tracked Vehicle Map");
    for (const Tank::Physics::MapDefinition& map :
         Tank::Physics::GetMapDefinitions())
    {
        const bool selected = !m_selectedCustomMap && !m_selectedManifestMap && m_selectedMap == map.id;
        if (ImGui::RadioButton(map.name, selected))
        {
            m_selectedMap = map.id;
            m_selectedCustomMap.reset();
            m_selectedManifestMap.reset();
        }
    }
    for (size_t index = 0; index < m_customMaps.size(); ++index)
    {
        ImGui::PushID(static_cast<int>(index));
        const bool selected = m_selectedCustomMap == index;
        if (ImGui::RadioButton(m_customMaps[index].document.name.c_str(), selected))
        {
            m_selectedCustomMap = index;
            m_selectedManifestMap.reset();
        }
        ImGui::PopID();
    }
    if (Ui::BeginMapListTable("##ManifestMaps", ImGui::GetTextLineHeightWithSpacing() * 6.0f))
    {
        for (size_t index = 0; index < m_manifestMaps.size(); ++index)
        {
            const auto& map = m_manifestMaps[index];
            if (!map.document.playable) continue;
            if (Ui::DrawMapListRow(map.document, map.folder, m_selectedManifestMap == index))
            {
                m_selectedManifestMap = index;
                m_selectedCustomMap.reset();
            }
        }
        ImGui::EndTable();
    }
    if (m_selectedManifestMap && *m_selectedManifestMap < m_manifestMaps.size())
    {
        const std::string folder = m_manifestMaps[*m_selectedManifestMap].folder.string();
        ImGui::TextWrapped("Map folder: %s", folder.c_str());
    }
    if (ImGui::Button("Reload Map Files (Assets/Map)"))
    {
        ReloadCustomMaps();
    }
    if (!m_customMapStatus.empty())
    {
        ImGui::TextUnformatted(m_customMapStatus.c_str());
    }
    const bool selectedMapNotPlayable = m_selectedManifestMap && *m_selectedManifestMap < m_manifestMaps.size() &&
        !m_manifestMaps[*m_selectedManifestMap].document.playable;
    if (selectedMapNotPlayable) ImGui::TextWrapped("This map is not playable. Enable Playable in Map Editor to play it.");
    ImGui::BeginDisabled(selectedMapNotPlayable);
    if (ImGui::Button("Start Tracked Vehicle"))
    {
        bool canStart = true;
        if (m_selectedManifestMap && *m_selectedManifestMap < m_manifestMaps.size())
        {
            const ManifestMapEntry& map = m_manifestMaps[*m_selectedManifestMap];
            std::string error;
            if (!m_trackedVehicleMode.SelectManifestMap(map.folder, map.document, error))
            {
                m_customMapStatus = "Manifest map load failed: " + error;
                canStart = false;
            }
        }
        else if (m_selectedCustomMap && *m_selectedCustomMap < m_customMaps.size())
        {
            m_trackedVehicleMode.SelectCustomMap(
                m_customMaps[*m_selectedCustomMap].document);
        }
        else
        {
            m_trackedVehicleMode.SelectMap(m_selectedMap);
        }
        if (canStart) EnterTrackedVehicleMode();
    }
    ImGui::EndDisabled();
    ImGui::End();
}

void TankSandboxApp::ReloadCustomMaps()
{
    m_customMaps.clear();
    m_manifestMaps.clear();
    m_selectedCustomMap.reset();
    m_selectedManifestMap.reset();
    std::error_code errorCode;
    const std::filesystem::path mapsDirectory = ResolveMapAssetsDirectory();
    if (!std::filesystem::exists(mapsDirectory, errorCode))
    {
        m_customMapStatus = "No Assets/Map directory";
        return;
    }

    size_t rejectedCount = 0;
    for (const std::filesystem::directory_entry& entry :
         std::filesystem::directory_iterator(mapsDirectory, errorCode))
    {
        if (errorCode || !entry.is_regular_file() || entry.path().extension() != ".json")
        {
            continue;
        }
        Tank::Physics::MapDocument document;
        std::string error;
        if (!LoadMapDocument(entry.path(), document, error))
        {
            ++rejectedCount;
            continue;
        }
        m_customMaps.push_back({ entry.path().filename().string(), std::move(document) });
    }
    errorCode.clear();
    for (const std::filesystem::directory_entry& entry :
         std::filesystem::directory_iterator(mapsDirectory, errorCode))
    {
        if (errorCode || !entry.is_directory()) continue;
        Tank::Map::Manifest document;
        std::string error;
        if (!LoadManifestDocument(entry.path(), document, error))
        {
            if (std::filesystem::exists(entry.path() / "Manifest.json")) ++rejectedCount;
            continue;
        }
        m_manifestMaps.push_back({ entry.path(), std::move(document) });
    }

    std::sort(
        m_customMaps.begin(),
        m_customMaps.end(),
        [](const CustomMapEntry& left, const CustomMapEntry& right)
        {
            return left.fileName < right.fileName;
        });
    std::sort(m_manifestMaps.begin(), m_manifestMaps.end(),
        [](const ManifestMapEntry& left, const ManifestMapEntry& right)
        { return left.folder.filename().wstring() < right.folder.filename().wstring(); });
    m_customMapStatus = std::to_string(m_customMaps.size()) + " physics map file(s), " +
        std::to_string(m_manifestMaps.size()) + " Manifest map(s) loaded from Assets/Map";
    if (rejectedCount > 0)
    {
        m_customMapStatus += ", " + std::to_string(rejectedCount) + " rejected";
    }
}

bool TankSandboxApp::LoadAutoMap()
{
    std::string error;
    if (m_autoMapName)
    {
        if (m_autoMapPath)
        {
            m_customMapStatus = "Use either --map or --map-name.";
            return false;
        }
        std::vector<Tank::Map::NamedMap> maps;
        Tank::Map::NamedMap map;
        if (!Tank::Map::LoadMapCatalog(ResolveMapAssetsDirectory(), maps, error) ||
            !Tank::Map::ResolveMapByName(maps, *m_autoMapName, map, error) ||
            !m_trackedVehicleMode.SelectManifestMap(map.folder, map.document, error))
        {
            m_customMapStatus = "Map load failed: " + error;
            return false;
        }
        m_customMapStatus = "Auto map: " + Tank::Map::MapName(map.document, map.folder);
        return true;
    }
    if (!m_autoMapPath) return true;
    if (std::filesystem::is_directory(*m_autoMapPath) || m_autoMapPath->filename() == "Manifest.json")
    {
        const auto folder = std::filesystem::is_directory(*m_autoMapPath)
            ? *m_autoMapPath : m_autoMapPath->parent_path();
        Tank::Map::Manifest manifest;
        if (!LoadManifestDocument(folder, manifest, error) ||
            !m_trackedVehicleMode.SelectManifestMap(folder, manifest, error))
        {
            m_customMapStatus = "Map load failed: " + error;
            return false;
        }
        m_customMapStatus = "Auto Manifest map: " + folder.filename().string();
        return true;
    }
    Tank::Physics::MapDocument document;
    if (!LoadMapDocument(*m_autoMapPath, document, error))
    {
        m_customMapStatus = "Map load failed: " + error;
        return false;
    }
    m_trackedVehicleMode.SelectCustomMap(document);
    m_customMapStatus = "Auto map: " + document.name;
    return true;
}

void TankSandboxApp::EnterBoxDropMode()
{
    m_boxDropMode.Enter(m_sceneRenderer);
    ActivateOrbitCamera(m_boxDropMode.GetScene(), { 0.0f, 1.0f, 0.0f });
    m_appMode = AppMode::PhysicsBoxDrop;
}

#ifdef TANK_ENABLE_FLUID
void TankSandboxApp::EnterWaterTest()
{
    if (!m_waterTestMode.Enter(m_sceneRenderer, m_graphicsDevice, m_waterDepthPreset, m_waterRun))
        return;
    ActivateOrbitCamera(m_waterTestMode.Scene(), {0, 0.68f, 0});
    m_appMode = AppMode::WaterTest;
    if (m_waterAutoPlay)
        m_waterTestMode.Play();
}
#endif

#ifdef TANK_ENABLE_FLUID
void TankSandboxApp::UpdateWideWater()
{
    auto& surface = *m_wideSurface;
    const auto& state = m_trackedVehicleMode.TestState();
    if (state.timeSeconds < surface.time)
    {
        surface.waves = {};
        surface.outletWave = false;
        m_outletWaveSent = m_outletWaveReached = false;
        m_wideLastContact = -1.0f;
        m_widePassedPicBounds = false;
    }
    surface.time = state.timeSeconds;
    const auto* manifest = m_trackedVehicleMode.ManifestMap();
    const auto* patch = manifest && manifest->water ? &*manifest->water : nullptr;
    const float patchMinZ = patch ? patch->origin[2] : 0.0f;
    const float patchMaxZ = patch ? patchMinZ + patch->spacing * patch->cells[2] : 0.0f;
    const float patchCenterX = patch ? patch->origin[0] + 0.5f * patch->spacing * patch->cells[0] : 0.0f;
    for (unsigned i = 0; i < surface.waves.size(); ++i)
        if (surface.waves[i].amplitude > 0)
            surface.waves[i].age = surface.time - m_wideWaveStart[i];

    if (m_wideWavesEnabled)
    {
        float sourceX = 0;
        float sourceZ = 0;
        unsigned contacts = 0;
        for (int i = 0; i < state.wheelCount; ++i)
        {
            const auto& wheel = state.wheels[i];
            if (!wheel.hasContact || wheel.contactPosition.y > surface.level - 0.045f)
                continue;
            const float x = (wheel.contactPosition.x - surface.center[0]) / surface.halfSize[0];
            const float z = (wheel.contactPosition.z - surface.center[1]) / surface.halfSize[1];
            const auto river = Tank::Map::LocateOnRiver(m_wideRiverSamples,
                {wheel.contactPosition.x, wheel.contactPosition.z});
            if (river ? river->IsInside() :
                (surface.ellipse ? x * x + z * z < 1 : std::abs(x) < 1 && std::abs(z) < 1))
            {
                sourceX += wheel.contactPosition.x;
                sourceZ += wheel.contactPosition.z;
                ++contacts;
            }
        }
        const bool wet = contacts > 0;
        if (wet)
        {
            sourceX /= contacts;
            sourceZ /= contacts;
        }
        const float speed = std::hypot(state.linearVelocity.x, state.linearVelocity.z);
        const auto emit = [&](unsigned slot)
        {
            surface.waves[slot] = {{sourceX, sourceZ}, 0.0f, std::clamp(speed * 0.034f, 0.05f, 0.22f)};
            m_wideWaveStart[slot] = surface.time;
            if (m_logFile)
                std::fprintf(m_logFile, "[WIDE WAVE] source=%u step=%d x=%.3f z=%.3f amplitude=%.3f\n",
                    slot, state.stepIndex, sourceX, sourceZ, surface.waves[slot].amplitude);
        };
        if (wet && (m_wideLastContact < 0 || surface.time - m_wideLastContact > 0.5f))
        {
            if (!surface.outletWave)
                surface.waves[1] = {};
            m_widePassedPicBounds = false;
            emit(0);
        }
        else if (!m_widePicOutlet && wet && speed > 0.5f && surface.waves[1].amplitude == 0 &&
                 surface.time - m_wideWaveStart[0] >= 0.5f)
        {
            emit(1);
        }
        if (wet)
            m_wideLastContact = surface.time;

        const auto& first = surface.waves.front();
        const float reach = first.center[1] + first.age * Engine::WideWaterSurface::WaveSpeed;
        if (patch && first.amplitude > 0 && reach > patchMaxZ && !m_widePassedPicBounds)
        {
            if (m_logFile)
                std::fprintf(m_logFile, "[WIDE WAVE] past-pic step=%d reach-z=%.3f\n", state.stepIndex, reach);
            m_widePassedPicBounds = true;
        }
    }
    if (patch && m_widePicInlet && surface.overlayPic)
    {
        // Sample the same finite wave fronts as the surface shader at the
        // negative-Z edge of the authored PIC volume.
        const float meanDepth = std::max(0.1f, surface.level - patch->origin[1]);
        float heightDelta = 0;
        float flowDelta = 0;
        const float spread = std::min(1.0f, patch->spacing * patch->cells[0] * 0.25f);
        for (float x : {patchCenterX - spread, patchCenterX, patchCenterX + spread})
        {
            for (unsigned i = 0; i < surface.waves.size(); ++i)
            {
                const auto& wave = surface.waves[i];
                if ((i == 1 && surface.outletWave) || wave.amplitude <= 0)
                    continue;
                const float dz = patchMinZ - wave.center[1];
                const float distance = std::hypot(x - wave.center[0], dz);
                const float delta = distance - Engine::WideWaterSurface::WaveSpeed * wave.age;
                const float u = delta / 0.85f;
                if (std::abs(u) >= 1)
                    continue;
                const float envelope = 1 - u * u;
                const float amplitude = wave.amplitude * (1 - std::exp(-8 * wave.age)) *
                    std::exp(-0.36f * wave.age) / std::sqrt(1 + distance);
                const float displacement = amplitude * envelope * envelope * std::cos(7 * delta);
                heightDelta += displacement / 3;
                flowDelta += displacement * Engine::WideWaterSurface::WaveSpeed / meanDepth *
                    dz / (3 * std::max(distance, 0.05f));
            }
        }
        const RtFluid::PicInletTarget inlet{surface.level - patch->origin[1] + heightDelta,
            std::clamp(m_widePicBaseFlowZ + flowDelta, -1.0f, 1.0f)};
        m_trackedVehicleMode.SetWaterInlet(inlet);
        if (m_logFile && state.stepIndex % 5 == 0)
            std::fprintf(m_logFile, "[PIC INLET] step=%d height=%.4f flow-z=%.4f\n",
                state.stepIndex, inlet.height, inlet.flowZ);
    }
    if (patch && m_widePicOutlet && surface.overlayPic)
    {
        const auto& water = m_trackedVehicleMode.Water();
        if (const auto sample = water.LastOutlet())
        {
            if (m_logFile)
                std::fprintf(m_logFile, "[PIC OUTLET] step=%d height=%.4f speed=%.4f samples=%.0f\n",
                    state.stepIndex, sample->height, sample->outwardSpeed, sample->samples);
            const float rise = patch->origin[1] + sample->height - surface.level;
            const float minOutletSpeed = m_wideRiverSamples.empty() ? 0.025f : 0.01f;
            if (!m_outletWaveSent && water.HasWetContact() && sample->samples >= 8 &&
                rise > 0.012f && sample->outwardSpeed > minOutletSpeed)
            {
                const float outletZ = patchMaxZ;
                const float amplitude = std::clamp(0.65f * rise + 0.1f * sample->outwardSpeed, 0.04f, 0.22f);
                surface.waves[1] = {{patchCenterX, outletZ}, 0, amplitude};
                m_wideWaveStart[1] = surface.time;
                surface.outletWave = m_outletWaveSent = true;
                if (m_logFile)
                    std::fprintf(m_logFile, "[PIC WAVE] emitted step=%d at-z=%.3f amplitude=%.4f\n",
                        state.stepIndex, outletZ, amplitude);
            }
        }
        if (m_outletWaveSent && !m_outletWaveReached &&
            surface.waves[1].age * Engine::WideWaterSurface::WaveSpeed >= 2.0f)
        {
            m_outletWaveReached = true;
            if (m_logFile)
            {
                const auto& wave = surface.waves[1];
                const float reach = wave.age * Engine::WideWaterSurface::WaveSpeed;
                std::fprintf(m_logFile, "[PIC WAVE] reached step=%d z=%.3f x=%.3f\n", state.stepIndex,
                    wave.center[1] + reach * surface.outletDirectionXZ[1],
                    wave.center[0] + reach * surface.outletDirectionXZ[0]);
            }
        }
    }
    m_sceneRenderer.EngineForDebugTools().SetWideWater(surface);
}
#endif

void TankSandboxApp::EnterTrackedVehicleMode()
{
#ifdef TANK_ENABLE_FLUID
    auto& waterRenderer = m_sceneRenderer.EngineForDebugTools();
    m_wideSurface.reset();
    m_wideRiverSamples.clear();
    m_wideLastContact = -1.0f;
    m_widePassedPicBounds = false;
    m_outletWaveSent = m_outletWaveReached = false;
    waterRenderer.SetWideWater(std::nullopt);
    const auto* manifest = m_trackedVehicleMode.ManifestMap();
    const auto* patch = manifest && manifest->water ? &*manifest->water : nullptr;
    const bool explicitSelection = !m_requestedWideWater.empty() || m_wideWaterDemo != WideWaterDemo::None;
    const Tank::Map::WideWaterArea* area = nullptr;
    if (manifest)
    {
        std::string id = m_requestedWideWater;
        if (id.empty() && m_wideWaterDemo == WideWaterDemo::Pond)
            id = "pond";
        else if (id.empty() && m_wideWaterDemo != WideWaterDemo::None)
            id = "river";
        else if (id.empty() && !m_stageWaterProfileDry)
            id = manifest->defaultWideWater;

        const auto found = std::ranges::find(manifest->wideWater, id, &Tank::Map::WideWaterArea::id);
        if (found != manifest->wideWater.end())
            area = &*found;
    }
    if (explicitSelection && !area)
    {
        m_customMapStatus = "The selected map has no matching wide water surface.";
        return;
    }

    const bool spline = area && area->shape == Tank::Map::WideWaterShape::RiverSpline;
    if (spline)
    {
        auto samples = Tank::Map::SampleRiverSpline(area->controlPoints);
        if (!samples)
        {
            m_customMapStatus = "The selected river spline cannot be sampled.";
            return;
        }
        m_wideRiverSamples = std::move(*samples);
    }
    const bool wide = area != nullptr;
    const bool hybrid = wide && m_wideWaterDemo == WideWaterDemo::Hybrid && !m_stageWaterProfileDry;
    if (hybrid && (!patch || std::abs(area->surfaceY - patch->surfaceY) > 0.001f))
    {
        m_customMapStatus = "Hybrid water requires a local PIC volume at the same surface level.";
        return;
    }
    std::array<float, 2> outletDirection{0.0f, 1.0f};
    if (hybrid && spline && m_widePicOutlet)
    {
        const float outletX = patch->origin[0] + 0.5f * patch->spacing * patch->cells[0];
        const float outletZ = patch->origin[2] + patch->spacing * patch->cells[2];
        const auto outlet = Tank::Map::LocateOnRiver(m_wideRiverSamples, {outletX, outletZ});
        if (!outlet || !outlet->IsInside())
        {
            m_customMapStatus = "The PIC outlet center must be inside the river spline.";
            return;
        }
        const float direction = std::copysign(1.0f, area->flowZ);
        outletDirection = {outlet->tangentXZ[0] * direction, outlet->tangentXZ[1] * direction};
        if (outletDirection[1] <= 0.0f)
        {
            m_customMapStatus = "The river must flow out of the positive-Z face of the PIC volume.";
            return;
        }
        if (m_logFile)
            std::fprintf(m_logFile, "[SPLINE PIC OUTLET] x=%.3f z=%.3f downstream=(%.4f,%.4f)\n",
                outletX, outletZ, outletDirection[0], outletDirection[1]);
    }
    m_widePicBaseFlowZ = wide ? area->flowZ : 0.0f;
    if (hybrid && spline && m_widePicInlet)
    {
        const float inletX = patch->origin[0] + 0.5f * patch->spacing * patch->cells[0];
        const auto inlet = Tank::Map::LocateOnRiver(m_wideRiverSamples, {inletX, patch->origin[2]});
        if (!inlet || !inlet->IsInside())
        {
            m_customMapStatus = "The PIC inlet center must be inside the river spline.";
            return;
        }
        m_widePicBaseFlowZ = area->flowZ * inlet->tangentXZ[1];
        if (area->flowZ != 0.0f && m_widePicBaseFlowZ <= 0.0f)
        {
            m_customMapStatus = "The river must flow into the negative-Z face of the PIC volume.";
            return;
        }
        if (m_logFile)
            std::fprintf(m_logFile, "[SPLINE PIC INLET] x=%.3f z=%.3f tangent=(%.4f,%.4f) projected-flow-z=%.4f\n",
                inletX, patch->origin[2], inlet->tangentXZ[0], inlet->tangentXZ[1], m_widePicBaseFlowZ);
    }
    m_trackedVehicleMode.SetWaterGraphics(m_graphicsDevice, m_stageWaterProfile,
        m_stageWaterProfileDry || (wide && !hybrid), hybrid && m_adaptivePic, hybrid && m_widePicOutlet);
    if (m_stageWaterProfileDry)
        m_sceneRenderer.SetRenderingPath(RtPbrSurveyEngine::RenderingPath::Deferred);
#endif
    ClearVehicleInputState();
    m_peakCpuFrameTimeMs = 0.0f;
    m_cpuFrameTimeSamples.fill(0.0f);
    m_cpuFrameTimeSampleIndex = 0;
    m_cpuFrameTimeSamplesRecorded = 0;
    m_averageCpuFrameTimeMs = 0.0f;
    m_p95CpuFrameTimeMs = 0.0f;
    m_p99CpuFrameTimeMs = 0.0f;
    m_trackedVehicleMode.ResetFrameTimingPeaks();
    if (!m_trackedVehicleMode.Enter(m_sceneRenderer))
    {
        m_customMapStatus = m_trackedVehicleMode.MapLoadStatus();
        m_appMode = AppMode::TopMenu;
        return;
    }
    if (!m_initialRollingProfileApplied)
    {
        m_initialRollingProfileApplied = m_trackedVehicleMode.LoadRollingProfile(
            true, m_sceneRenderer, m_cameraController);
    }
    if (!m_initialMortarProfileApplied)
    {
        m_initialMortarProfileApplied = m_trackedVehicleMode.LoadMortarProfile(
            true, m_sceneRenderer, m_cameraController);
    }
    ActivateOrbitCamera(m_trackedVehicleMode.GetScene(), { 0.0f, 0.8f, 0.0f });
    m_appMode = AppMode::PhysicsTrackedVehicle;
#ifdef TANK_ENABLE_FLUID
    if (wide)
    {
        m_sceneRenderer.SetRenderingPath(RtPbrSurveyEngine::RenderingPath::Deferred);
        m_wideSurface = Engine::WideWaterSurface{area->centerXZ, area->halfSizeXZ, area->surfaceY,
            area->flowZ, area->shape == Tank::Map::WideWaterShape::Ellipse};
        if (spline)
        {
            auto samples = std::make_shared<std::vector<std::array<float, 4>>>();
            samples->reserve(m_wideRiverSamples.size());
            auto minimum = m_wideRiverSamples.front().centerXZ;
            auto maximum = minimum;
            for (const auto& sample : m_wideRiverSamples)
            {
                samples->push_back({sample.centerXZ[0], sample.centerXZ[1], sample.halfWidth, sample.distanceAlong});
                for (size_t axis = 0; axis < 2; ++axis)
                {
                    minimum[axis] = std::min(minimum[axis], sample.centerXZ[axis] - sample.halfWidth);
                    maximum[axis] = std::max(maximum[axis], sample.centerXZ[axis] + sample.halfWidth);
                }
            }
            for (size_t axis = 0; axis < 2; ++axis)
            {
                m_wideSurface->center[axis] = (minimum[axis] + maximum[axis]) * 0.5f;
                m_wideSurface->halfSize[axis] = (maximum[axis] - minimum[axis]) * 0.5f;
            }
            m_wideSurface->riverSamples = std::move(samples);
        }
        m_wideSurface->outletDirectionXZ = outletDirection;
        m_wideSurface->overlayPic = hybrid;
        if (hybrid && m_widePicInlet)
            m_trackedVehicleMode.SetWaterInlet({m_wideSurface->level - patch->origin[1], m_widePicBaseFlowZ});
        waterRenderer.SetWideWater(m_wideSurface);
    }
    if (m_logFile && area)
        std::fprintf(m_logFile, "[WIDE WATER] id=%s shape=%s center=(%.2f,%.2f) half=(%.2f,%.2f) level=%.3f flow-z=%.3f\n",
            area->id.c_str(), spline ? "riverSpline" :
                (area->shape == Tank::Map::WideWaterShape::Ellipse ? "ellipse" : "rectangle"),
            m_wideSurface->center[0], m_wideSurface->center[1],
            m_wideSurface->halfSize[0], m_wideSurface->halfSize[1], area->surfaceY, area->flowZ);
    if (m_stageWaterProfile)
    {
        auto& engine = m_sceneRenderer.EngineForDebugTools();
        engine.SetVSyncEnabled(!m_commandLineOptions.disableVSync);
        m_stageWaterProfileAdapter.Reset();
        const auto luid = m_graphicsDevice.Device()->GetAdapterLuid();
        const HRESULT result = m_graphicsDevice.DxgiFactory()->EnumAdapterByLuid(
            luid, IID_PPV_ARGS(&m_stageWaterProfileAdapter));
        if (FAILED(result) && m_logFile)
            std::fprintf(m_logFile, "[WATER PROFILE] DXGI memory counters unavailable (0x%08lx)\n",
                static_cast<unsigned long>(result));
        if (m_logFile)
            std::fprintf(m_logFile, "[WATER PROFILE] viewport=%ux%u vsync=%s mode=%s\n",
                m_windowInfo.width, m_windowInfo.height, engine.VSyncEnabled() ? "on" : "off",
                hybrid ? (m_widePicOutlet ? "feedback" : (m_adaptivePic ? "adaptive" : (m_widePicInlet ? "inlet" : "hybrid"))) :
                    (wide ? "wide" : (m_stageWaterProfileDry ? "dry" : "water")));
    }
#endif
    if (m_cameraController.AutoLoad())
    {
        LoadCameraSettings();
    }
#ifdef TANK_ENABLE_FLUID
    if (m_stageWaterCrossing && (m_trackedVehicleMode.HasStageWater() || m_stageWaterProfileDry))
    {
        m_cameraController.SetFollowEnabled(true);
        m_cameraController.SetFollowDistance(22.0f);
        m_cameraController.SetFollowYawOffsetDegrees(45.0f);
    }
#endif
}

void TankSandboxApp::ActivateOrbitCamera(Engine::Scene& scene, const XMFLOAT3& pivot)
{
    m_debugCameraController.ResetInputState();
    m_debugCameraController.SetCameraState(&scene.camera);
    m_debugCameraController.SetWindowSize(GetWidth(), GetHeight());
    m_debugCameraController.SetMode(RtPbrSurvey::DebugCameraController::Mode::Arcball);

    const float offsetX = scene.camera.pos.x - pivot.x;
    const float offsetY = scene.camera.pos.y - pivot.y;
    const float offsetZ = scene.camera.pos.z - pivot.z;
    const float distance = std::sqrt(offsetX * offsetX + offsetY * offsetY + offsetZ * offsetZ);
    const float safeDistance = (std::max)(distance, 0.1f);
    const float yaw = std::atan2(offsetX, offsetZ);
    const float pitch = std::asin(std::clamp(offsetY / safeDistance, -1.0f, 1.0f));
    m_debugCameraController.SetObjectViewerState(yaw, pitch, safeDistance, pivot);
}

void TankSandboxApp::ApplyActiveCameraScene()
{
    if (Engine::CameraState* camera = ActiveCamera())
    {
        if (m_appMode != AppMode::MapEditor && m_cameraController.IsDebugSlot())
        {
            Tank::App::CameraController::StabilizeWorldUp(*camera);
        }
        m_sceneRenderer.SetCamera(*camera);
    }
}

Engine::CameraState* TankSandboxApp::ActiveCamera()
{
    switch (m_appMode)
    {
    case AppMode::PhysicsBoxDrop:
        return m_boxDropMode.ActiveCamera();
#ifdef TANK_ENABLE_FLUID
    case AppMode::WaterTest:
        return &m_waterTestMode.Scene().camera;
#endif
    case AppMode::PhysicsTrackedVehicle:
        return m_trackedVehicleMode.ActiveCamera();
    case AppMode::TopMenu:
    case AppMode::MapEditor:
        return &m_mapEditorScenePresenter.GetScene().camera;
    }

    return nullptr;
}

Engine::Scene* TankSandboxApp::ActiveScene()
{
    switch (m_appMode)
    {
    case AppMode::PhysicsBoxDrop:
        return &m_boxDropMode.GetScene();
#ifdef TANK_ENABLE_FLUID
    case AppMode::WaterTest:
        return &m_waterTestMode.Scene();
#endif
    case AppMode::PhysicsTrackedVehicle:
        return &m_trackedVehicleMode.GetScene();
    case AppMode::TopMenu:
    case AppMode::MapEditor:
        return &m_mapEditorScenePresenter.GetScene();
    }

    return nullptr;
}
