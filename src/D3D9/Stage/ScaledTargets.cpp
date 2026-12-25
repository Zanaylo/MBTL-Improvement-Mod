#include "D3D9/Stage/ScaledTargets.h"

#include "Core/interfaces.h"
#include "Core/logger.h"
#include "D3D9/DeviceHooks.h"
#include "D3D9/Stage/ScaledDeviceState.h"
#include "D3D9/Stage/StageTargetRule.h"
#include "D3D9/Stage/TargetSizeMask.h"
#include "Performance/StageResolution.h"
#include "Performance/PotatoMode.h"
#include "Hooks/MethodHook.h"

#include <Windows.h>

#include <cstdio>
#include <new>

namespace {

constexpr GUID kReleaseNoticeKey = { 0x4254a3d6, 0xf091, 0x4641, { 0xad, 0xa5, 0x0e, 0x41, 0xd2, 0x51, 0x47, 0xb6 } };

constexpr int kSetRenderTargetIndex = 37;

constexpr int kMaxTargets = 32;
constexpr unsigned kNoMsaaWidth = 2560;

using RenderTargetPool::CreateSurface_t;
using RenderTargetPool::CreateTexture_t;
using SetRenderTarget_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, DWORD, IDirect3DSurface9*);

MethodHook<SetRenderTarget_t> g_setRenderTargetHook("IDirect3DDevice9::SetRenderTarget");

struct Target
{
	const void* surface;
	const void* texture;
};

SRWLOCK g_lock = SRWLOCK_INIT;
Target g_targets[kMaxTargets] = {};
int g_targetCount = 0;

bool g_attached = false;
bool g_active = false;
int g_level = StageResolution::kGame;
unsigned g_width = StageResolution::kGameWidth;
unsigned g_height = StageResolution::kGameHeight;
float g_scaleX = 1.0f;
float g_scaleY = 1.0f;

bool g_boundScaled = false;
bool g_reportedNoReleaseNotice = false;

int g_scaledCreations = 0;
int g_refusedCreations = 0;

char g_status[192] = "off";

class SharedLock
{
public:
	SharedLock() { AcquireSRWLockShared(&g_lock); }
	~SharedLock() { ReleaseSRWLockShared(&g_lock); }

	SharedLock(const SharedLock&) = delete;
	SharedLock& operator=(const SharedLock&) = delete;
};

class ExclusiveLock
{
public:
	ExclusiveLock() { AcquireSRWLockExclusive(&g_lock); }
	~ExclusiveLock() { ReleaseSRWLockExclusive(&g_lock); }

	ExclusiveLock(const ExclusiveLock&) = delete;
	ExclusiveLock& operator=(const ExclusiveLock&) = delete;
};

// On Direct3D 12 the real back buffer has the stage's own format, so the scene is told apart by the format the game was shown.
bool ShouldScale(bool madeByMod, UINT width, UINT height, D3DFORMAT format)
{
	return g_active && !madeByMod &&
		StageTargetRule::IsStageTarget(width, height, format, DeviceHooks::GameBackBufferFormat());
}

void ForgetLocked(const void* identity)
{
	for (int i = 0; i < g_targetCount; ++i)
	{
		if (g_targets[i].surface != identity && g_targets[i].texture != identity)
			continue;

		g_targets[i] = g_targets[--g_targetCount];
		--i;
	}
}

void Forget(const void* identity)
{
	if (identity == nullptr)
		return;

	ExclusiveLock lock;
	ForgetLocked(identity);
}

class ReleaseNotice final : public IUnknown
{
public:
	static bool Attach(IDirect3DResource9* resource)
	{
		ReleaseNotice* const notice = new (std::nothrow) ReleaseNotice(resource);

		if (notice == nullptr)
			return false;

		const HRESULT result = resource->SetPrivateData(kReleaseNoticeKey, static_cast<IUnknown*>(notice),
			sizeof(IUnknown*), D3DSPD_IUNKNOWN);

		if (FAILED(result))
			notice->m_identity = nullptr;

		notice->Release();
		return SUCCEEDED(result);
	}

	HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** object) override
	{
		if (object == nullptr)
			return E_POINTER;

		*object = nullptr;

		if (!IsEqualIID(id, IID_IUnknown))
			return E_NOINTERFACE;

		*object = static_cast<IUnknown*>(this);
		AddRef();
		return S_OK;
	}

	ULONG STDMETHODCALLTYPE AddRef() override
	{
		return static_cast<ULONG>(InterlockedIncrement(&m_references));
	}

	ULONG STDMETHODCALLTYPE Release() override
	{
		const LONG remaining = InterlockedDecrement(&m_references);

		if (remaining != 0)
			return static_cast<ULONG>(remaining);

		Forget(m_identity);
		delete this;
		return 0;
	}

private:
	explicit ReleaseNotice(const void* identity) : m_identity(identity) {}
	~ReleaseNotice() = default;

	const void* m_identity;
	LONG m_references = 1;
};

void ForgetOnRelease(IDirect3DResource9* resource)
{
	if (ReleaseNotice::Attach(resource) || g_reportedNoReleaseNotice)
		return;

	g_reportedNoReleaseNotice = true;
	LOG("stage resolution: the device keeps no private data, freed targets stay in the list (0x%p)",
		static_cast<void*>(resource));
}

void Remember(const void* surface, const void* texture)
{
	ExclusiveLock lock;
	ForgetLocked(surface);

	if (g_targetCount >= kMaxTargets)
	{
		LOG("stage resolution: more than %d scaled targets, the newest one is not tracked", kMaxTargets);
		return;
	}

	g_targets[g_targetCount++] = { surface, texture };
	++g_scaledCreations;
}

void ForgetLevelOf(IDirect3DTexture9* texture)
{
	IDirect3DSurface9* level = nullptr;

	if (FAILED(texture->GetSurfaceLevel(0, &level)) || level == nullptr)
		return;

	Forget(level);
	level->Release();
}

void RememberTexture(IDirect3DTexture9* texture)
{
	IDirect3DSurface9* level = nullptr;

	if (FAILED(texture->GetSurfaceLevel(0, &level)) || level == nullptr)
		return;

	TargetSizeMask::Watch(texture);
	TargetSizeMask::Watch(level);
	ForgetOnRelease(texture);
	Remember(level, texture);
	level->Release();
}

void ReportRefusal(const char* what, HRESULT result)
{
	++g_refusedCreations;
	LOG("stage resolution: %s at %ux%u refused (0x%08lx), kept at 1280x720", what, g_width, g_height,
		static_cast<unsigned long>(result));
}

HRESULT CreateScaledSurface(bool madeByMod, const CreateSurface_t original, bool depthStencil, const char* what,
	IDirect3DDevice9* device, UINT width, UINT height, D3DFORMAT format, D3DMULTISAMPLE_TYPE multisample,
	DWORD quality, BOOL flag, IDirect3DSurface9** surface, HANDLE* shared)
{
	const auto acquire = depthStencil ? &RenderTargetPool::AcquireDepthStencil : &RenderTargetPool::AcquireRenderTarget;

	if (!ShouldScale(madeByMod, width, height, format))
	{
		const HRESULT result = acquire(original, device, width, height, format, multisample, quality, flag, surface,
			shared);

		if (SUCCEEDED(result) && surface != nullptr)
			Forget(*surface);

		return result;
	}

	D3DMULTISAMPLE_TYPE actualMultisample = multisample;
	DWORD actualQuality = quality;
	if (g_width >= kNoMsaaWidth && actualMultisample != D3DMULTISAMPLE_NONE)
	{
		actualMultisample = D3DMULTISAMPLE_NONE;
		actualQuality = 0;
	}

	const HRESULT scaled = acquire(original, device, g_width, g_height, format, actualMultisample, actualQuality,
		flag, surface, shared);

	if (SUCCEEDED(scaled) && surface != nullptr && *surface != nullptr)
	{
		TargetSizeMask::Watch(*surface);
		ForgetOnRelease(*surface);
		Remember(*surface, nullptr);
		LOG("stage resolution: %s format %d multisample %d created at %ux%u (0x%p)", what,
			static_cast<int>(format), static_cast<int>(actualMultisample), g_width, g_height,
			static_cast<void*>(*surface));
		return scaled;
	}

	ReportRefusal(what, scaled);
	return acquire(original, device, width, height, format, multisample, quality, flag, surface, shared);
}

HRESULT STDMETHODCALLTYPE HookedSetRenderTarget(IDirect3DDevice9* device, DWORD index,
	IDirect3DSurface9* surface)
{
	const HRESULT result = g_setRenderTargetHook.Original()(device, index, surface);

	if (index == 0 && SUCCEEDED(result))
		g_boundScaled = ScaledTargets::IsScaled(surface);

	return result;
}

template <typename Fn, typename Handler>
void Hook(void** vtable, int index, MethodHook<Fn>& hook, Handler handler)
{
	if (hook.IsLive() || hook.Install(vtable[index], handler))
		return;

	LOG("stage resolution: could not hook %s", hook.Label());
}

int WantedLevel()
{
	const int level = StageResolution::Clamp(g_settings.stageResolution);
	return StageResolution::Replaces(level, PotatoMode::IsActive()) ? level : StageResolution::kGame;
}

void ChooseSize()
{
	g_level = WantedLevel();
	g_active = g_level != StageResolution::kGame;

	const StageResolution::Size size = StageResolution::SizeOf(g_level);
	g_width = size.width;
	g_height = size.height;
	g_scaleX = static_cast<float>(g_width) / static_cast<float>(StageResolution::kGameWidth);
	g_scaleY = static_cast<float>(g_height) / static_cast<float>(StageResolution::kGameHeight);
}

}

HRESULT ScaledTargets::CreateTexture(bool madeByMod, CreateTexture_t original, IDirect3DDevice9* device, UINT width, UINT height,
	UINT levels, DWORD usage, D3DFORMAT format, D3DPOOL pool, IDirect3DTexture9** texture, HANDLE* shared)
{
	const bool renderTarget = (usage & D3DUSAGE_RENDERTARGET) != 0;

	if (!renderTarget || !ShouldScale(madeByMod, width, height, format))
	{
		const HRESULT result = RenderTargetPool::AcquireTexture(original, device, width, height, levels, usage,
			format, pool, texture, shared);

		if (g_active && renderTarget && SUCCEEDED(result) && texture != nullptr && *texture != nullptr)
		{
			Forget(*texture);
			ForgetLevelOf(*texture);
		}

		return result;
	}

	const HRESULT scaled = RenderTargetPool::AcquireTexture(original, device, g_width, g_height, levels, usage,
		format, pool, texture, shared);

	if (SUCCEEDED(scaled) && texture != nullptr && *texture != nullptr)
	{
		Forget(*texture);
		RememberTexture(*texture);
		LOG("stage resolution: render target texture format %d created at %ux%u", static_cast<int>(format), g_width,
			g_height);
		return scaled;
	}

	ReportRefusal("render target texture", scaled);
	return RenderTargetPool::AcquireTexture(original, device, width, height, levels, usage, format, pool, texture,
		shared);
}

HRESULT ScaledTargets::CreateRenderTarget(bool madeByMod, CreateSurface_t original, IDirect3DDevice9* device, UINT width, UINT height,
	D3DFORMAT format, D3DMULTISAMPLE_TYPE multisample, DWORD quality, BOOL lockable, IDirect3DSurface9** surface,
	HANDLE* shared)
{
	return CreateScaledSurface(madeByMod, original, false, "render target", device, width, height, format, multisample, quality,
		lockable, surface, shared);
}

HRESULT ScaledTargets::CreateDepthStencil(bool madeByMod, CreateSurface_t original, IDirect3DDevice9* device, UINT width, UINT height,
	D3DFORMAT format, D3DMULTISAMPLE_TYPE multisample, DWORD quality, BOOL discard, IDirect3DSurface9** surface,
	HANDLE* shared)
{
	return CreateScaledSurface(madeByMod, original, true, "depth stencil", device, width, height, format, multisample, quality,
		discard, surface, shared);
}

void ScaledTargets::Attach(IDirect3DDevice9* device)
{
	if (g_attached || device == nullptr)
		return;

	g_attached = true;
	ChooseSize();

	if (!g_active)
	{
		snprintf(g_status, sizeof(g_status), "1280x720, the game's own size");
		return;
	}

	void** const vtable = *reinterpret_cast<void***>(device);

	Hook(vtable, kSetRenderTargetIndex, g_setRenderTargetHook, &HookedSetRenderTarget);
	ScaledDeviceState::Attach(device);

	LOG("stage resolution: the stage targets will be created at %ux%u", g_width, g_height);
}

void ScaledTargets::OnDeviceLost()
{
	ExclusiveLock lock;
	g_targetCount = 0;
	g_boundScaled = false;
}

bool ScaledTargets::IsActive()
{
	return g_active;
}

bool ScaledTargets::NeedsRestart()
{
	return g_attached && WantedLevel() != g_level;
}

bool ScaledTargets::IsReduced()
{
	return g_active && g_width < StageResolution::kGameWidth;
}

unsigned ScaledTargets::Width()
{
	return g_width;
}

unsigned ScaledTargets::Height()
{
	return g_height;
}

float ScaledTargets::ScaleX()
{
	return g_scaleX;
}

float ScaledTargets::ScaleY()
{
	return g_scaleY;
}

bool ScaledTargets::IsRegistered(const IDirect3DSurface9* surface)
{
	if (surface == nullptr || g_targetCount == 0)
		return false;

	SharedLock lock;

	for (int i = 0; i < g_targetCount; ++i)
	{
		if (g_targets[i].surface == surface)
			return true;
	}

	return false;
}

bool ScaledTargets::IsScaled(IDirect3DSurface9* surface)
{
	if (!IsRegistered(surface))
		return false;

	D3DSURFACE_DESC desc = {};
	return TargetSizeMask::RealDesc(surface, desc) && desc.Width == g_width && desc.Height == g_height;
}

bool ScaledTargets::IsScaledTexture(const IDirect3DBaseTexture9* texture)
{
	if (texture == nullptr || g_targetCount == 0)
		return false;

	SharedLock lock;

	for (int i = 0; i < g_targetCount; ++i)
	{
		if (g_targets[i].texture == texture)
			return true;
	}

	return false;
}

bool ScaledTargets::BoundIsScaled()
{
	return g_boundScaled;
}

LONG ScaledTargets::ToScaledX(LONG value)
{
	return StageTargetRule::Scale(value, g_scaleX);
}

LONG ScaledTargets::ToScaledY(LONG value)
{
	return StageTargetRule::Scale(value, g_scaleY);
}

LONG ScaledTargets::ToBaseX(LONG value)
{
	return StageTargetRule::Scale(value, 1.0f / g_scaleX);
}

LONG ScaledTargets::ToBaseY(LONG value)
{
	return StageTargetRule::Scale(value, 1.0f / g_scaleY);
}

const char* ScaledTargets::GetStatusText()
{
	if (!g_active)
		return g_status;

	snprintf(g_status, sizeof(g_status), "%ux%u, %d stage targets made, %d alive, %d refused by the device",
		g_width, g_height, g_scaledCreations, g_targetCount, g_refusedCreations);
	return g_status;
}
