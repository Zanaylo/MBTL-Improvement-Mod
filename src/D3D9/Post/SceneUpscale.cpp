#include "D3D9/Post/SceneUpscale.h"

#include "Core/interfaces.h"
#include "Core/logger.h"
#include "D3D9/Post/DeviceState.h"
#include "D3D9/Post/FullScreenPass.h"
#include "D3D9/Post/ScratchTarget.h"
#include "D3D9/Post/Shaders/StageDetailShader.h"
#include "D3D9/Post/UpscaleFilter.h"
#include "D3D9/Stage/StageDetail.h"
#include "Game/GameOffsets.h"

#include <cstdarg>
#include <cstdio>

namespace {

constexpr int kMaxPassesPerFrame = 2;
constexpr float kVisibilitySensitivity = 10.0f;
constexpr float kDarkestStage = 0.04f;
constexpr DWORD kFirstDetailStage = 2;
constexpr DWORD kDetailStages = 2;

PixelShaderHandle g_shader;
PixelShaderHandle g_detailShader;
ScratchTarget g_target;
ScratchTarget g_upscaled;
DeviceState g_state;

int g_kind = UpscaleFilter::Kind_Off;

IDirect3DBaseTexture9* g_source = nullptr;
int g_passesThisFrame = 0;
bool g_reportedThisFrame = false;
bool g_running = false;
bool g_failed = false;
bool g_announced = false;

char g_status[224] = "off";

void Report(const char* format, ...)
{
	va_list arguments;
	va_start(arguments, format);
	vsnprintf(g_status, sizeof(g_status), format, arguments);
	va_end(arguments);

	g_reportedThisFrame = true;
}

int WantedKind()
{
	return UpscaleFilter::Clamp(g_settings.upscaleFilter);
}

int EffectiveKind()
{
	const int wanted = WantedKind();

	return wanted == UpscaleFilter::Kind_Off && StageDetail::IsReady() ? UpscaleFilter::Kind_Bicubic : wanted;
}

bool EnsurePass(IDirect3DDevice9* device, int kind)
{
	const void* bytecode = UpscaleFilter::GetBytecode(kind);

	if (bytecode == nullptr)
		return false;

	if (g_shader.Ensure(device, bytecode))
	{
		g_kind = kind;
		return true;
	}

	Report("your GPU cannot run %s (needs pixel shader 3.0)",
		UpscaleFilter::GetName(kind));
	return false;
}

IDirect3DTexture9* AsRenderTargetTexture(IDirect3DBaseTexture9* texture, D3DSURFACE_DESC& outDesc)
{
	if (texture == nullptr || texture->GetType() != D3DRTYPE_TEXTURE)
		return nullptr;

	IDirect3DTexture9* flat = static_cast<IDirect3DTexture9*>(texture);

	if (FAILED(flat->GetLevelDesc(0, &outDesc)) || (outDesc.Usage & D3DUSAGE_RENDERTARGET) == 0)
		return nullptr;

	return flat;
}

bool IsSceneTarget(const D3DSURFACE_DESC& desc)
{
	return desc.Width == static_cast<unsigned>(GameOffsets::Render::kSceneWidth) &&
		desc.Height == static_cast<unsigned>(GameOffsets::Render::kSceneHeight);
}

bool TargetIsBackBuffer(IDirect3DDevice9* device, D3DSURFACE_DESC& outDesc)
{
	IDirect3DSurface9* current = nullptr;
	if (FAILED(device->GetRenderTarget(0, &current)) || current == nullptr)
		return false;

	IDirect3DSurface9* backBuffer = nullptr;
	if (FAILED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &backBuffer)) ||
		backBuffer == nullptr)
	{
		current->Release();
		return false;
	}

	const bool same = current == backBuffer && SUCCEEDED(backBuffer->GetDesc(&outDesc));

	backBuffer->Release();
	current->Release();
	return same;
}

void Upscale(IDirect3DDevice9* device, IDirect3DBaseTexture9* source, const D3DSURFACE_DESC& sourceDesc,
	const ScratchTarget& target)
{
	const float width = static_cast<float>(sourceDesc.Width);
	const float height = static_cast<float>(sourceDesc.Height);

	device->SetRenderTarget(0, target.Surface());
	FullScreenQuad::SetConstant(device, 0, width, height, 1.0f / width, 1.0f / height);
	FullScreenQuad::Draw(device, g_shader.Get(), source, target.Width(), target.Height(),
		UpscaleFilter::WantsLinear(g_kind));
}

void BindDetailTexture(IDirect3DDevice9* device, DWORD stage, IDirect3DBaseTexture9* texture)
{
	device->SetTexture(stage, texture);
	device->SetSamplerState(stage, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
	device->SetSamplerState(stage, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
	device->SetSamplerState(stage, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
	device->SetSamplerState(stage, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
	device->SetSamplerState(stage, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
	device->SetSamplerState(stage, D3DSAMP_SRGBTEXTURE, FALSE);
}

void Combine(IDirect3DDevice9* device, IDirect3DBaseTexture9* source)
{
	IDirect3DBaseTexture9* const detail[kDetailStages] = { source, StageDetail::Snapshot() };

	for (DWORD i = 0; i < kDetailStages; ++i)
		BindDetailTexture(device, kFirstDetailStage + i, detail[i]);

	device->SetRenderTarget(0, g_target.Surface());
	FullScreenQuad::SetConstant(device, 0, kVisibilitySensitivity, kDarkestStage, 0.0f, 0.0f);
	FullScreenQuad::Draw(device, g_detailShader.Get(), g_upscaled.Texture(), g_target.Width(), g_target.Height(),
		true, StageDetail::Detailed());
}

bool WantsDetail(IDirect3DDevice9* device, const D3DSURFACE_DESC& sourceDesc, const D3DSURFACE_DESC& backBufferDesc)
{
	return StageDetail::IsReady() && g_detailShader.Ensure(device, kStageDetailShader) &&
		g_upscaled.Ensure(device, backBufferDesc.Width, backBufferDesc.Height, sourceDesc.Format);
}

bool Run(IDirect3DDevice9* device, IDirect3DTexture9* source, const D3DSURFACE_DESC& sourceDesc,
	const D3DSURFACE_DESC& backBufferDesc)
{
	if (!g_target.Ensure(device, backBufferDesc.Width, backBufferDesc.Height, sourceDesc.Format))
	{
		Report("out of video memory (%ux%u)", backBufferDesc.Width, backBufferDesc.Height);
		return false;
	}

	const bool detailed = WantsDetail(device, sourceDesc, backBufferDesc);

	if (!g_state.Capture(device))
		return false;

	const bool opened = SUCCEEDED(device->BeginScene());

	device->SetDepthStencilSurface(nullptr);
	Upscale(device, source, sourceDesc, detailed ? g_upscaled : g_target);

	if (detailed)
		Combine(device, source);

	if (opened)
		device->EndScene();

	g_state.Restore();
	return true;
}

}

IDirect3DBaseTexture9* SceneUpscale::OnSetTexture(IDirect3DDevice9* device, DWORD stage,
	IDirect3DBaseTexture9* texture)
{
	const int kind = EffectiveKind();

	if (kind == UpscaleFilter::Kind_Off || g_running || g_failed || stage != 0 || device == nullptr)
		return texture;

	if (texture != nullptr && texture == g_source)
		return g_target.Texture();

	if (g_passesThisFrame >= kMaxPassesPerFrame)
		return texture;

	D3DSURFACE_DESC sourceDesc = {};
	IDirect3DTexture9* source = AsRenderTargetTexture(texture, sourceDesc);
	if (source == nullptr)
		return texture;

	if (!IsSceneTarget(sourceDesc))
		return texture;

	D3DSURFACE_DESC backBufferDesc = {};
	if (!TargetIsBackBuffer(device, backBufferDesc))
		return texture;

	if (backBufferDesc.Width <= sourceDesc.Width || backBufferDesc.Height <= sourceDesc.Height)
	{
		Report("not working: the scene is %ux%u and the drawing size is only %ux%u, so there is "
			"nothing to upscale. Raise the output resolution", sourceDesc.Width,
			sourceDesc.Height, backBufferDesc.Width, backBufferDesc.Height);
		return texture;
	}

	if (!EnsurePass(device, kind))
	{
		g_failed = true;
		LOG("[SceneUpscale] %s", g_status);
		return texture;
	}

	g_running = true;
	const bool ran = Run(device, source, sourceDesc, backBufferDesc);
	g_running = false;

	if (!ran)
		return texture;

	g_source = texture;
	++g_passesThisFrame;

	Report("%s, %ux%u to %ux%u%s", UpscaleFilter::GetName(g_kind), sourceDesc.Width,
		sourceDesc.Height, g_target.Width(), g_target.Height(),
		StageDetail::IsReady() ? ", stage at its own resolution" : "");

	if (!g_announced)
	{
		g_announced = true;
		LOG("[SceneUpscale] %s", g_status);
	}

	return g_target.Texture();
}

void SceneUpscale::OnPresent()
{
	if (WantedKind() == UpscaleFilter::Kind_Off)
		snprintf(g_status, sizeof(g_status), "off");
	else if (!g_reportedThisFrame && !g_failed)
		snprintf(g_status, sizeof(g_status), "waiting for the scene to draw");

	g_source = nullptr;
	g_passesThisFrame = 0;
	g_reportedThisFrame = false;
}

void SceneUpscale::OnDeviceLost()
{
	g_state.Release();
	g_target.Release();
	g_upscaled.Release();
	g_source = nullptr;
	g_passesThisFrame = 0;
}

void SceneUpscale::Shutdown()
{
	OnDeviceLost();

	g_shader.Release();
	g_detailShader.Release();
	g_kind = UpscaleFilter::Kind_Off;
	g_announced = false;
}

const char* SceneUpscale::GetStatusText()
{
	return g_status;
}
