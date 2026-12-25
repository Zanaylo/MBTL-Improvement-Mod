#include "D3D9/Direct3D12/Direct3D12.h"

#include "Core/Compat.h"
#include "Core/interfaces.h"
#include "Core/logger.h"
#include "Core/utils.h"
#include "D3D9/Direct3D12/RendererChoice.h"

#include <d3d12.h>
#include <d3d9.h>
#include <d3d9on12.h>

#include <cstdio>
#include <string>

namespace {

constexpr const char* kSection = "Video";
constexpr const char* kKey = "Renderer";
constexpr D3D_FEATURE_LEVEL kFeatureLevel = D3D_FEATURE_LEVEL_11_0;

using D3D12CreateDevice_t = HRESULT(WINAPI*)(IUnknown*, D3D_FEATURE_LEVEL, REFIID, void**);
using D3D12GetDebugInterface_t = HRESULT(WINAPI*)(REFIID, void**);

constexpr const char* kDebugVariable = "MBTL_IM_D3D12_DEBUG";
constexpr UINT64 kDebugMessagesPerCall = 20;
constexpr int kDebugMessagesLogged = 200;

ID3D12Device* g_device = nullptr;
ID3D12CommandQueue* g_queue = nullptr;
ID3D12InfoQueue* g_infoQueue = nullptr;
int g_debugMessagesLogged = 0;
bool g_running = false;
char g_status[256] = "Running on Direct3D 9.";

void Fail(const char* what, HRESULT result)
{
	sprintf_s(g_status, "%s (0x%08lx), so the game uses Direct3D 9.", what,
		static_cast<unsigned long>(result));
	LOG("[Direct3D12] %s", g_status);

	if (g_queue != nullptr)
		g_queue->Release();

	if (g_device != nullptr)
		g_device->Release();

	g_queue = nullptr;
	g_device = nullptr;
}

bool DebugLayerAsked()
{
	char value[8] = {};
	return GetEnvironmentVariableA(kDebugVariable, value, sizeof(value)) > 0 && value[0] == '1';
}

void EnableDebugLayer(HMODULE d3d12)
{
	const auto getDebug = reinterpret_cast<D3D12GetDebugInterface_t>(GetProcAddress(d3d12, "D3D12GetDebugInterface"));
	ID3D12Debug* debug = nullptr;
	const HRESULT result = getDebug == nullptr ? E_NOINTERFACE
		: getDebug(__uuidof(ID3D12Debug), reinterpret_cast<void**>(&debug));

	LOG("[Direct3D12] D3D12 debug layer asked for by %s: 0x%08lx", kDebugVariable, static_cast<unsigned long>(result));

	if (debug == nullptr)
		return;

	debug->EnableDebugLayer();
	debug->Release();
}

bool CreateDeviceAndQueue()
{
	const HMODULE d3d12 = Direct3D12::LoadSystemModule("d3d12.dll");
	const auto create = d3d12 == nullptr ? nullptr
		: reinterpret_cast<D3D12CreateDevice_t>(GetProcAddress(d3d12, "D3D12CreateDevice"));

	if (create == nullptr)
	{
		Fail("d3d12.dll or D3D12CreateDevice is missing", E_NOINTERFACE);
		return false;
	}

	if (DebugLayerAsked())
		EnableDebugLayer(d3d12);

	HRESULT result = create(nullptr, kFeatureLevel, __uuidof(ID3D12Device), reinterpret_cast<void**>(&g_device));

	if (FAILED(result))
	{
		Fail("D3D12CreateDevice failed", result);
		return false;
	}

	D3D12_COMMAND_QUEUE_DESC queueDesc = {};
	queueDesc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;

	result = g_device->CreateCommandQueue(&queueDesc, __uuidof(ID3D12CommandQueue),
		reinterpret_cast<void**>(&g_queue));

	if (FAILED(result))
	{
		Fail("CreateCommandQueue failed", result);
		return false;
	}

	g_device->QueryInterface(__uuidof(ID3D12InfoQueue), reinterpret_cast<void**>(&g_infoQueue));
	return true;
}

}

bool Direct3D12::IsChosen()
{
	return RendererChoice::Parse(g_settings.renderer) == RendererChoice::Renderer::Direct3D12;
}

void Direct3D12::GiveUp()
{
	g_settings.renderer = RendererChoice::SavedName(RendererChoice::Renderer::Direct3D9);
	Settings::SaveString(kSection, kKey, g_settings.renderer.c_str());
}

IDirect3D9* Direct3D12::CreateDirect3D9(UINT sdkVersion)
{
	if (!IsChosen())
		return nullptr;

	if (Compat::SafeMode())
	{
		sprintf_s(g_status, "Safe mode is on, so the game uses Direct3D 9.");
		return nullptr;
	}

	const HMODULE runtime = Direct3D12::LoadSystemModule("d3d9.dll");
	const auto create = runtime == nullptr ? nullptr
		: reinterpret_cast<PFN_Direct3DCreate9On12>(GetProcAddress(runtime, "Direct3DCreate9On12"));

	if (create == nullptr)
	{
		Fail("the system's d3d9.dll has no Direct3DCreate9On12", E_NOINTERFACE);
		return nullptr;
	}

	if (g_device == nullptr && !CreateDeviceAndQueue())
		return nullptr;

	D3D9ON12_ARGS args = {};
	args.Enable9On12 = TRUE;
	args.pD3D12Device = g_device;
	args.ppD3D12Queues[0] = g_queue;
	args.NumQueues = 1;

	IDirect3D9* const d3d9 = create(sdkVersion, &args, 1);

	if (d3d9 == nullptr)
	{
		Fail("Direct3DCreate9On12 returned nothing", E_FAIL);
		return nullptr;
	}

	g_running = true;
	sprintf_s(g_status, "Running on Direct3D 12.");
	LOG("[Direct3D12] %s (device 0x%p, queue 0x%p, sdk %u)", g_status, static_cast<void*>(g_device),
		static_cast<void*>(g_queue), sdkVersion);

	return d3d9;
}

HMODULE Direct3D12::LoadSystemModule(const char* name)
{
	return LoadLibraryA((GetSystemDirectoryPath() + name).c_str());
}

bool Direct3D12::IsRunning()
{
	return g_running;
}

const char* Direct3D12::StatusText()
{
	return g_status;
}

ID3D12Device* Direct3D12::Device()
{
	return g_device;
}

ID3D12CommandQueue* Direct3D12::Queue()
{
	return g_queue;
}

void Direct3D12::LogDebugMessages()
{
	if (g_infoQueue == nullptr || g_debugMessagesLogged >= kDebugMessagesLogged)
		return;

	const UINT64 stored = g_infoQueue->GetNumStoredMessages();
	const UINT64 count = stored < kDebugMessagesPerCall ? stored : kDebugMessagesPerCall;

	for (UINT64 index = 0; index < count && g_debugMessagesLogged < kDebugMessagesLogged; ++index)
	{
		SIZE_T length = 0;
		g_infoQueue->GetMessage(index, nullptr, &length);

		std::string buffer(length, '\0');
		auto* const message = reinterpret_cast<D3D12_MESSAGE*>(buffer.data());

		if (FAILED(g_infoQueue->GetMessage(index, message, &length)) || message->Severity > D3D12_MESSAGE_SEVERITY_ERROR)
			continue;

		LOG("[Direct3D12] debug layer, severity %d: %.*s", static_cast<int>(message->Severity),
			static_cast<int>(message->DescriptionByteLength), message->pDescription);
		++g_debugMessagesLogged;
	}

	g_infoQueue->ClearStoredMessages();
}
