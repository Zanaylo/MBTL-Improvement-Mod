#define SIGNATURE "RootConstants(num32BitConstants=4, b0)," \
	"DescriptorTable(SRV(t0, numDescriptors=4))," \
	"DescriptorTable(UAV(u0, numDescriptors=2))," \
	"StaticSampler(s0, filter=FILTER_MIN_MAG_LINEAR_MIP_POINT, addressU=TEXTURE_ADDRESS_CLAMP, addressV=TEXTURE_ADDRESS_CLAMP, addressW=TEXTURE_ADDRESS_CLAMP)"

cbuffer Settings : register(b0)
{
	float g_level;
	float g_block;
	float g_ahead;
	float g_unused;
};

SamplerState g_linear : register(s0);

static const int kBins = 33;
static const float kBinSize = 2.0;
static const float kFlat = 0.012;
static const float kUnlike = 0.22;

// Picture to brightness, then each level at half the size.
Texture2D<float4> g_picture : register(t0);
Texture2D<float> g_now : register(t0);
Texture2D<float> g_before : register(t1);
Texture2D<float4> g_field : register(t0);
Texture2D<float4> g_dominantIn : register(t1);
Texture2D<float4> g_parent : register(t2);
RWTexture2D<unorm float> g_luma : register(u0);
RWTexture2D<float4> g_out : register(u0);
RWTexture2D<uint> g_histogram : register(u1);

float2 SizeOf(Texture2D<float> image)
{
	float2 size;
	image.GetDimensions(size.x, size.y);
	return size;
}

float2 SizeOf(Texture2D<float4> image)
{
	float2 size;
	image.GetDimensions(size.x, size.y);
	return size;
}

[RootSignature(SIGNATURE)]
[numthreads(8, 8, 1)]
void Luma(uint3 id : SV_DispatchThreadID)
{
	float2 size;
	g_luma.GetDimensions(size.x, size.y);

	float3 sum = 0;
	for (int i = 0; i < 4; ++i)
	{
		const float2 at = id.xy + float2(i & 1, i >> 1) * 0.5 + 0.25;
		sum += g_picture.SampleLevel(g_linear, at / size, 0).rgb;
	}

	g_luma[id.xy] = dot(sum * 0.25, float3(0.35, 0.45, 0.20));
}

[RootSignature(SIGNATURE)]
[numthreads(8, 8, 1)]
void Half(uint3 id : SV_DispatchThreadID)
{
	float2 size;
	g_luma.GetDimensions(size.x, size.y);
	g_luma[id.xy] = g_now.SampleLevel(g_linear, (id.xy + 0.5) / size, 0);
}

float Difference(int2 first, int width, float2 motion, float2 size)
{
	const int2 last = int2(size) - 1;
	float sum = 0;

	for (int y = 0; y < width; ++y)
	{
		for (int x = 0; x < width; ++x)
		{
			const int2 at = clamp(first + int2(x, y), 0, last);
			sum += abs(g_now.Load(int3(at, 0)) - g_before.SampleLevel(g_linear, (at + 0.5 - motion) / size, 0));
		}
	}

	return sum / (width * width);
}

[RootSignature(SIGNATURE)]
[numthreads(8, 8, 1)]
void Coarse(uint3 id : SV_DispatchThreadID)
{
	const float2 size = SizeOf(g_now);
	const int2 first = int2((id.xy + 0.5) * g_block / g_level) - 2;
	float2 best = 0;
	float least = Difference(first, 5, 0, size) - 0.002;

	for (int y = -4; y <= 4; ++y)
	{
		for (int x = -4; x <= 4; ++x)
		{
			const float cost = Difference(first, 5, float2(x, y), size) + 0.0004 * length(float2(x, y));
			if (cost < least)
			{
				least = cost;
				best = float2(x, y);
			}
		}
	}

	g_out[id.xy] = float4(best * g_level, least, 0);
}

static const int kWindow = 8;

void Try(float2 motion, int2 first, float2 size, inout float2 best, inout float least)
{
	const float cost = Difference(first, kWindow, motion / g_level, size) + 0.0001 * length(motion);
	if (cost < least)
	{
		least = cost;
		best = motion;
	}
}

float Contrast(int2 first, float2 size)
{
	const int2 last = int2(size) - 1;
	float low = 1;
	float high = 0;

	for (int y = 0; y < kWindow; y += 2)
	{
		for (int x = 0; x < kWindow; x += 2)
		{
			const float value = g_now.Load(int3(clamp(first + int2(x, y), 0, last), 0));
			low = min(low, value);
			high = max(high, value);
		}
	}

	return high - low;
}

[RootSignature(SIGNATURE)]
[numthreads(8, 8, 1)]
void Refine(uint3 id : SV_DispatchThreadID)
{
	const float2 size = SizeOf(g_now);
	const float2 parentSize = SizeOf(g_parent);
	const float2 at = (id.xy + 0.5) * g_block;
	const int2 first = int2(round(at / g_level)) - kWindow / 2;
	const int2 parent = int2(at / 8.0);

	const float still = Difference(first, kWindow, 0, size);
	float2 best = 0;
	float least = still * 0.9 - 0.001;

	for (int y = -1; y <= 1; ++y)
	{
		for (int x = -1; x <= 1; ++x)
			Try(g_parent.Load(int3(clamp(parent + int2(x, y), 0, int2(parentSize) - 1), 0)).xy, first, size, best, least);
	}

	const float smallest = g_level > 1 ? g_level : 0.25;
	for (float step = g_level; step >= smallest; step *= 0.5)
	{
		const float2 centre = best;
		Try(centre + float2(-step, 0), first, size, best, least);
		Try(centre + float2(step, 0), first, size, best, least);
		Try(centre + float2(0, -step), first, size, best, least);
		Try(centre + float2(0, step), first, size, best, least);
	}

	const float contrast = Contrast(first, size);
	const float unlike = least / max(contrast, 0.05);
	g_out[id.xy] = float4(unlike < kUnlike ? best : 0, unlike, contrast);
}

[RootSignature(SIGNATURE)]
[numthreads(8, 8, 1)]
void Smooth(uint3 id : SV_DispatchThreadID)
{
	const int2 last = int2(SizeOf(g_field)) - 1;
	float4 around[9];
	int i;

	for (i = 0; i < 9; ++i)
		around[i] = g_field.Load(int3(clamp(int2(id.xy) + int2(uint(i) % 3, uint(i) / 3) - 1, 0, last), 0));

	float4 best = around[4];
	float least = 1e9;
	for (i = 0; i < 9; ++i)
	{
		float sum = 0;
		for (int j = 0; j < 9; ++j)
			sum += distance(around[i].xy, around[j].xy) * (0.1 + saturate(around[j].w * 10));

		if (sum < least)
		{
			least = sum;
			best.xy = around[i].xy;
		}
	}

	g_out[id.xy] = best;

	if (best.w < kFlat)
		return;

	if (around[4].z >= kUnlike)
	{
		InterlockedAdd(g_histogram[int2(kBins, 0)], 1);
		return;
	}

	const int2 bin = clamp(int2(round(best.xy / kBinSize)) + kBins / 2, 0, kBins - 1);
	InterlockedAdd(g_histogram[bin], 1);
}

[RootSignature(SIGNATURE)]
[numthreads(1, 1, 1)]
void Dominant(uint3 id : SV_DispatchThreadID)
{
	uint most = 0;
	uint known = 0;
	int2 best = kBins / 2;

	for (int y = 0; y < kBins; ++y)
	{
		for (int x = 0; x < kBins; ++x)
		{
			const uint count = g_histogram[int2(x, y)];
			g_histogram[int2(x, y)] = 0;
			known += count;
			if (count > most)
			{
				most = count;
				best = int2(x, y);
			}
		}
	}

	const uint unknown = g_histogram[int2(kBins, 0)];
	g_histogram[int2(kBins, 0)] = 0;
	g_out[int2(0, 0)] = float4((best - kBins / 2) * kBinSize, most, unknown > known ? 1 : 0);
}

static const int kTile = 8;

[RootSignature(SIGNATURE)]
[numthreads(4, 4, 1)]
void Tiles(uint3 id : SV_DispatchThreadID)
{
	const int2 last = int2(SizeOf(g_field)) - 1;
	const float2 dominant = g_dominantIn.Load(int3(0, 0, 0)).xy;
	const int2 first = int2(id.xy) * kTile - kTile;
	float2 best = dominant;
	float farthest = 0;

	for (int y = 0; y < kTile * 3; ++y)
	{
		for (int x = 0; x < kTile * 3; ++x)
		{
			const float4 value = g_field.Load(int3(clamp(first + int2(x, y), 0, last), 0));
			const float away = distance(value.xy, dominant);
			if (value.w >= kFlat && dot(value.xy, value.xy) > 1 && away > farthest)
			{
				farthest = away;
				best = value.xy;
			}
		}
	}

	g_out[id.xy] = float4(best, farthest, 0);
}

Texture2D<float4> g_tiles : register(t2);
Texture2D<float4> g_shown : register(t3);

struct Vertex
{
	float4 position : SV_Position;
};

[RootSignature(SIGNATURE)]
Vertex Screen(uint id : SV_VertexID)
{
	Vertex result;
	result.position = float4(id == 1 ? 3 : -1, id == 2 ? -3 : 1, 0, 1);
	return result;
}

float2 FieldAt(float2 base, float2 size)
{
	return g_field.Load(int3(clamp(int2(base / 4.0), 0, int2(size) - 1), 0)).xy;
}

bool Lands(float2 motion, float2 base, float2 size, out float2 found)
{
	found = FieldAt(base - motion * g_ahead, size);
	return distance(found, motion) < 1.0 + 0.15 * length(motion);
}

[RootSignature(SIGNATURE)]
float4 Warp(Vertex input) : SV_Target
{
	const float2 pixels = SizeOf(g_shown);
	const float2 fieldSize = SizeOf(g_field);
	const float2 perBase = pixels.y / g_block;
	const float2 base = input.position.xy / perBase;
	const float4 whole = g_dominantIn.Load(int3(0, 0, 0));
	const float2 dominant = whole.xy;
	const float2 own = FieldAt(base, fieldSize);
	const float4 tile = g_tiles.Load(int3(clamp(int2(base / 32.0), 0, int2(SizeOf(g_tiles)) - 1), 0));

	float2 found;
	float2 motion = own;
	if (whole.w > 0)
		motion = 0;
	else if (tile.z > 1 && Lands(tile.xy, base, fieldSize, found))
		motion = found;
	else if (Lands(own, base, fieldSize, found))
		motion = found;
	else if (Lands(dominant, base, fieldSize, found))
		motion = found;

	const int2 at = int2(floor(input.position.xy - round(motion * g_ahead * perBase)));
	return float4(g_shown.Load(int3(clamp(at, 0, int2(pixels) - 1), 0)).rgb, 1);
}
