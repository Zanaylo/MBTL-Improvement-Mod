#include "Addons/AddonHostTable.h"

#include "Core/IniStore.h"
#include "Core/Settings.h"
#include "Core/info.h"
#include "Core/logger.h"
#include "Core/utils.h"
#include "D3D9/DeviceHooks.h"
#include "Game/SceneWatch.h"
#include "Hooks/HookManager.h"
#include "Network/NetLink.h"
#include "Network/NetplayMap.h"
#include "Network/SteamInterfaces.h"
#include "Overlay/Hud/Toast.h"
#include "Overlay/NotificationBar.h"
#include "Replay/ReplayMap.h"
#include "Training/GameState.h"

#include <imgui.h>

#include <atomic>
#include <cstring>

namespace {

constexpr float kFullTextScale = 100.0f;

struct Callback
{
	void (__stdcall* fn)(void*);
	void* user;
};

using Predicate = bool (__stdcall*)(void*);

Uni2AddonHost g_host = {};
std::string g_gameDirectory;
std::string g_modDirectory;

std::vector<Callback> g_frames;
std::vector<Callback> g_huds;
std::vector<AddonHostTable::MenuButton> g_buttons;
const HudCanvas* g_canvas = nullptr;

Uni2QueryNetSessionFn g_netSession = nullptr;
void* g_netSessionUser = nullptr;

std::atomic<Predicate> g_presentSkip{ nullptr };
void* g_presentSkipUser = nullptr;

const char* LevelName(int level)
{
	switch (level)
	{
	case UNI2_LOG_WARN:
		return "warning: ";
	case UNI2_LOG_ERROR:
		return "error: ";
	default:
		return "";
	}
}

ToastKind KindOf(int kind)
{
	switch (kind)
	{
	case UNI2_TOAST_SUCCESS:
		return ToastKind::Success;
	case UNI2_TOAST_WARNING:
		return ToastKind::Warning;
	case UNI2_TOAST_ERROR:
		return ToastKind::Error;
	default:
		return ToastKind::Info;
	}
}

void __stdcall HostLog(int level, const char* message)
{
	if (message != nullptr)
		LOG("Add-on: %s%s", LevelName(level), message);
}

void* __stdcall HostGetDevice()
{
	return DeviceHooks::Device();
}

void* __stdcall HostGetWindow()
{
	return DeviceHooks::Window();
}

void* __stdcall HostGetImGui()
{
	return ImGui::GetCurrentContext();
}

uintptr_t __stdcall HostRvaToAddress(uintptr_t rva)
{
	return GetGameBaseAddress() + rva;
}

bool __stdcall HostReadMemory(void* destination, uintptr_t address, size_t size)
{
	return TryReadMemory(destination, reinterpret_cast<const void*>(address), size);
}

bool __stdcall HostWriteMemory(uintptr_t address, const void* source, size_t size)
{
	return TryWriteMemory(reinterpret_cast<void*>(address), source, size);
}

void __stdcall HostRegisterFrame(void (__stdcall* callback)(void*), void* user)
{
	if (callback != nullptr)
		g_frames.push_back({ callback, user });
}

void __stdcall HostRegisterHud(void (__stdcall* callback)(void*), void* user)
{
	if (callback != nullptr)
		g_huds.push_back({ callback, user });
}

void __stdcall HostShowToast(int kind, const char* title, const char* text)
{
	if (title != nullptr && text != nullptr)
		Toast::Show(KindOf(kind), title, "%s", text);
}

void __stdcall HostNotify(const char* text)
{
	if (text != nullptr)
		NotificationBar::Add("%s", text);
}

bool __stdcall HostAddMenuButton(const char* id, const char* label, const char* summary,
	void (__stdcall* onToggle)(void*), bool (__stdcall* isOpen)(void*), void* user)
{
	if (id == nullptr || label == nullptr || onToggle == nullptr)
		return false;

	g_buttons.push_back({ id, label, summary != nullptr ? summary : "", onToggle, isOpen, user });
	return true;
}

bool __stdcall HostCreateHook(void* target, void* detour, void** original, const char* label)
{
	return HookManager::CreateAndEnableHook(target, detour, original, label != nullptr ? label : "Add-on hook");
}

bool __stdcall HostSetHookEnabled(void* target, bool enabled)
{
	return HookManager::SetHookEnabled(target, enabled);
}

int __stdcall HostGetScene()
{
	return static_cast<int>(SceneWatch::Current());
}

bool __stdcall HostIsInMatch()
{
	return GameState::IsBattleRunning();
}

bool __stdcall HostIsOnline()
{
	return GameState::IsOnline();
}

int __stdcall HostGetLocalSide()
{
	return NetLink::OwnSide();
}

int __stdcall HostGetLoadedCharacter(int side)
{
	return GameState::LoadedCharacter(side);
}

uint64_t __stdcall HostGetLocalSteamId()
{
	return SteamInterfaces::GetOwnSteamId();
}

bool __stdcall HostConfigGetString(const char* section, const char* key, const char* fallback, char* out, size_t size)
{
	if (section == nullptr || key == nullptr || out == nullptr || size == 0)
		return false;

	Ini::GetString(section, key, fallback != nullptr ? fallback : "", out, static_cast<DWORD>(size),
		Settings::IniPath().c_str());
	return true;
}

int __stdcall HostConfigGetInt(const char* section, const char* key, int fallback)
{
	if (section == nullptr || key == nullptr)
		return fallback;

	return static_cast<int>(Ini::GetInt(section, key, fallback, Settings::IniPath().c_str()));
}

void __stdcall HostConfigSetString(const char* section, const char* key, const char* value)
{
	if (section != nullptr && key != nullptr)
		Settings::SaveString(section, key, value != nullptr ? value : "");
}

void __stdcall HostConfigSetInt(const char* section, const char* key, int value)
{
	if (section != nullptr && key != nullptr)
		Settings::SaveInt(section, key, value);
}

bool QueryNetSession(uintptr_t session, NetLink::CustomSession& out)
{
	Uni2NetSessionStatus status = {};

	if (g_netSession == nullptr || !g_netSession(session, &status, g_netSessionUser))
		return false;

	out.peer.id = status.peerSteamId;
	out.peer.state = status.peerState;
	out.peer.pending = status.pendingOutput;
	out.peer.ping = status.pingMs;
	out.peer.kbps = status.kbpsSent;
	out.peer.localBehind = status.localFramesBehind;
	out.peer.remoteBehind = status.remoteFramesBehind;
	out.players = status.players;
	out.spectators = status.spectators;
	out.synchronizing = status.synchronizing;
	return true;
}

void __stdcall HostRegisterNetSession(Uni2QueryNetSessionFn callback, void* user)
{
	g_netSession = callback;
	g_netSessionUser = user;
	NetLink::SetCustomProvider(callback != nullptr ? &QueryNetSession : nullptr);
}

bool SkipPresent()
{
	const Predicate skip = g_presentSkip.load(std::memory_order_acquire);
	return skip != nullptr && skip(g_presentSkipUser);
}

void __stdcall HostSetPresentSkip(Predicate callback, void* user)
{
	g_presentSkipUser = user;
	g_presentSkip.store(callback, std::memory_order_release);
	DeviceHooks::SetPresentSkip(callback != nullptr ? &SkipPresent : nullptr);
}

float StartOf(int align, int x, float width)
{
	if (align == UNI2_TEXT_RIGHT)
		return static_cast<float>(x) - width;

	return align == UNI2_TEXT_CENTRE ? static_cast<float>(x) - width * 0.5f : static_cast<float>(x);
}

bool __stdcall HostDrawGameText(int align, int x, int y, const char* text, uint32_t colour, int, int, int scale)
{
	if (g_canvas == nullptr || text == nullptr || scale <= 0)
		return false;

	const float size = static_cast<float>(scale) / kFullTextScale;
	g_canvas->Text(text, StartOf(align, x, g_canvas->WidthOf(text, size)), static_cast<float>(y), colour, size);
	return true;
}

int __stdcall HostGetRoundIndex()
{
	uint32_t round = 0;
	const uintptr_t address = ReplayMap::Addresses().roundIndex;
	return address != 0 && TryRead(address, round) ? static_cast<int>(round) : 0;
}

const char* __stdcall HostGetGameId()
{
	return UNI2_GAME_ID_MBTL;
}

uintptr_t __stdcall HostGetGameAddress(const char* name)
{
	if (name == nullptr)
		return 0;

	const NetplayAddresses& game = NetplayMap::Addresses();

	const struct
	{
		const char* name;
		uintptr_t address;
	} table[] = {
		{ UNI2_ADDRESS_START_SESSION, reinterpret_cast<uintptr_t>(game.startSession) },
		{ UNI2_ADDRESS_PEER2PEER_CTOR, reinterpret_cast<uintptr_t>(game.backendCtor) },
		{ UNI2_ADDRESS_OPERATOR_DELETE_SIZED, reinterpret_cast<uintptr_t>(game.operatorDelete) },
		{ UNI2_ADDRESS_SERIALIZE_STATE, reinterpret_cast<uintptr_t>(game.serializeState) },
		{ UNI2_ADDRESS_GGPO_SESSION, game.session },
		{ UNI2_ADDRESS_SAVED_FRAMES, game.savedFrames },
		{ UNI2_ADDRESS_NETPLAY_FRAME, game.netplayFrame },
		{ UNI2_ADDRESS_NETPLAY_SIM_FRAME, game.simFrame },
		{ UNI2_ADDRESS_SOUND_ROLLBACK, game.soundRollback },
	};

	for (const auto& entry : table)
	{
		if (std::strcmp(entry.name, name) == 0)
			return entry.address;
	}

	return 0;
}

uint64_t __stdcall HostGetLobbyId()
{
	return NetLink::Lobby();
}

void __stdcall HostNoteNetPlayer(int side, bool local, uint64_t steamId)
{
	NetLink::NotePlayer(side, local, steamId);
}

void Run(const std::vector<Callback>& callbacks)
{
	for (const Callback& callback : callbacks)
		callback.fn(callback.user);
}

}

const Uni2AddonHost* AddonHostTable::Build()
{
	g_gameDirectory = GetGameDirectory();
	g_modDirectory = GetModRootPath();

	g_host = {};
	g_host.apiVersion = UNI2_ADDON_API_VERSION;
	g_host.imVersion = MBTL_IM_VERSION;
	g_host.gameDir = g_gameDirectory.c_str();
	g_host.modRootDir = g_modDirectory.c_str();
	g_host.log = &HostLog;
	g_host.getD3D9Device = &HostGetDevice;
	g_host.getGameWindow = &HostGetWindow;
	g_host.getImGuiContext = &HostGetImGui;
	g_host.rvaToAddress = &HostRvaToAddress;
	g_host.readMemory = &HostReadMemory;
	g_host.writeMemory = &HostWriteMemory;
	g_host.registerFrameCallback = &HostRegisterFrame;
	g_host.registerHudCallback = &HostRegisterHud;
	g_host.showToast = &HostShowToast;
	g_host.notify = &HostNotify;
	g_host.addMainMenuButton = &HostAddMenuButton;
	g_host.createHook = &HostCreateHook;
	g_host.setHookEnabled = &HostSetHookEnabled;
	g_host.getScene = &HostGetScene;
	g_host.isInMatch = &HostIsInMatch;
	g_host.isOnline = &HostIsOnline;
	g_host.getLocalSide = &HostGetLocalSide;
	g_host.getLoadedCharacter = &HostGetLoadedCharacter;
	g_host.getLocalSteamId = &HostGetLocalSteamId;
	g_host.configGetString = &HostConfigGetString;
	g_host.configGetInt = &HostConfigGetInt;
	g_host.configSetString = &HostConfigSetString;
	g_host.configSetInt = &HostConfigSetInt;
	g_host.registerNetSessionProvider = &HostRegisterNetSession;
	g_host.setPresentSkip = &HostSetPresentSkip;
	g_host.drawGameText = &HostDrawGameText;
	g_host.getRoundIndex = &HostGetRoundIndex;
	g_host.getGameId = &HostGetGameId;
	g_host.getGameAddress = &HostGetGameAddress;
	g_host.getLobbyId = &HostGetLobbyId;
	g_host.noteNetPlayer = &HostNoteNetPlayer;
	return &g_host;
}

void AddonHostTable::Clear()
{
	HostRegisterNetSession(nullptr, nullptr);
	HostSetPresentSkip(nullptr, nullptr);
	g_frames.clear();
	g_huds.clear();
	g_buttons.clear();
}

void AddonHostTable::RunFrame()
{
	Run(g_frames);
}

bool AddonHostTable::HasHud()
{
	return !g_huds.empty();
}

void AddonHostTable::RunHud(const HudCanvas& canvas)
{
	g_canvas = &canvas;
	Run(g_huds);
	g_canvas = nullptr;
}

const std::vector<AddonHostTable::MenuButton>& AddonHostTable::MenuButtons()
{
	return g_buttons;
}
