#pragma once

#include "Core/ComRef.h"

#include <d3d12.h>

#include <vector>

class MotionPredictor
{
public:
	bool Create(ID3D12Device* device, ID3D12Resource* const* targets, UINT targetCount);
	void Release();
	bool IsReady() const;

	void Keep(ID3D12GraphicsCommandList* list, ID3D12Resource* picture, long serial);
	void Measure(ID3D12GraphicsCommandList* list);
	bool CanPredict() const;
	void Draw(ID3D12GraphicsCommandList* list, UINT target, float ahead);

private:
	static constexpr int kLevels = 4;
	static constexpr int kPictures = 2;
	static constexpr int kReads = 4;
	static constexpr int kWrites = 2;

	struct Image
	{
		ComRef<ID3D12Resource> resource;
		D3D12_RESOURCE_STATES state = D3D12_RESOURCE_STATE_COMMON;
		DXGI_FORMAT format = DXGI_FORMAT_UNKNOWN;
		UINT width = 0;
		UINT height = 0;
	};

	struct Step
	{
		ID3D12PipelineState* pipeline = nullptr;
		Image* reads[kReads] = {};
		Image* writes[kWrites] = {};
		UINT table = 0;
		UINT groupsX = 0;
		UINT groupsY = 0;
		float level = 0.0f;
		float block = 0.0f;
	};

	enum Pipeline
	{
		Pipeline_Luma,
		Pipeline_Half,
		Pipeline_Coarse,
		Pipeline_Refine,
		Pipeline_Smooth,
		Pipeline_Dominant,
		Pipeline_Tiles,
		Pipeline_Count
	};

	bool CreatePipelines();
	bool CreateImages(const D3D12_RESOURCE_DESC& target);
	bool CreateImage(Image& image, UINT width, UINT height, DXGI_FORMAT format, bool writable);
	bool CreateDescriptors(ID3D12Resource* const* targets, UINT targetCount);
	void PlanSteps();
	void AddStep(std::vector<Step>& steps, Pipeline pipeline, float level, float block, UINT threads,
		std::initializer_list<Image*> reads, std::initializer_list<Image*> writes);
	void WriteTable(Step& step);
	void Move(Image& image, D3D12_RESOURCE_STATES state);
	void FlushMoves(ID3D12GraphicsCommandList* list);
	D3D12_GPU_DESCRIPTOR_HANDLE TableAt(UINT index) const;

	ID3D12Device* m_device = nullptr;
	ComRef<ID3D12RootSignature> m_root;
	ComRef<ID3D12PipelineState> m_pipelines[Pipeline_Count];
	ComRef<ID3D12PipelineState> m_warp;
	ComRef<ID3D12DescriptorHeap> m_views;
	ComRef<ID3D12DescriptorHeap> m_targets;
	UINT m_viewSize = 0;
	UINT m_targetSize = 0;
	UINT m_usedViews = 0;

	Image m_picture;
	Image m_luma[kPictures][kLevels];
	Image m_coarse;
	Image m_middle;
	Image m_fine;
	Image m_raw;
	Image m_field;
	Image m_histogram;
	Image m_dominant;
	Image m_tiles;

	std::vector<Step> m_steps[kPictures];
	Step m_draw;
	std::vector<D3D12_RESOURCE_BARRIER> m_barriers;

	int m_current = 0;
	int m_kept = 0;
	long m_serial = 0;
	long m_ticks = 0;
	bool m_ready = false;
	bool m_measured = false;
};
