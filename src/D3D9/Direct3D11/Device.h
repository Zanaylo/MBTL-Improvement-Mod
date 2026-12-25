#pragma once

#include "D3D9/Direct3D11/Renderer.h"
#include "D3D9/Direct3D11/StateBlock.h"
#include "D3D9/Direct3D11/SwapChain.h"

#include <d3d9.h>

#include <memory>
#include <vector>

namespace Device11
{
	class Device;

	class ScreenChain final : public IDirect3DSwapChain9
	{
	public:
		explicit ScreenChain(Device& device) : m_device(device) {}

		HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** out) override;
		ULONG STDMETHODCALLTYPE AddRef() override;
		ULONG STDMETHODCALLTYPE Release() override;
		HRESULT STDMETHODCALLTYPE Present(const RECT* source, const RECT* target, HWND window, const RGNDATA* dirty, DWORD flags) override;
		HRESULT STDMETHODCALLTYPE GetFrontBufferData(IDirect3DSurface9* target) override;
		HRESULT STDMETHODCALLTYPE GetBackBuffer(UINT index, D3DBACKBUFFER_TYPE type, IDirect3DSurface9** surface) override;
		HRESULT STDMETHODCALLTYPE GetRasterStatus(D3DRASTER_STATUS* status) override;
		HRESULT STDMETHODCALLTYPE GetDisplayMode(D3DDISPLAYMODE* mode) override;
		HRESULT STDMETHODCALLTYPE GetDevice(IDirect3DDevice9** device) override;
		HRESULT STDMETHODCALLTYPE GetPresentParameters(D3DPRESENT_PARAMETERS* parameters) override;

	private:
		Device& m_device;
	};

	class Device final : public Counted<IDirect3DDevice9>
	{
	public:
		Device(const Gpu& gpu, IDirect3D9* direct3D, const D3DDEVICE_CREATION_PARAMETERS& creation);
		~Device() override;

		HRESULT Start(D3DPRESENT_PARAMETERS& parameters);
		PipelineState& State() { return m_state; }
		void OnStateReplaced() { m_renderer.MarkDirty(Dirty_All); }
		const D3DPRESENT_PARAMETERS& Parameters() const { return m_parameters; }

		HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** out) override;
		ULONG STDMETHODCALLTYPE AddRef() override { return TakeReference(); }
		ULONG STDMETHODCALLTYPE Release() override { return DropReference(); }

		HRESULT STDMETHODCALLTYPE TestCooperativeLevel() override;
		UINT STDMETHODCALLTYPE GetAvailableTextureMem() override;
		HRESULT STDMETHODCALLTYPE EvictManagedResources() override { return D3D_OK; }
		HRESULT STDMETHODCALLTYPE GetDirect3D(IDirect3D9** direct3D) override;
		HRESULT STDMETHODCALLTYPE GetDeviceCaps(D3DCAPS9* caps) override;
		HRESULT STDMETHODCALLTYPE GetDisplayMode(UINT chain, D3DDISPLAYMODE* mode) override;
		HRESULT STDMETHODCALLTYPE GetCreationParameters(D3DDEVICE_CREATION_PARAMETERS* parameters) override;
		HRESULT STDMETHODCALLTYPE SetCursorProperties(UINT x, UINT y, IDirect3DSurface9* picture) override;
		void STDMETHODCALLTYPE SetCursorPosition(int x, int y, DWORD flags) override;
		BOOL STDMETHODCALLTYPE ShowCursor(BOOL show) override;
		HRESULT STDMETHODCALLTYPE CreateAdditionalSwapChain(D3DPRESENT_PARAMETERS* parameters, IDirect3DSwapChain9** chain) override;
		HRESULT STDMETHODCALLTYPE GetSwapChain(UINT index, IDirect3DSwapChain9** chain) override;
		UINT STDMETHODCALLTYPE GetNumberOfSwapChains() override { return 1; }
		HRESULT STDMETHODCALLTYPE Reset(D3DPRESENT_PARAMETERS* parameters) override;
		HRESULT STDMETHODCALLTYPE Present(const RECT* source, const RECT* target, HWND window, const RGNDATA* dirty) override;
		HRESULT STDMETHODCALLTYPE GetBackBuffer(UINT chain, UINT index, D3DBACKBUFFER_TYPE type, IDirect3DSurface9** surface) override;
		HRESULT STDMETHODCALLTYPE GetRasterStatus(UINT chain, D3DRASTER_STATUS* status) override;
		HRESULT STDMETHODCALLTYPE SetDialogBoxMode(BOOL enable) override;
		void STDMETHODCALLTYPE SetGammaRamp(UINT chain, DWORD flags, const D3DGAMMARAMP* ramp) override;
		void STDMETHODCALLTYPE GetGammaRamp(UINT chain, D3DGAMMARAMP* ramp) override;

		HRESULT STDMETHODCALLTYPE CreateTexture(UINT width, UINT height, UINT levels, DWORD usage, D3DFORMAT format, D3DPOOL pool,
			IDirect3DTexture9** texture, HANDLE* shared) override;
		HRESULT STDMETHODCALLTYPE CreateVolumeTexture(UINT, UINT, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL, IDirect3DVolumeTexture9**,
			HANDLE*) override;
		HRESULT STDMETHODCALLTYPE CreateCubeTexture(UINT, UINT, DWORD, D3DFORMAT, D3DPOOL, IDirect3DCubeTexture9**, HANDLE*) override;
		HRESULT STDMETHODCALLTYPE CreateVertexBuffer(UINT bytes, DWORD usage, DWORD fvf, D3DPOOL pool, IDirect3DVertexBuffer9** buffer,
			HANDLE* shared) override;
		HRESULT STDMETHODCALLTYPE CreateIndexBuffer(UINT bytes, DWORD usage, D3DFORMAT format, D3DPOOL pool, IDirect3DIndexBuffer9** buffer,
			HANDLE* shared) override;
		HRESULT STDMETHODCALLTYPE CreateRenderTarget(UINT width, UINT height, D3DFORMAT format, D3DMULTISAMPLE_TYPE multisample, DWORD quality,
			BOOL lockable, IDirect3DSurface9** surface, HANDLE* shared) override;
		HRESULT STDMETHODCALLTYPE CreateDepthStencilSurface(UINT width, UINT height, D3DFORMAT format, D3DMULTISAMPLE_TYPE multisample,
			DWORD quality, BOOL discard, IDirect3DSurface9** surface, HANDLE* shared) override;
		HRESULT STDMETHODCALLTYPE UpdateSurface(IDirect3DSurface9* source, const RECT* area, IDirect3DSurface9* target, const POINT* at) override;
		HRESULT STDMETHODCALLTYPE UpdateTexture(IDirect3DBaseTexture9* source, IDirect3DBaseTexture9* target) override;
		HRESULT STDMETHODCALLTYPE GetRenderTargetData(IDirect3DSurface9* source, IDirect3DSurface9* target) override;
		HRESULT STDMETHODCALLTYPE GetFrontBufferData(UINT chain, IDirect3DSurface9* target) override;
		HRESULT STDMETHODCALLTYPE StretchRect(IDirect3DSurface9* source, const RECT* from, IDirect3DSurface9* target, const RECT* to,
			D3DTEXTUREFILTERTYPE filter) override;
		HRESULT STDMETHODCALLTYPE ColorFill(IDirect3DSurface9* surface, const RECT* area, D3DCOLOR colour) override;
		HRESULT STDMETHODCALLTYPE CreateOffscreenPlainSurface(UINT width, UINT height, D3DFORMAT format, D3DPOOL pool,
			IDirect3DSurface9** surface, HANDLE* shared) override;

		HRESULT STDMETHODCALLTYPE SetRenderTarget(DWORD index, IDirect3DSurface9* surface) override;
		HRESULT STDMETHODCALLTYPE GetRenderTarget(DWORD index, IDirect3DSurface9** surface) override;
		HRESULT STDMETHODCALLTYPE SetDepthStencilSurface(IDirect3DSurface9* surface) override;
		HRESULT STDMETHODCALLTYPE GetDepthStencilSurface(IDirect3DSurface9** surface) override;
		HRESULT STDMETHODCALLTYPE BeginScene() override;
		HRESULT STDMETHODCALLTYPE EndScene() override;
		HRESULT STDMETHODCALLTYPE Clear(DWORD count, const D3DRECT* rects, DWORD flags, D3DCOLOR colour, float depth, DWORD stencil) override;

		HRESULT STDMETHODCALLTYPE SetTransform(D3DTRANSFORMSTATETYPE state, const D3DMATRIX* matrix) override;
		HRESULT STDMETHODCALLTYPE GetTransform(D3DTRANSFORMSTATETYPE state, D3DMATRIX* matrix) override;
		HRESULT STDMETHODCALLTYPE MultiplyTransform(D3DTRANSFORMSTATETYPE state, const D3DMATRIX* matrix) override;
		HRESULT STDMETHODCALLTYPE SetViewport(const D3DVIEWPORT9* viewport) override;
		HRESULT STDMETHODCALLTYPE GetViewport(D3DVIEWPORT9* viewport) override;
		HRESULT STDMETHODCALLTYPE SetMaterial(const D3DMATERIAL9* material) override;
		HRESULT STDMETHODCALLTYPE GetMaterial(D3DMATERIAL9* material) override;
		HRESULT STDMETHODCALLTYPE SetLight(DWORD index, const D3DLIGHT9* light) override;
		HRESULT STDMETHODCALLTYPE GetLight(DWORD index, D3DLIGHT9* light) override;
		HRESULT STDMETHODCALLTYPE LightEnable(DWORD index, BOOL enable) override;
		HRESULT STDMETHODCALLTYPE GetLightEnable(DWORD index, BOOL* enable) override;
		HRESULT STDMETHODCALLTYPE SetClipPlane(DWORD index, const float* plane) override;
		HRESULT STDMETHODCALLTYPE GetClipPlane(DWORD index, float* plane) override;
		HRESULT STDMETHODCALLTYPE SetRenderState(D3DRENDERSTATETYPE state, DWORD value) override;
		HRESULT STDMETHODCALLTYPE GetRenderState(D3DRENDERSTATETYPE state, DWORD* value) override;
		HRESULT STDMETHODCALLTYPE CreateStateBlock(D3DSTATEBLOCKTYPE type, IDirect3DStateBlock9** block) override;
		HRESULT STDMETHODCALLTYPE BeginStateBlock() override;
		HRESULT STDMETHODCALLTYPE EndStateBlock(IDirect3DStateBlock9** block) override;
		HRESULT STDMETHODCALLTYPE SetClipStatus(const D3DCLIPSTATUS9* status) override;
		HRESULT STDMETHODCALLTYPE GetClipStatus(D3DCLIPSTATUS9* status) override;
		HRESULT STDMETHODCALLTYPE GetTexture(DWORD stage, IDirect3DBaseTexture9** texture) override;
		HRESULT STDMETHODCALLTYPE SetTexture(DWORD stage, IDirect3DBaseTexture9* texture) override;
		HRESULT STDMETHODCALLTYPE GetTextureStageState(DWORD stage, D3DTEXTURESTAGESTATETYPE type, DWORD* value) override;
		HRESULT STDMETHODCALLTYPE SetTextureStageState(DWORD stage, D3DTEXTURESTAGESTATETYPE type, DWORD value) override;
		HRESULT STDMETHODCALLTYPE GetSamplerState(DWORD sampler, D3DSAMPLERSTATETYPE type, DWORD* value) override;
		HRESULT STDMETHODCALLTYPE SetSamplerState(DWORD sampler, D3DSAMPLERSTATETYPE type, DWORD value) override;
		HRESULT STDMETHODCALLTYPE ValidateDevice(DWORD* passes) override;
		HRESULT STDMETHODCALLTYPE SetPaletteEntries(UINT number, const PALETTEENTRY* entries) override;
		HRESULT STDMETHODCALLTYPE GetPaletteEntries(UINT number, PALETTEENTRY* entries) override;
		HRESULT STDMETHODCALLTYPE SetCurrentTexturePalette(UINT number) override;
		HRESULT STDMETHODCALLTYPE GetCurrentTexturePalette(UINT* number) override;
		HRESULT STDMETHODCALLTYPE SetScissorRect(const RECT* rect) override;
		HRESULT STDMETHODCALLTYPE GetScissorRect(RECT* rect) override;
		HRESULT STDMETHODCALLTYPE SetSoftwareVertexProcessing(BOOL software) override;
		BOOL STDMETHODCALLTYPE GetSoftwareVertexProcessing() override { return FALSE; }
		HRESULT STDMETHODCALLTYPE SetNPatchMode(float segments) override;
		float STDMETHODCALLTYPE GetNPatchMode() override { return 0.0f; }

		HRESULT STDMETHODCALLTYPE DrawPrimitive(D3DPRIMITIVETYPE type, UINT start, UINT count) override;
		HRESULT STDMETHODCALLTYPE DrawIndexedPrimitive(D3DPRIMITIVETYPE type, INT base, UINT least, UINT vertices, UINT start, UINT count) override;
		HRESULT STDMETHODCALLTYPE DrawPrimitiveUP(D3DPRIMITIVETYPE type, UINT count, const void* data, UINT stride) override;
		HRESULT STDMETHODCALLTYPE DrawIndexedPrimitiveUP(D3DPRIMITIVETYPE type, UINT least, UINT vertices, UINT count, const void* indices,
			D3DFORMAT format, const void* data, UINT stride) override;
		HRESULT STDMETHODCALLTYPE ProcessVertices(UINT, UINT, UINT, IDirect3DVertexBuffer9*, IDirect3DVertexDeclaration9*, DWORD) override;

		HRESULT STDMETHODCALLTYPE CreateVertexDeclaration(const D3DVERTEXELEMENT9* elements, IDirect3DVertexDeclaration9** declaration) override;
		HRESULT STDMETHODCALLTYPE SetVertexDeclaration(IDirect3DVertexDeclaration9* declaration) override;
		HRESULT STDMETHODCALLTYPE GetVertexDeclaration(IDirect3DVertexDeclaration9** declaration) override;
		HRESULT STDMETHODCALLTYPE SetFVF(DWORD fvf) override;
		HRESULT STDMETHODCALLTYPE GetFVF(DWORD* fvf) override;
		HRESULT STDMETHODCALLTYPE CreateVertexShader(const DWORD* tokens, IDirect3DVertexShader9** shader) override;
		HRESULT STDMETHODCALLTYPE SetVertexShader(IDirect3DVertexShader9* shader) override;
		HRESULT STDMETHODCALLTYPE GetVertexShader(IDirect3DVertexShader9** shader) override;
		HRESULT STDMETHODCALLTYPE SetVertexShaderConstantF(UINT start, const float* values, UINT count) override;
		HRESULT STDMETHODCALLTYPE GetVertexShaderConstantF(UINT start, float* values, UINT count) override;
		HRESULT STDMETHODCALLTYPE SetVertexShaderConstantI(UINT start, const int* values, UINT count) override;
		HRESULT STDMETHODCALLTYPE GetVertexShaderConstantI(UINT start, int* values, UINT count) override;
		HRESULT STDMETHODCALLTYPE SetVertexShaderConstantB(UINT start, const BOOL* values, UINT count) override;
		HRESULT STDMETHODCALLTYPE GetVertexShaderConstantB(UINT start, BOOL* values, UINT count) override;
		HRESULT STDMETHODCALLTYPE SetStreamSource(UINT slot, IDirect3DVertexBuffer9* buffer, UINT offset, UINT stride) override;
		HRESULT STDMETHODCALLTYPE GetStreamSource(UINT slot, IDirect3DVertexBuffer9** buffer, UINT* offset, UINT* stride) override;
		HRESULT STDMETHODCALLTYPE SetStreamSourceFreq(UINT slot, UINT frequency) override;
		HRESULT STDMETHODCALLTYPE GetStreamSourceFreq(UINT slot, UINT* frequency) override;
		HRESULT STDMETHODCALLTYPE SetIndices(IDirect3DIndexBuffer9* buffer) override;
		HRESULT STDMETHODCALLTYPE GetIndices(IDirect3DIndexBuffer9** buffer) override;
		HRESULT STDMETHODCALLTYPE CreatePixelShader(const DWORD* tokens, IDirect3DPixelShader9** shader) override;
		HRESULT STDMETHODCALLTYPE SetPixelShader(IDirect3DPixelShader9* shader) override;
		HRESULT STDMETHODCALLTYPE GetPixelShader(IDirect3DPixelShader9** shader) override;
		HRESULT STDMETHODCALLTYPE SetPixelShaderConstantF(UINT start, const float* values, UINT count) override;
		HRESULT STDMETHODCALLTYPE GetPixelShaderConstantF(UINT start, float* values, UINT count) override;
		HRESULT STDMETHODCALLTYPE SetPixelShaderConstantI(UINT start, const int* values, UINT count) override;
		HRESULT STDMETHODCALLTYPE GetPixelShaderConstantI(UINT start, int* values, UINT count) override;
		HRESULT STDMETHODCALLTYPE SetPixelShaderConstantB(UINT start, const BOOL* values, UINT count) override;
		HRESULT STDMETHODCALLTYPE GetPixelShaderConstantB(UINT start, BOOL* values, UINT count) override;
		HRESULT STDMETHODCALLTYPE DrawRectPatch(UINT, const float*, const D3DRECTPATCH_INFO*) override;
		HRESULT STDMETHODCALLTYPE DrawTriPatch(UINT, const float*, const D3DTRIPATCH_INFO*) override;
		HRESULT STDMETHODCALLTYPE DeletePatch(UINT) override;
		HRESULT STDMETHODCALLTYPE CreateQuery(D3DQUERYTYPE type, IDirect3DQuery9** query) override;

	private:
		bool IsRecording() const { return m_recording != nullptr; }
		PipelineState& Written() { return IsRecording() ? m_recording->State() : m_state; }
		void Note(uint32_t dirty);
		void Note(Single single, uint32_t dirty);
		void PlaceWholeTarget(const Surface& surface);
		void Bind(Declaration* declaration);
		HRESULT CreateSurface(const ImageShape& shape, IDirect3DSurface9** surface);
		HRESULT MakeScreen(D3DPRESENT_PARAMETERS& parameters);
		void ClearBindings();
		HRESULT DrawFromMemory(DrawCall call);

		Gpu m_gpu;
		IDirect3D9* m_direct3D;
		D3DDEVICE_CREATION_PARAMETERS m_creation;
		D3DPRESENT_PARAMETERS m_parameters = {};
		ScreenChain m_screen;
		Renderer m_renderer;
		PipelineState m_state;
		std::unique_ptr<SwapChain> m_swapChain;
		Bound<Surface> m_backBuffer;
		Bound<Surface> m_autoDepth;
		StateBlock* m_recording = nullptr;
		std::vector<Declaration*> m_fvfDeclarations;
		D3DGAMMARAMP m_gamma = {};
		D3DCLIPSTATUS9 m_clipStatus = {};
		BOOL m_cursorShown = FALSE;
		bool m_lost = false;
	};
}
