#include "D3D9/Stage/StageDrawHooks.h"

#include "Core/logger.h"
#include "D3D9/DeviceHooks.h"
#include "D3D9/Stage/PretransformedDraws.h"
#include "D3D9/Stage/ScaledTargets.h"
#include "D3D9/Stage/StageDetail.h"
#include "Hooks/MethodHook.h"

namespace {

constexpr int kDrawPrimitiveIndex = 81;
constexpr int kDrawIndexedPrimitiveIndex = 82;
constexpr int kDrawPrimitiveUPIndex = 83;
constexpr int kDrawIndexedPrimitiveUPIndex = 84;

using PretransformedDraws::DrawIndexedPrimitive_t;
using PretransformedDraws::DrawIndexedPrimitiveUP_t;
using PretransformedDraws::DrawPrimitive_t;
using PretransformedDraws::DrawPrimitiveUP_t;

MethodHook<DrawPrimitive_t> g_draw("IDirect3DDevice9::DrawPrimitive");
MethodHook<DrawIndexedPrimitive_t> g_drawIndexed("IDirect3DDevice9::DrawIndexedPrimitive");
MethodHook<DrawPrimitiveUP_t> g_drawUp("IDirect3DDevice9::DrawPrimitiveUP");
MethodHook<DrawIndexedPrimitiveUP_t> g_drawIndexedUp("IDirect3DDevice9::DrawIndexedPrimitiveUP");

bool IsScaledDraw(const IDirect3DDevice9* device)
{
	return device == DeviceHooks::Device() && PretransformedDraws::Applies();
}

HRESULT STDMETHODCALLTYPE HookedDraw(IDirect3DDevice9* device, D3DPRIMITIVETYPE type, UINT startVertex,
	UINT primitiveCount)
{
	if (IsScaledDraw(device))
		return PretransformedDraws::DrawPrimitive(device, type, startVertex, primitiveCount, g_draw.Original());

	return g_draw.Original()(device, type, startVertex, primitiveCount);
}

HRESULT STDMETHODCALLTYPE HookedDrawIndexed(IDirect3DDevice9* device, D3DPRIMITIVETYPE type, INT baseVertex,
	UINT minVertex, UINT vertexCount, UINT startIndex, UINT primitiveCount)
{
	const DrawIndexedPrimitive_t original = g_drawIndexed.Original();

	if (IsScaledDraw(device))
	{
		return PretransformedDraws::DrawIndexedPrimitive(device, type, baseVertex, minVertex, vertexCount, startIndex,
			primitiveCount, original);
	}

	if (device != DeviceHooks::Device())
		return original(device, type, baseVertex, minVertex, vertexCount, startIndex, primitiveCount);

	const bool smoothed = StageDetail::SmoothReducedComposite(device);
	const HRESULT result = original(device, type, baseVertex, minVertex, vertexCount, startIndex, primitiveCount);

	if (smoothed)
		StageDetail::EndSmoothing(device);

	StageDetail::OnIndexedDraw(device, { type, baseVertex, minVertex, vertexCount, startIndex, primitiveCount },
		original);
	return result;
}

HRESULT STDMETHODCALLTYPE HookedDrawUp(IDirect3DDevice9* device, D3DPRIMITIVETYPE type, UINT primitiveCount,
	const void* vertices, UINT stride)
{
	if (IsScaledDraw(device))
	{
		return PretransformedDraws::DrawPrimitiveUP(device, type, primitiveCount, vertices, stride,
			g_drawUp.Original());
	}

	return g_drawUp.Original()(device, type, primitiveCount, vertices, stride);
}

HRESULT STDMETHODCALLTYPE HookedDrawIndexedUp(IDirect3DDevice9* device, D3DPRIMITIVETYPE type, UINT minVertex,
	UINT vertexCount, UINT primitiveCount, const void* indices, D3DFORMAT indexFormat, const void* vertices,
	UINT stride)
{
	if (IsScaledDraw(device))
	{
		return PretransformedDraws::DrawIndexedPrimitiveUP(device, type, minVertex, vertexCount, primitiveCount,
			indices, indexFormat, vertices, stride, g_drawIndexedUp.Original());
	}

	return g_drawIndexedUp.Original()(device, type, minVertex, vertexCount, primitiveCount, indices, indexFormat,
		vertices, stride);
}

template <typename Fn>
void Hook(void** vtable, int index, MethodHook<Fn>& hook, Fn handler)
{
	if (!hook.IsLive() && !hook.Install(vtable[index], handler))
		LOG("stage resolution: could not hook %s", hook.Label());
}

}

void StageDrawHooks::Attach(IDirect3DDevice9* device)
{
	if (device == nullptr || !ScaledTargets::IsActive())
		return;

	void** const vtable = *reinterpret_cast<void***>(device);

	PretransformedDraws::Attach(device);
	Hook(vtable, kDrawPrimitiveIndex, g_draw, &HookedDraw);
	Hook(vtable, kDrawIndexedPrimitiveIndex, g_drawIndexed, &HookedDrawIndexed);
	Hook(vtable, kDrawPrimitiveUPIndex, g_drawUp, &HookedDrawUp);
	Hook(vtable, kDrawIndexedPrimitiveUPIndex, g_drawIndexedUp, &HookedDrawIndexedUp);
}
