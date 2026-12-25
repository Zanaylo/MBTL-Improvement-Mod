#include "D3D9/Direct3D11/Image.h"

#include "Core/logger.h"

#include <algorithm>
#include <cstring>

namespace {

class Guard
{
public:
	explicit Guard(CRITICAL_SECTION& section) : m_section(section) { EnterCriticalSection(&m_section); }
	~Guard() { LeaveCriticalSection(&m_section); }
	Guard(const Guard&) = delete;
	Guard& operator=(const Guard&) = delete;

private:
	CRITICAL_SECTION& m_section;
};

UINT FullChain(UINT width, UINT height)
{
	UINT levels = 1;
	for (UINT side = (std::max)(width, height); side > 1; side >>= 1)
		++levels;

	return levels;
}

UINT WantedLevels(const Device11::ImageShape& shape)
{
	if ((shape.usage & D3DUSAGE_AUTOGENMIPMAP) != 0)
		return 1;

	const UINT chain = FullChain(shape.width, shape.height);
	return shape.levels == 0 ? chain : (std::min)(shape.levels, chain);
}

UINT SupportedSamples(ID3D11Device* device, DXGI_FORMAT format, UINT wanted)
{
	for (UINT samples = wanted; samples > 1; --samples)
	{
		UINT quality = 0;
		if (SUCCEEDED(device->CheckMultisampleQualityLevels(format, samples, &quality)) && quality > 0)
			return samples;
	}

	return 1;
}

bool IsEmpty(const RECT& rect)
{
	return rect.left >= rect.right || rect.top >= rect.bottom;
}

}

namespace Device11 {

Image::Image(const Gpu& gpu, const ImageShape& shape)
	: m_gpu(gpu)
	, m_shape(shape)
	, m_format(FindFormat(shape.format))
	, m_levels(WantedLevels(shape))
	, m_targets(m_levels.size())
	, m_samples(SupportedSamples(gpu.device, m_format->texture, SampleCount(shape.multisample, shape.quality)))
{
	InitializeCriticalSection(&m_lock);
}

Image::~Image()
{
	DeleteCriticalSection(&m_lock);
}

D3DSURFACE_DESC Image::Describe(UINT level) const
{
	D3DSURFACE_DESC desc = {};
	desc.Format = m_shape.format;
	desc.Type = D3DRTYPE_SURFACE;
	desc.Usage = m_shape.usage;
	desc.Pool = m_shape.pool;
	desc.MultiSampleType = m_shape.multisample;
	desc.MultiSampleQuality = m_shape.quality;
	desc.Width = Width(level);
	desc.Height = Height(level);
	return desc;
}

RECT Image::Whole(UINT level) const
{
	return { 0, 0, static_cast<LONG>(Width(level)), static_cast<LONG>(Height(level)) };
}

void Image::EnsureBytes(UINT level)
{
	const size_t wanted = static_cast<size_t>(RowBytes(*m_format, Width(level))) * RowCount(*m_format, Height(level));

	if (m_levels[level].bytes.size() != wanted)
		m_levels[level].bytes.assign(wanted, 0);
}

void Image::AddDirty(UINT level, const RECT& area)
{
	Level& changed = m_levels[level];
	RECT all = area;

	// A new Direct3D 11 texture holds whatever was in video memory. The game writes only the tiles a sprite has and reads the
	// rest as empty: pieces of earlier sprites showed under the characters.
	if (!changed.hasContent && !m_gpuIsNewer)
		all = Whole(level);

	if (changed.isDirty)
		UnionRect(&all, &changed.dirty, &all);

	changed.dirty = all;
	changed.isDirty = true;
	changed.hasContent = true;
	m_anyDirty = true;
}

HRESULT Image::Lock(UINT level, const RECT* rect, DWORD flags, D3DLOCKED_RECT* out)
{
	if (level >= m_levels.size() || out == nullptr || m_format->isDepth)
		return D3DERR_INVALIDCALL;

	const RECT whole = Whole(level);
	RECT area = whole;

	if (rect != nullptr && (!IntersectRect(&area, rect, &whole) || !EqualRect(&area, rect)))
		return D3DERR_INVALIDCALL;

	Guard guard(m_lock);
	EnsureBytes(level);
	Level& locked = m_levels[level];
	const UINT pitch = RowBytes(*m_format, Width(level));

	if (m_gpuIsNewer && m_texture)
		ReadTexture(level, locked.bytes, pitch, RowCount(*m_format, Height(level)));

	++locked.locks;

	if ((flags & D3DLOCK_READONLY) == 0)
	{
		UnionRect(&locked.writing, &locked.writing, &area);
		AddDirty(level, area);
	}

	out->Pitch = static_cast<INT>(pitch);
	out->pBits = locked.bytes.data() + static_cast<size_t>(area.top / m_format->blockSize) * pitch +
		static_cast<size_t>(area.left / m_format->blockSize) * m_format->unitBytes;
	return D3D_OK;
}

HRESULT Image::Unlock(UINT level)
{
	if (level >= m_levels.size())
		return D3DERR_INVALIDCALL;

	Guard guard(m_lock);

	Level& written = m_levels[level];

	if (written.locks > 0)
		--written.locks;

	// Tested on Direct3D 9: what is written after a draw that already used the locked texture still shows in the next one.
	if (written.locks == 0 && !IsEmpty(written.writing))
	{
		AddDirty(level, written.writing);
		written.writing = {};
	}

	return D3D_OK;
}

void Image::MarkAllDirty()
{
	Guard guard(m_lock);

	for (UINT level = 0; level < Levels(); ++level)
	{
		if (!m_levels[level].bytes.empty())
			AddDirty(level, Whole(level));
	}
}

HRESULT Image::Update(UINT level, POINT at, Image& source, UINT sourceLevel, const RECT& area)
{
	const RECT sourceWhole = source.Whole(sourceLevel);
	RECT target = { at.x, at.y, at.x + area.right - area.left, at.y + area.bottom - area.top };
	const RECT whole = Whole(level);
	RECT inside = {};

	if (source.m_format != m_format || m_samples > 1 || IsEmpty(area) || !IntersectRect(&inside, &area, &sourceWhole) ||
		!EqualRect(&inside, &area) || !IntersectRect(&inside, &target, &whole) || !EqualRect(&inside, &target))
	{
		return D3DERR_INVALIDCALL;
	}

	Guard sourceGuard(source.m_lock);
	Guard guard(m_lock);
	source.EnsureBytes(sourceLevel);
	EnsureBytes(level);

	const UINT block = m_format->blockSize;
	const UINT sourcePitch = RowBytes(*m_format, source.Width(sourceLevel));
	const UINT pitch = RowBytes(*m_format, Width(level));
	const UINT bytes = RowBytes(*m_format, area.right - area.left);
	const UINT rows = RowCount(*m_format, area.bottom - area.top);
	const uint8_t* from = source.m_levels[sourceLevel].bytes.data() + area.top / block * sourcePitch + area.left / block * m_format->unitBytes;
	uint8_t* to = m_levels[level].bytes.data() + at.y / block * pitch + at.x / block * m_format->unitBytes;

	for (UINT row = 0; row < rows; ++row, from += sourcePitch, to += pitch)
		std::memcpy(to, from, bytes);

	AddDirty(level, target);

	if (m_gpuIsNewer)
		Prepare();

	return D3D_OK;
}

HRESULT Image::UpdateFrom(Image& source)
{
	UINT skipped = 0;
	while (skipped < source.Levels() && source.Width(skipped) > Width(0))
		++skipped;

	for (UINT level = 0; level < Levels() && skipped + level < source.Levels(); ++level)
	{
		Level& from = source.m_levels[skipped + level];

		if (!from.isDirty)
			continue;

		const LONG block = static_cast<LONG>(m_format->blockSize);
		const RECT whole = source.Whole(skipped + level);
		RECT area = from.dirty;
		area.left = area.left / block * block;
		area.top = area.top / block * block;
		area.right = (std::min)((area.right + block - 1) / block * block, whole.right);
		area.bottom = (std::min)((area.bottom + block - 1) / block * block, whole.bottom);

		if (FAILED(Update(level, { area.left, area.top }, source, skipped + level, area)))
			return D3DERR_INVALIDCALL;

		from.isDirty = false;
	}

	return D3D_OK;
}

bool Image::CreateTexture()
{
	D3D11_TEXTURE2D_DESC desc = {};
	desc.Width = m_shape.width;
	desc.Height = m_shape.height;
	desc.MipLevels = MakesMips() ? 0 : Levels();
	desc.ArraySize = 1;
	desc.Format = m_format->texture;
	desc.SampleDesc.Count = m_samples;
	desc.Usage = D3D11_USAGE_DEFAULT;
	desc.BindFlags = m_format->isDepth ? D3D11_BIND_DEPTH_STENCIL : m_samples > 1 ? D3D11_BIND_RENDER_TARGET : D3D11_BIND_SHADER_RESOURCE;

	if (!m_format->isDepth && (IsTarget() || MakesMips() || m_shape.pool == D3DPOOL_DEFAULT) && m_format->blockSize == 1 &&
		m_format->expansion == Expansion::None)
	{
		desc.BindFlags |= D3D11_BIND_RENDER_TARGET;
	}

	if (MakesMips())
		desc.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;

	const HRESULT result = m_gpu.device->CreateTexture2D(&desc, nullptr, m_texture.Out());

	if (SUCCEEDED(result))
		return true;

	m_failed = true;
	LOG("[Direct3D11] a %ux%u texture of format %d, usage 0x%lx, %u samples could not be created (0x%08lx)", m_shape.width, m_shape.height,
		static_cast<int>(m_shape.format), m_shape.usage, m_samples, static_cast<unsigned long>(result));
	return false;
}

void Image::UploadExpanded(UINT level, const RECT& area)
{
	const UINT width = area.right - area.left;
	const UINT height = area.bottom - area.top;
	const UINT pitch = RowBytes(*m_format, Width(level));
	m_expanded.resize(static_cast<size_t>(width) * height);

	for (UINT row = 0; row < height; ++row)
	{
		ExpandRow(m_format->expansion, m_levels[level].bytes.data() + static_cast<size_t>(area.top + row) * pitch +
			static_cast<size_t>(area.left) * m_format->unitBytes, m_expanded.data() + static_cast<size_t>(row) * width, width);
	}

	const D3D11_BOX box = { static_cast<UINT>(area.left), static_cast<UINT>(area.top), 0, static_cast<UINT>(area.right),
		static_cast<UINT>(area.bottom), 1 };
	m_gpu.context->UpdateSubresource(m_texture.Get(), level, &box, m_expanded.data(), width * sizeof(uint32_t), 0);
}

void Image::Upload(UINT level)
{
	Level& changed = m_levels[level];
	changed.isDirty = false;

	if (m_format->expansion != Expansion::None)
	{
		UploadExpanded(level, changed.dirty);
		return;
	}

	const LONG block = static_cast<LONG>(m_format->blockSize);
	const UINT pitch = RowBytes(*m_format, Width(level));
	const LONG left = changed.dirty.left / block * block;
	const LONG top = changed.dirty.top / block * block;
	const RECT whole = Whole(level);

	if (left == 0 && top == 0 && changed.dirty.right >= whole.right && changed.dirty.bottom >= whole.bottom)
	{
		m_gpu.context->UpdateSubresource(m_texture.Get(), level, nullptr, changed.bytes.data(), pitch, 0);
		return;
	}

	const D3D11_BOX box = { static_cast<UINT>(left), static_cast<UINT>(top), 0,
		static_cast<UINT>((changed.dirty.right + block - 1) / block * block),
		static_cast<UINT>((changed.dirty.bottom + block - 1) / block * block), 1 };
	const uint8_t* const bytes = changed.bytes.data() + static_cast<size_t>(top / block) * pitch +
		static_cast<size_t>(left / block) * m_format->unitBytes;
	m_gpu.context->UpdateSubresource(m_texture.Get(), level, &box, bytes, pitch, 0);
}

// The game is a 32-bit process: a second copy of what only the graphics card reads would come out of its 4 GB.
void Image::ForgetBytes(UINT level)
{
	const bool keeps = m_shape.pool != D3DPOOL_DEFAULT || (m_shape.usage & D3DUSAGE_DYNAMIC) != 0 || m_levels[level].locks > 0;

	if (keeps)
		return;

	std::vector<uint8_t>().swap(m_levels[level].bytes);
	m_gpuIsNewer = true;
}

bool Image::Prepare()
{
	if (m_failed)
		return false;

	if (!m_texture && !CreateTexture())
		return false;

	if (!m_anyDirty)
		return true;

	Guard guard(m_lock);
	m_anyDirty = false;

	for (UINT level = 0; level < Levels(); ++level)
	{
		if (!m_levels[level].isDirty)
			continue;

		Upload(level);
		ForgetBytes(level);
	}

	m_mipsAreOld = MakesMips();
	return true;
}

UINT Image::ShownLevels() const
{
	if (MakesMips())
		return static_cast<UINT>(-1);

	if (IsTarget())
		return Levels();

	UINT shown = 1;
	while (shown < Levels() && m_levels[shown].hasContent)
		++shown;

	return shown;
}

ID3D11ShaderResourceView* Image::View()
{
	if (m_format->isDepth || m_samples > 1 || !Prepare())
		return nullptr;

	const UINT shown = ShownLevels();

	if (!m_view || shown != m_viewLevels)
	{
		D3D11_SHADER_RESOURCE_VIEW_DESC desc = {};
		desc.Format = m_format->texture;
		desc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
		desc.Texture2D.MipLevels = shown;
		m_gpu.device->CreateShaderResourceView(m_texture.Get(), &desc, m_view.Out());
		m_viewLevels = shown;
	}

	if (m_mipsAreOld && m_view)
	{
		m_mipsAreOld = false;
		m_gpu.context->GenerateMips(m_view.Get());
	}

	return m_view.Get();
}

ID3D11RenderTargetView* Image::Target(UINT level)
{
	if (level >= m_targets.size() || m_format->isDepth || !Prepare())
		return nullptr;

	if (m_targets[level])
		return m_targets[level].Get();

	D3D11_RENDER_TARGET_VIEW_DESC desc = {};
	desc.Format = m_format->texture;
	desc.ViewDimension = m_samples > 1 ? D3D11_RTV_DIMENSION_TEXTURE2DMS : D3D11_RTV_DIMENSION_TEXTURE2D;

	if (m_samples == 1)
		desc.Texture2D.MipSlice = level;

	m_gpu.device->CreateRenderTargetView(m_texture.Get(), &desc, m_targets[level].Out());
	return m_targets[level].Get();
}

// Direct3D 9 draws to a small target with a larger depth buffer; Direct3D 11 wants both of one size, so each size gets its own.
ID3D11DepthStencilView* Image::Depth(UINT width, UINT height)
{
	if (!m_format->isDepth || !Prepare())
		return nullptr;

	for (const DepthCopy& known : m_depths)
	{
		if (known.width == width && known.height == height)
			return known.view.Get();
	}

	m_depths.push_back({ width, height, {} });
	ComRef<ID3D11Texture2D> smaller;
	ID3D11Texture2D* texture = m_texture.Get();

	if (width != m_shape.width || height != m_shape.height)
	{
		D3D11_TEXTURE2D_DESC desc = {};
		m_texture->GetDesc(&desc);
		desc.Width = width;
		desc.Height = height;
		m_gpu.device->CreateTexture2D(&desc, nullptr, smaller.Out());
		texture = smaller.Get();
	}

	if (texture != nullptr)
		m_gpu.device->CreateDepthStencilView(texture, nullptr, m_depths.back().view.Out());

	return m_depths.back().view.Get();
}

void Image::NoteDrawnInto()
{
	m_gpuIsNewer = true;
	m_mipsAreOld = MakesMips();
}

bool Image::ReadTexture(UINT level, std::vector<uint8_t>& bytes, UINT rowBytes, UINT rows)
{
	D3D11_TEXTURE2D_DESC desc = {};
	m_texture->GetDesc(&desc);
	desc.Width = Width(level);
	desc.Height = Height(level);
	desc.MipLevels = 1;
	desc.SampleDesc.Count = 1;
	desc.Usage = D3D11_USAGE_STAGING;
	desc.BindFlags = 0;
	desc.MiscFlags = 0;
	desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;

	ComRef<ID3D11Texture2D> staging;

	if (m_samples > 1 || m_format->expansion != Expansion::None || m_format->isDepth ||
		FAILED(m_gpu.device->CreateTexture2D(&desc, nullptr, staging.Out())))
	{
		return false;
	}

	m_gpu.context->CopySubresourceRegion(staging.Get(), 0, 0, 0, 0, m_texture.Get(), level, nullptr);
	D3D11_MAPPED_SUBRESOURCE mapped = {};

	if (FAILED(m_gpu.context->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped)))
		return false;

	for (UINT row = 0; row < rows; ++row)
		std::memcpy(bytes.data() + static_cast<size_t>(row) * rowBytes, static_cast<const uint8_t*>(mapped.pData) + static_cast<size_t>(row) * mapped.RowPitch, rowBytes);

	m_gpu.context->Unmap(staging.Get(), 0);
	return true;
}

HRESULT Image::ReadBack(UINT level, Image& destination, UINT destinationLevel)
{
	if (destination.m_format != m_format || destination.Width(destinationLevel) != Width(level) ||
		destination.Height(destinationLevel) != Height(level) || !Prepare())
	{
		return D3DERR_INVALIDCALL;
	}

	Guard guard(destination.m_lock);
	destination.EnsureBytes(destinationLevel);
	const bool read = ReadTexture(level, destination.m_levels[destinationLevel].bytes, RowBytes(*m_format, Width(level)),
		RowCount(*m_format, Height(level)));

	if (!read)
		return D3DERR_INVALIDCALL;

	destination.AddDirty(destinationLevel, destination.Whole(destinationLevel));
	return D3D_OK;
}

}
