#include "D3D9/Direct3D12/MotionPredictor.h"

#include "D3D9/Direct3D12/ResourceBarrier.h"

#include <Windows.h>

#include <algorithm>
#include <cstring>

namespace {

#include "D3D9/Direct3D12/Shaders/MotionCoarse.h"
#include "D3D9/Direct3D12/Shaders/MotionDominant.h"
#include "D3D9/Direct3D12/Shaders/MotionHalf.h"
#include "D3D9/Direct3D12/Shaders/MotionLuma.h"
#include "D3D9/Direct3D12/Shaders/MotionRefine.h"
#include "D3D9/Direct3D12/Shaders/MotionScreen.h"
#include "D3D9/Direct3D12/Shaders/MotionSmooth.h"
#include "D3D9/Direct3D12/Shaders/MotionTiles.h"
#include "D3D9/Direct3D12/Shaders/MotionWarp.h"

constexpr UINT kBaseHeight = 540;
constexpr UINT kCoarseBlock = 8;
constexpr UINT kFineBlock = 4;
constexpr UINT kTile = 32;
constexpr UINT kBins = 33;
constexpr UINT kThreads = 8;
constexpr UINT kTileThreads = 4;
constexpr UINT kMaxTables = 32;
constexpr UINT kConstants = 4;
constexpr long kMostTicks = 2;

constexpr UINT kRootConstants = 0;
constexpr UINT kRootReads = 1;
constexpr UINT kRootWrites = 2;

constexpr DXGI_FORMAT kLumaFormat = DXGI_FORMAT_R8_UNORM;
constexpr DXGI_FORMAT kFieldFormat = DXGI_FORMAT_R16G16B16A16_FLOAT;
constexpr DXGI_FORMAT kCountFormat = DXGI_FORMAT_R32_UINT;
constexpr D3D12_RESOURCE_STATES kReadable = static_cast<D3D12_RESOURCE_STATES>(
	D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);

UINT Parts(UINT size, UINT part)
{
	return (std::max)((size + part - 1) / part, 1u);
}

template <size_t Size>
D3D12_SHADER_BYTECODE Code(const BYTE (&shader)[Size])
{
	return { shader, Size };
}

}

bool MotionPredictor::Create(ID3D12Device* device, ID3D12Resource* const* targets, UINT targetCount)
{
	Release();
	m_device = device;

	if (!CreatePipelines() || !CreateImages(targets[0]->GetDesc()) || !CreateDescriptors(targets, targetCount))
	{
		Release();
		return false;
	}

	PlanSteps();
	m_ready = true;
	return true;
}

void MotionPredictor::Release()
{
	*this = MotionPredictor();
}

bool MotionPredictor::IsReady() const
{
	return m_ready;
}

bool MotionPredictor::CreatePipelines()
{
	if (FAILED(m_device->CreateRootSignature(0, kMotionLuma, sizeof(kMotionLuma), __uuidof(ID3D12RootSignature),
		m_root.OutVoid())))
	{
		return false;
	}

	const D3D12_SHADER_BYTECODE shaders[Pipeline_Count] = { Code(kMotionLuma), Code(kMotionHalf), Code(kMotionCoarse),
		Code(kMotionRefine), Code(kMotionSmooth), Code(kMotionDominant), Code(kMotionTiles) };

	for (int i = 0; i < Pipeline_Count; ++i)
	{
		D3D12_COMPUTE_PIPELINE_STATE_DESC desc = {};
		desc.pRootSignature = m_root.Get();
		desc.CS = shaders[i];

		if (FAILED(m_device->CreateComputePipelineState(&desc, __uuidof(ID3D12PipelineState), m_pipelines[i].OutVoid())))
			return false;
	}

	D3D12_GRAPHICS_PIPELINE_STATE_DESC desc = {};
	desc.pRootSignature = m_root.Get();
	desc.VS = Code(kMotionScreen);
	desc.PS = Code(kMotionWarp);
	desc.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
	desc.SampleMask = UINT_MAX;
	desc.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
	desc.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
	desc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
	desc.NumRenderTargets = 1;
	desc.RTVFormats[0] = DXGI_FORMAT_B8G8R8A8_UNORM;
	desc.SampleDesc.Count = 1;
	return SUCCEEDED(m_device->CreateGraphicsPipelineState(&desc, __uuidof(ID3D12PipelineState), m_warp.OutVoid()));
}

bool MotionPredictor::CreateImage(Image& image, UINT width, UINT height, DXGI_FORMAT format, bool writable)
{
	D3D12_HEAP_PROPERTIES heap = {};
	heap.Type = D3D12_HEAP_TYPE_DEFAULT;

	D3D12_RESOURCE_DESC desc = {};
	desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
	desc.Width = width;
	desc.Height = height;
	desc.DepthOrArraySize = 1;
	desc.MipLevels = 1;
	desc.Format = format;
	desc.SampleDesc.Count = 1;
	desc.Flags = writable ? D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS : D3D12_RESOURCE_FLAG_NONE;

	image.width = width;
	image.height = height;
	image.format = format;
	return SUCCEEDED(m_device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc, image.state, nullptr,
		__uuidof(ID3D12Resource), image.resource.OutVoid()));
}

bool MotionPredictor::CreateImages(const D3D12_RESOURCE_DESC& target)
{
	const UINT width = static_cast<UINT>(target.Width);
	const UINT baseWidth = Parts(width * kBaseHeight, target.Height);

	if (!CreateImage(m_picture, width, target.Height, target.Format, false))
		return false;

	for (auto& levels : m_luma)
	{
		for (int level = 0; level < kLevels; ++level)
		{
			if (!CreateImage(levels[level], Parts(baseWidth, 1u << level), Parts(kBaseHeight, 1u << level), kLumaFormat, true))
				return false;
		}
	}

	const UINT blocksX = Parts(baseWidth, kCoarseBlock);
	const UINT blocksY = Parts(kBaseHeight, kCoarseBlock);
	const UINT finesX = Parts(baseWidth, kFineBlock);
	const UINT finesY = Parts(kBaseHeight, kFineBlock);

	return CreateImage(m_coarse, blocksX, blocksY, kFieldFormat, true) &&
		CreateImage(m_middle, blocksX, blocksY, kFieldFormat, true) &&
		CreateImage(m_fine, blocksX, blocksY, kFieldFormat, true) &&
		CreateImage(m_raw, finesX, finesY, kFieldFormat, true) &&
		CreateImage(m_field, finesX, finesY, kFieldFormat, true) &&
		CreateImage(m_histogram, kBins + 1, kBins, kCountFormat, true) &&
		CreateImage(m_dominant, 1, 1, kFieldFormat, true) &&
		CreateImage(m_tiles, Parts(baseWidth, kTile), Parts(kBaseHeight, kTile), kFieldFormat, true);
}

bool MotionPredictor::CreateDescriptors(ID3D12Resource* const* targets, UINT targetCount)
{
	D3D12_DESCRIPTOR_HEAP_DESC views = {};
	views.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
	views.NumDescriptors = kMaxTables * (kReads + kWrites);
	views.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;

	D3D12_DESCRIPTOR_HEAP_DESC renders = {};
	renders.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
	renders.NumDescriptors = targetCount;

	if (FAILED(m_device->CreateDescriptorHeap(&views, __uuidof(ID3D12DescriptorHeap), m_views.OutVoid())) ||
		FAILED(m_device->CreateDescriptorHeap(&renders, __uuidof(ID3D12DescriptorHeap), m_targets.OutVoid())))
	{
		return false;
	}

	m_viewSize = m_device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
	m_targetSize = m_device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);

	D3D12_CPU_DESCRIPTOR_HANDLE at = m_targets->GetCPUDescriptorHandleForHeapStart();
	for (UINT i = 0; i < targetCount; ++i)
	{
		m_device->CreateRenderTargetView(targets[i], nullptr, at);
		at.ptr += m_targetSize;
	}

	return true;
}

void MotionPredictor::WriteTable(Step& step)
{
	step.table = m_usedViews;
	D3D12_CPU_DESCRIPTOR_HANDLE at = m_views->GetCPUDescriptorHandleForHeapStart();
	at.ptr += static_cast<SIZE_T>(m_usedViews) * m_viewSize;
	m_usedViews += kReads + kWrites;

	for (const Image* const image : step.reads)
	{
		D3D12_SHADER_RESOURCE_VIEW_DESC desc = {};
		desc.Format = image == nullptr ? kLumaFormat : image->format;
		desc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
		desc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
		desc.Texture2D.MipLevels = 1;
		m_device->CreateShaderResourceView(image == nullptr ? nullptr : image->resource.Get(), &desc, at);
		at.ptr += m_viewSize;
	}

	for (const Image* const image : step.writes)
	{
		D3D12_UNORDERED_ACCESS_VIEW_DESC desc = {};
		desc.Format = image == nullptr ? kLumaFormat : image->format;
		desc.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2D;
		m_device->CreateUnorderedAccessView(image == nullptr ? nullptr : image->resource.Get(), nullptr, &desc, at);
		at.ptr += m_viewSize;
	}
}

void MotionPredictor::AddStep(std::vector<Step>& steps, Pipeline pipeline, float level, float block, UINT threads,
	std::initializer_list<Image*> reads, std::initializer_list<Image*> writes)
{
	Step step;
	step.pipeline = m_pipelines[pipeline].Get();
	step.level = level;
	step.block = block;
	std::copy(reads.begin(), reads.end(), step.reads);
	std::copy(writes.begin(), writes.end(), step.writes);
	step.groupsX = Parts(step.writes[0]->width, threads);
	step.groupsY = Parts(step.writes[0]->height, threads);
	WriteTable(step);
	steps.push_back(step);
}

void MotionPredictor::PlanSteps()
{
	for (int current = 0; current < kPictures; ++current)
	{
		std::vector<Step>& steps = m_steps[current];
		Image* const now = m_luma[current];
		Image* const before = m_luma[1 - current];

		AddStep(steps, Pipeline_Luma, 0, 0, kThreads, { &m_picture }, { &now[0] });
		for (int level = 1; level < kLevels; ++level)
			AddStep(steps, Pipeline_Half, 0, 0, kThreads, { &now[level - 1] }, { &now[level] });

		AddStep(steps, Pipeline_Coarse, 8, kCoarseBlock, kThreads, { &now[3], &before[3] }, { &m_coarse });
		AddStep(steps, Pipeline_Refine, 4, kCoarseBlock, kThreads, { &now[2], &before[2], &m_coarse }, { &m_middle });
		AddStep(steps, Pipeline_Refine, 2, kCoarseBlock, kThreads, { &now[1], &before[1], &m_middle }, { &m_fine });
		AddStep(steps, Pipeline_Refine, 1, kFineBlock, kThreads, { &now[0], &before[0], &m_fine }, { &m_raw });
		AddStep(steps, Pipeline_Smooth, 0, 0, kThreads, { &m_raw }, { &m_field, &m_histogram });
		AddStep(steps, Pipeline_Dominant, 0, 0, 1, {}, { &m_dominant, &m_histogram });
		AddStep(steps, Pipeline_Tiles, 0, 0, kTileThreads, { &m_field, &m_dominant }, { &m_tiles });
	}

	Image* const shown[] = { &m_field, &m_dominant, &m_tiles, &m_picture };
	std::copy(std::begin(shown), std::end(shown), m_draw.reads);
	WriteTable(m_draw);
}

void MotionPredictor::Move(Image& image, D3D12_RESOURCE_STATES state)
{
	if (image.state == state)
	{
		if (state != D3D12_RESOURCE_STATE_UNORDERED_ACCESS)
			return;

		D3D12_RESOURCE_BARRIER barrier = {};
		barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_UAV;
		barrier.UAV.pResource = image.resource.Get();
		m_barriers.push_back(barrier);
		return;
	}

	m_barriers.push_back(Transition(image.resource.Get(), image.state, state));
	image.state = state;
}

void MotionPredictor::FlushMoves(ID3D12GraphicsCommandList* list)
{
	if (!m_barriers.empty())
		list->ResourceBarrier(static_cast<UINT>(m_barriers.size()), m_barriers.data());

	m_barriers.clear();
}

D3D12_GPU_DESCRIPTOR_HANDLE MotionPredictor::TableAt(UINT index) const
{
	D3D12_GPU_DESCRIPTOR_HANDLE at = m_views->GetGPUDescriptorHandleForHeapStart();
	at.ptr += static_cast<UINT64>(index) * m_viewSize;
	return at;
}

void MotionPredictor::Keep(ID3D12GraphicsCommandList* list, ID3D12Resource* picture, long serial)
{
	Move(m_picture, D3D12_RESOURCE_STATE_COPY_DEST);
	FlushMoves(list);
	list->CopyResource(m_picture.resource.Get(), picture);

	m_ticks = serial - m_serial;
	m_serial = serial;
	m_measured = false;
}

void MotionPredictor::Measure(ID3D12GraphicsCommandList* list)
{
	m_current = 1 - m_current;
	m_kept = (std::min)(m_kept + 1, kPictures);

	ID3D12DescriptorHeap* const heaps[] = { m_views.Get() };
	list->SetDescriptorHeaps(1, heaps);
	list->SetComputeRootSignature(m_root.Get());

	for (const Step& step : m_steps[m_current])
	{
		for (Image* const image : step.reads)
		{
			if (image != nullptr)
				Move(*image, kReadable);
		}

		for (Image* const image : step.writes)
		{
			if (image != nullptr)
				Move(*image, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
		}

		FlushMoves(list);

		const float constants[kConstants] = { step.level, step.block, 0.0f, 0.0f };
		list->SetPipelineState(step.pipeline);
		list->SetComputeRoot32BitConstants(kRootConstants, kConstants, constants, 0);
		list->SetComputeRootDescriptorTable(kRootReads, TableAt(step.table));
		list->SetComputeRootDescriptorTable(kRootWrites, TableAt(step.table + kReads));
		list->Dispatch(step.groupsX, step.groupsY, 1);
	}

	m_measured = m_kept == kPictures && m_ticks >= 1 && m_ticks <= kMostTicks;
}

bool MotionPredictor::CanPredict() const
{
	return m_measured;
}

void MotionPredictor::Draw(ID3D12GraphicsCommandList* list, UINT target, float ahead)
{
	for (Image* const image : m_draw.reads)
		Move(*image, kReadable);

	FlushMoves(list);

	D3D12_CPU_DESCRIPTOR_HANDLE view = m_targets->GetCPUDescriptorHandleForHeapStart();
	view.ptr += static_cast<SIZE_T>(target) * m_targetSize;

	const D3D12_VIEWPORT viewport = { 0.0f, 0.0f, static_cast<float>(m_picture.width),
		static_cast<float>(m_picture.height), 0.0f, 1.0f };
	const D3D12_RECT scissor = { 0, 0, static_cast<LONG>(m_picture.width), static_cast<LONG>(m_picture.height) };
	const float constants[kConstants] = { 0.0f, static_cast<float>(kBaseHeight), ahead / static_cast<float>(m_ticks), 0.0f };
	ID3D12DescriptorHeap* const heaps[] = { m_views.Get() };

	list->SetDescriptorHeaps(1, heaps);
	list->SetGraphicsRootSignature(m_root.Get());
	list->SetPipelineState(m_warp.Get());
	list->SetGraphicsRoot32BitConstants(kRootConstants, kConstants, constants, 0);
	list->SetGraphicsRootDescriptorTable(kRootReads, TableAt(m_draw.table));
	list->SetGraphicsRootDescriptorTable(kRootWrites, TableAt(m_draw.table + kReads));
	list->OMSetRenderTargets(1, &view, FALSE, nullptr);
	list->RSSetViewports(1, &viewport);
	list->RSSetScissorRects(1, &scissor);
	list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	list->DrawInstanced(3, 1, 0, 0);
}
