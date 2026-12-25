#include "Overlay/WindowManager.h"

#include "Core/Foreground.h"
#include "Core/Hotkeys.h"
#include "Core/KeyState.h"
#include "Core/KeyboardCapture.h"
#include "Core/PadState.h"
#include "Core/PointerRule.h"
#include "Core/ProcessTuning.h"
#include "Core/WindowsPointer.h"
#include "Core/info.h"
#include "Core/interfaces.h"
#include "Core/logger.h"
#include "D3D9/DeviceHooks.h"
#include "D3D9/GraphicsWrapper.h"
#include "D3D9/TextureGraveyard.h"
#include "Game/Menus/ButtonPrompts.h"
#include "Overlay/Framework/DropRouter.h"
#include "Overlay/Framework/FileDrop.h"
#include "Overlay/HotkeyActions.h"
#include "Overlay/Hud/Toast.h"
#include "Overlay/NotificationBar.h"
#include "Stages/StageCamera.h"
#include "Overlay/OverlayFont.h"
#include "Game/Menus/TrainingMenu.h"
#include "Overlay/Native/TrainingMenuItems.h"
#include "Overlay/Widgets/ModStyle.h"
#include "Training/Dummy/PlayerControl.h"
#include "Training/Dummy/ReversalDelay.h"
#include "Training/RapidBeat/RapidBeat.h"
#include "Training/SaveStates/TrainingSaveStates.h"
#include "Web/UpdateCheck.h"

#include <backends/imgui_impl_dx9.h>
#include <backends/imgui_impl_win32.h>
#include <imgui_internal.h>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace {

constexpr float kReferenceFontSize = 13.0f;
constexpr DWORD kFocusRecheckMs = 250;
constexpr DWORD kFocusEvidenceMs = 1000;
constexpr DWORD kRestoreRetryMs = 2000;

DWORD NonZeroTick()
{
	const DWORD now = GetTickCount();
	return now != 0 ? now : 1;
}

bool IsFocusEvidence(UINT message)
{
	switch (message)
	{
	case WM_KEYDOWN: case WM_KEYUP:
	case WM_SYSKEYDOWN: case WM_SYSKEYUP:
	case WM_CHAR:
	case WM_SETFOCUS:
		return true;
	default:
		return false;
	}
}

bool ButtonIsDown(int virtualKey)
{
	return (GetAsyncKeyState(virtualKey) & 0x8000) != 0;
}

WNDPROC g_originalWndProc = nullptr;
bool g_unicodeWindow = false;

bool WantsTextInputThisFrame()
{
	const ImGuiContext* const context = ImGui::GetCurrentContext();
	if (context != nullptr && context->WantTextInputNextFrame == 1)
		return true;

	return ImGui::GetIO().WantTextInput;
}

bool HasClientMousePosition(UINT message)
{
	switch (message)
	{
	case WM_MOUSEMOVE:
	case WM_LBUTTONDOWN: case WM_LBUTTONUP: case WM_LBUTTONDBLCLK:
	case WM_RBUTTONDOWN: case WM_RBUTTONUP: case WM_RBUTTONDBLCLK:
	case WM_MBUTTONDOWN: case WM_MBUTTONUP: case WM_MBUTTONDBLCLK:
	case WM_XBUTTONDOWN: case WM_XBUTTONUP: case WM_XBUTTONDBLCLK:
		return true;
	default:
		return false;
	}
}

bool IsMouseMessage(UINT message)
{
	return HasClientMousePosition(message) || message == WM_MOUSEWHEEL || message == WM_MOUSEHWHEEL;
}

bool IsKeyboardMessage(UINT message)
{
	switch (message)
	{
	case WM_KEYDOWN: case WM_KEYUP:
	case WM_SYSKEYDOWN: case WM_SYSKEYUP:
	case WM_CHAR: case WM_SYSCHAR:
	case WM_DEADCHAR: case WM_SYSDEADCHAR:
	case WM_UNICHAR:
	case WM_IME_CHAR:
	case WM_IME_STARTCOMPOSITION: case WM_IME_COMPOSITION: case WM_IME_ENDCOMPOSITION:
		return true;
	default:
		return false;
	}
}

LRESULT CallOriginal(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
	if (g_originalWndProc == nullptr)
		return g_unicodeWindow ? DefWindowProcW(window, message, wParam, lParam)
			: DefWindowProcA(window, message, wParam, lParam);

	return g_unicodeWindow ? CallWindowProcW(g_originalWndProc, window, message, wParam, lParam)
		: CallWindowProcA(g_originalWndProc, window, message, wParam, lParam);
}

LRESULT CALLBACK ModWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
	WindowsPointer::OnWindowMessage();

	bool handled = false;
	const LRESULT result = WindowManager::GetInstance().HandleWindowMessage(window, message, wParam, lParam, handled);

	return handled ? result : CallOriginal(window, message, wParam, lParam);
}

bool WantsSoftwareCursor()
{
	const auto mode = static_cast<PointerRule::OverlayPointer>(g_settings.overlayCursor);
	return PointerRule::DrawsModPointer(mode, DeviceHooks::IsFullscreen(), GraphicsWrapper::IsPresent(),
		WindowsPointer::IsKept());
}

}

WindowManager& WindowManager::GetInstance()
{
	static WindowManager instance;
	return instance;
}

void WindowManager::OnDeviceReady(IDirect3DDevice9* device, const D3DPRESENT_PARAMETERS&)
{
	if (!m_initialized)
	{
		Initialize(DeviceHooks::Window(), device);
		return;
	}

	if (device != m_device)
	{
		ImGui_ImplDX9_Shutdown();
		m_device = device;
		m_deviceObjectsValid = ImGui_ImplDX9_Init(device);
		LOG("WindowManager moved to device 0x%p", static_cast<void*>(device));
		return;
	}

	HWND const currentWindow = DeviceHooks::Window();
	if (currentWindow != nullptr && currentWindow != m_window)
	{
		RemoveWindowProc();
		m_window = currentWindow;
		m_windowProcWarned = false;
		InstallWindowProc(currentWindow);
		FileDrop::Attach(currentWindow);
		ProcessTuning::SetWindow(currentWindow);
	}

	m_deviceObjectsValid = ImGui_ImplDX9_CreateDeviceObjects();

	if (!m_deviceObjectsValid)
		LOG("ImGui_ImplDX9_CreateDeviceObjects failed after reset");
}

void WindowManager::OnDeviceLost()
{
	if (!m_initialized)
		return;

	StageCamera::SetActive(false);

	ImGui_ImplDX9_InvalidateDeviceObjects();
	m_deviceObjectsValid = false;
}

void WindowManager::OnPresent(IDirect3DDevice9*)
{
	Render();
}

bool WindowManager::Initialize(HWND window, IDirect3DDevice9* device)
{
	if (window == nullptr || device == nullptr)
	{
		LOG("WindowManager cannot start: window=0x%p device=0x%p", static_cast<void*>(window), static_cast<void*>(device));
		return false;
	}

	m_window = window;
	m_device = device;
	m_swappedButtons = GetSystemMetrics(SM_SWAPBUTTON) != 0;

	IMGUI_CHECKVERSION();
	ImGui::CreateContext();

	ImGuiIO& io = ImGui::GetIO();
	io.IniFilename = nullptr;
	io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

	OverlayFont::Load();

	ImGui::StyleColorsDark();
	ModStyle::Apply(ImGui::GetStyle());
	m_fontScale = ImGui::GetStyle().FontScaleMain;
	m_baseStyle = ImGui::GetStyle();
	m_appliedScale = 0.0f;

	if (!ImGui_ImplWin32_Init(window))
	{
		LOG("ImGui_ImplWin32_Init failed");
		ImGui::DestroyContext();
		return false;
	}

	if (!ImGui_ImplDX9_Init(device))
	{
		LOG("ImGui_ImplDX9_Init failed");
		ImGui_ImplWin32_Shutdown();
		ImGui::DestroyContext();
		return false;
	}

	m_deviceObjectsValid = true;
	m_container = std::make_unique<WindowContainer>();

	InstallWindowProc(window);
	FileDrop::Attach(window);
	ProcessTuning::SetWindow(window);

	m_hasFocus = Foreground::IsThisProcess();
	m_focusCheckedAt = GetTickCount();
	m_initialized = true;

	NotificationBar::Add("%s %s loaded. Press %s to open the main window.", MBTL_IM_NAME, MBTL_IM_VERSION,
		KeyBinds::Format(g_settings.toggleOverlayKey).c_str());

	LOG("WindowManager initialized (ImGui %s), window 0x%p", IMGUI_VERSION, static_cast<void*>(window));
	return true;
}

void WindowManager::Shutdown()
{
	if (!m_initialized)
		return;

	StageCamera::SetActive(false);

	ProcessTuning::Shutdown();
	RemoveWindowProc();
	m_container.reset();

	ImGui_ImplDX9_Shutdown();
	ImGui_ImplWin32_Shutdown();
	ImGui::DestroyContext();

	m_initialized = false;
	m_deviceObjectsValid = false;
	m_device = nullptr;
	m_window = nullptr;
}

void WindowManager::InstallWindowProc(HWND window)
{
	g_unicodeWindow = IsWindowUnicode(window) != FALSE;

	const LONG_PTR detour = reinterpret_cast<LONG_PTR>(&ModWindowProc);
	g_originalWndProc = reinterpret_cast<WNDPROC>(g_unicodeWindow ? SetWindowLongPtrW(window, GWLP_WNDPROC, detour)
		: SetWindowLongPtrA(window, GWLP_WNDPROC, detour));

	m_originalWndProc = g_originalWndProc;
	LOG("Window procedure installed (original 0x%p, %s)", static_cast<void*>(g_originalWndProc),
		g_unicodeWindow ? "unicode" : "ansi");
}

void WindowManager::RemoveWindowProc()
{
	if (m_window == nullptr || m_originalWndProc == nullptr)
		return;

	const LONG_PTR original = reinterpret_cast<LONG_PTR>(m_originalWndProc);

	if (g_unicodeWindow)
		SetWindowLongPtrW(m_window, GWLP_WNDPROC, original);
	else
		SetWindowLongPtrA(m_window, GWLP_WNDPROC, original);

	g_originalWndProc = nullptr;
	m_originalWndProc = nullptr;
}

LRESULT WindowManager::HandleWindowMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam, bool& outHandled)
{
	outHandled = false;
	ObserveFocus(message, wParam);

	if (!m_initialized)
		return 0;

	if (StageCamera::IsActive())
	{
		if (message == WM_MOUSEWHEEL)
		{
			StageCamera::AddWheel(GET_WHEEL_DELTA_WPARAM(wParam));
			outHandled = true;
			return 0;
		}
		if (message == WM_SETCURSOR)
		{
			SetCursor(nullptr);
			outHandled = true;
			return TRUE;
		}
		if (IsKeyboardMessage(message) || IsMouseMessage(message))
		{
			outHandled = true;
			return 1;
		}
	}

	if (FileDrop::Handle(message, wParam))
	{
		outHandled = true;
		return 0;
	}

	if (m_interactive)
		ImGui_ImplWin32_WndProcHandler(window, message, wParam,
			HasClientMousePosition(message) ? ScaleMousePosition(lParam) : lParam);

	if (KeyboardCapture::OwnsKeyboard() && IsKeyboardMessage(message))
	{
		outHandled = true;
		return 1;
	}

	if (!m_interactive)
		return 0;

	if (m_softwareCursor && message == WM_SETCURSOR)
	{
		outHandled = true;
		return TRUE;
	}

	const ImGuiIO& io = ImGui::GetIO();

	if (io.WantCaptureMouse && (message == WM_SETCURSOR || IsMouseMessage(message)))
	{
		outHandled = true;
		return 1;
	}

	return 0;
}

bool WindowManager::WantsInputCapture() const
{
	if (!m_initialized || !m_interactive)
		return false;

	const ImGuiIO& io = ImGui::GetIO();
	return io.WantCaptureKeyboard || io.WantCaptureMouse;
}

void WindowManager::ObserveFocus(UINT message, WPARAM wParam)
{
	if (message == WM_ACTIVATEAPP)
	{
		m_focusFromSystem = true;
		m_hasFocus = wParam != 0;

		if (!m_hasFocus)
			m_focusEvidenceAt.store(0, std::memory_order_relaxed);
		else
			ProcessTuning::Reassert();

		return;
	}

	if (message == WM_KILLFOCUS)
	{
		m_focusEvidenceAt.store(0, std::memory_order_relaxed);
		return;
	}

	if (message == WM_SETFOCUS)
		ProcessTuning::Reassert();

	if (IsFocusEvidence(message))
		NoteFocusEvidence();
}

void WindowManager::NoteFocusEvidence()
{
	m_focusEvidenceAt.store(NonZeroTick(), std::memory_order_relaxed);

	if (m_hasFocus)
		return;

	m_hasFocus = true;
	LOG("WindowManager: a key reached the game window while the system reported another window in front");
}

bool WindowManager::FocusEvidenceIsFresh(DWORD now) const
{
	const DWORD at = m_focusEvidenceAt.load(std::memory_order_relaxed);
	return at != 0 && now - at < kFocusEvidenceMs;
}

bool WindowManager::LooksFocused(DWORD now) const
{
	if (FocusEvidenceIsFresh(now))
		return true;

	if (m_focusFromSystem && m_hasFocus)
		return true;

	return Foreground::IsThisProcess();
}

void WindowManager::WatchWindowProc()
{
	if (m_window == nullptr)
		return;

	const LONG_PTR current = g_unicodeWindow ? GetWindowLongPtrW(m_window, GWLP_WNDPROC)
		: GetWindowLongPtrA(m_window, GWLP_WNDPROC);

	if (current == reinterpret_cast<LONG_PTR>(&ModWindowProc) || m_windowProcWarned)
		return;

	m_windowProcWarned = true;
	LOG("WindowManager: the window procedure is now 0x%p instead of the mod's", reinterpret_cast<void*>(current));
}

void WindowManager::RefreshFocus()
{
	const DWORD now = GetTickCount();
	if (now - m_focusCheckedAt < kFocusRecheckMs)
		return;

	m_focusCheckedAt = now;
	WatchWindowProc();

	const bool focused = LooksFocused(now);
	if (focused == m_hasFocus)
		return;

	m_hasFocus = focused;
	LOG("WindowManager: %s", focused ? "the game is in front" : "another program is in front");
}

void WindowManager::PollInput()
{
	RefreshFocus();

	if (!m_hasFocus && GetForegroundWindow() != m_window && !Foreground::IsThisProcess())
	{
		if (StageCamera::IsActive())
			StageCamera::SetActive(false);

		KeyState::Clear();
		PadState::Clear();
		return;
	}

	m_hasFocus = true;
	KeyState::Poll();

	if (Hotkeys::AnyPad())
		PadState::Poll();

	// StageCamera holds KeyboardCapture while active, so it must run before the keyboard-capture gate.
	const bool wasCameraActive = StageCamera::IsActive();

	if (g_settings.streamerMode)
	{
		if (wasCameraActive)
			StageCamera::SetActive(false);
	}
	else
	{
		StageCamera::OnFrame();
	}

	if (wasCameraActive || KeyboardCapture::OwnsKeyboard())
		return;

	HotkeyActions::Run(*m_container);
}

void WindowManager::RestoreDeviceObjects()
{
	const DWORD now = GetTickCount();

	if (m_deviceObjectsValid || now - m_restoreTriedAt < kRestoreRetryMs)
		return;

	m_restoreTriedAt = now;

	if (m_device == nullptr || m_device->TestCooperativeLevel() != D3D_OK)
		return;

	m_deviceObjectsValid = ImGui_ImplDX9_CreateDeviceObjects();
	LOG("WindowManager: overlay device objects %s", m_deviceObjectsValid ? "restored" : "still could not be created");
}

bool WindowManager::GameMonitorRect(RECT& outMonitor) const
{
	const HMONITOR monitor = MonitorFromWindow(m_window, MONITOR_DEFAULTTONEAREST);
	if (monitor == nullptr)
		return false;

	MONITORINFO info = { sizeof(MONITORINFO) };
	if (GetMonitorInfoA(monitor, &info) == 0)
		return false;

	outMonitor = info.rcMonitor;
	return true;
}

bool WindowManager::GetBackBufferScale(float& outX, float& outY) const
{
	outX = 1.0f;
	outY = 1.0f;

	const D3DPRESENT_PARAMETERS& present = DeviceHooks::GetPresentParameters();
	if (present.BackBufferWidth == 0 || present.BackBufferHeight == 0 || m_window == nullptr)
		return false;

	RECT client = {};
	if (!GetClientRect(m_window, &client) || client.right <= 0 || client.bottom <= 0)
		return false;

	const bool exclusive = present.Windowed == FALSE;
	RECT monitor = {};
	if (exclusive && !GameMonitorRect(monitor))
		return false;

	outX = PointerRule::BackBufferScale(present.BackBufferWidth, client.right, monitor.right - monitor.left, exclusive);
	outY = PointerRule::BackBufferScale(present.BackBufferHeight, client.bottom, monitor.bottom - monitor.top,
		exclusive);

	return outX != 1.0f || outY != 1.0f;
}

LPARAM WindowManager::ScaleMousePosition(LPARAM lParam) const
{
	float scaleX = 1.0f;
	float scaleY = 1.0f;

	if (!GetBackBufferScale(scaleX, scaleY))
		return lParam;

	const int x = static_cast<int>(static_cast<short>(LOWORD(lParam)) * scaleX);
	const int y = static_cast<int>(static_cast<short>(HIWORD(lParam)) * scaleY);

	return MAKELPARAM(static_cast<short>(x), static_cast<short>(y));
}

bool WindowManager::MonitorMousePosition(POINT cursor, ImVec2& outPosition) const
{
	RECT monitor = {};
	if (!GameMonitorRect(monitor))
		return false;

	const ImGuiIO& io = ImGui::GetIO();
	return PointerRule::MapMonitorPoint(cursor, monitor, io.DisplaySize.x, io.DisplaySize.y, outPosition.x,
		outPosition.y);
}

bool WindowManager::OverlayMousePosition(float scaleX, float scaleY, ImVec2& outPosition) const
{
	POINT cursor = {};
	if (GetCursorPos(&cursor) == 0)
		return false;

	POINT client = cursor;
	RECT bounds = {};

	if (m_window != nullptr && GetClientRect(m_window, &bounds) != 0 && bounds.right > 0 &&
		bounds.bottom > 0 && ScreenToClient(m_window, &client) != 0 && client.x >= 0 &&
		client.y >= 0 && client.x < bounds.right && client.y < bounds.bottom)
	{
		outPosition.x = client.x * scaleX;
		outPosition.y = client.y * scaleY;
		return true;
	}

	if (!m_softwareCursor || !m_hasFocus || !MonitorMousePosition(cursor, outPosition))
		return false;

	const ImGuiIO& io = ImGui::GetIO();
	outPosition.x = ImClamp(outPosition.x, 0.0f, io.DisplaySize.x - 1.0f);
	outPosition.y = ImClamp(outPosition.y, 0.0f, io.DisplaySize.y - 1.0f);
	return true;
}

void WindowManager::FeedOverlayButtons() const
{
	if (!m_hasFocus)
		return;

	ImGuiIO& io = ImGui::GetIO();
	io.AddMouseButtonEvent(0, ButtonIsDown(m_swappedButtons ? VK_RBUTTON : VK_LBUTTON));
	io.AddMouseButtonEvent(1, ButtonIsDown(m_swappedButtons ? VK_LBUTTON : VK_RBUTTON));
	io.AddMouseButtonEvent(2, ButtonIsDown(VK_MBUTTON));
}

void WindowManager::FeedOverlayMouse(float scaleX, float scaleY)
{
	if (!m_interactive)
		return;

	ImVec2 position = { -1.0f, -1.0f };
	if (!OverlayMousePosition(scaleX, scaleY, position))
		return;

	ImGui::GetIO().AddMousePosEvent(position.x, position.y);

	if (m_softwareCursor)
		FeedOverlayButtons();
}

void WindowManager::ScaleToBackBuffer()
{
	const D3DPRESENT_PARAMETERS& present = DeviceHooks::GetPresentParameters();
	if (present.BackBufferWidth == 0 || present.BackBufferHeight == 0)
	{
		ApplyScale(g_settings.uiScale);
		return;
	}

	ImGuiIO& io = ImGui::GetIO();
	io.DisplaySize.x = static_cast<float>(present.BackBufferWidth);
	io.DisplaySize.y = static_cast<float>(present.BackBufferHeight);

	float scaleX = 1.0f;
	float scaleY = 1.0f;

	GetBackBufferScale(scaleX, scaleY);
	FeedOverlayMouse(scaleX, scaleY);
	ApplyScale(g_settings.uiScale * scaleX);
}

void WindowManager::ApplyScale(float scale)
{
	if (scale <= 0.0f || (scale == m_appliedScale && g_settings.fontSize == m_appliedFontSize))
		return;

	m_appliedFontSize = g_settings.fontSize;

	ImGuiStyle& style = ImGui::GetStyle();
	const float text = g_settings.fontSize / kReferenceFontSize;

	style = m_baseStyle;
	style.ScaleAllSizes(scale * text);
	style.FontScaleMain = m_fontScale * scale;
	style.FontSizeBase = g_settings.fontSize;

	m_appliedScale = scale;
}

void WindowManager::Render()
{
	if (!m_initialized)
	{
		KeyboardCapture::ReleaseAll();
		return;
	}

	PollInput();

	if (IsIconic(m_window))
	{
		if (StageCamera::IsActive())
			StageCamera::SetActive(false);

		KeyboardCapture::ReleaseAll();
		return;
	}

	if (!m_deviceObjectsValid)
	{
		RestoreDeviceObjects();
		if (!m_deviceObjectsValid)
		{
			KeyboardCapture::ReleaseAll();
			return;
		}
	}

	AnnounceUpdate();

	const bool horizontalTraining = TrainingMenu::ShouldDrawHorizontalOverlay();
	m_overlayActive = m_container->AnyWindowOpen();
	m_interactive = m_container->AnyInteractiveWindowOpen();

	if (!m_interactive)
	{
		m_softwareCursor = false;
		KeyboardCapture::ReleaseAll();
	}

	PlayerControl::Update();
	TrainingMenuItems::OnFrame();
	ButtonPrompts::OnFrame();
	TrainingSaveStates::OnFrame();
	ReversalDelay::OnFrame();
	RapidBeat::OnFrame();

	if (!m_overlayActive && !NotificationBar::HasPending() && !Toast::IsShowing() && !horizontalTraining)
		return;

	m_softwareCursor = m_interactive && WantsSoftwareCursor();
	ImGui::GetIO().MouseDrawCursor = m_softwareCursor;

	ImGui_ImplDX9_NewFrame();
	ImGui_ImplWin32_NewFrame();
	ScaleToBackBuffer();
	ImGui::NewFrame();

	KeyboardCapture::DecayKeyCapture();
	DropRouter::Dispatch();

	if (horizontalTraining)
		TrainingMenu::DrawHorizontalOverlay();

	m_container->UpdateAll();
	Toast::Draw();
	NotificationBar::Draw();

	ImGui::EndFrame();

	KeyboardCapture::SetTextInputActive(m_interactive && WantsTextInputThisFrame());

	ImGui::Render();

	if (SUCCEEDED(m_device->BeginScene()))
	{
		ImGui_ImplDX9_RenderDrawData(ImGui::GetDrawData());
		m_device->EndScene();
	}

	TextureGraveyard::AfterRender();
}

void WindowManager::OpenUpdateNotifier()
{
	if (m_container == nullptr)
		return;

	IWindow* const window = m_container->GetWindow(WindowType_UpdateNotifier);

	if (window != nullptr)
		window->Open();
}

void WindowManager::AnnounceUpdate()
{
	if (m_updateAnnounced || g_settings.streamerMode || !UpdateCheck::HasNewer())
		return;

	m_updateAnnounced = true;
	OpenUpdateNotifier();
}
