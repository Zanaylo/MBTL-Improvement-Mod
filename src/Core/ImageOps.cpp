#include "Core/ImageOps.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace {

constexpr size_t kChannels = 4;
constexpr int kAlpha = 3;
constexpr float kOpaque = 255.0f;

struct Tap
{
	int index;
	float weight;
};

using Taps = std::vector<std::vector<Tap>>;

Taps Shrinking(int from, int to)
{
	Taps taps(to);
	const float scale = static_cast<float>(from) / to;

	for (int target = 0; target < to; ++target)
	{
		const float begin = target * scale;
		const float end = begin + scale;

		for (int source = static_cast<int>(begin); source < from && source < end; ++source)
		{
			const float covered = std::min(end, source + 1.0f) - std::max(begin, static_cast<float>(source));

			if (covered > 0.0f)
				taps[target].push_back(Tap{ source, covered / scale });
		}
	}

	return taps;
}

Taps Growing(int from, int to)
{
	Taps taps(to);
	const float scale = static_cast<float>(from) / to;

	for (int target = 0; target < to; ++target)
	{
		const float centre = (target + 0.5f) * scale - 0.5f;
		const int left = static_cast<int>(std::floor(centre));
		const float right = centre - left;

		taps[target].push_back(Tap{ std::clamp(left, 0, from - 1), 1.0f - right });
		taps[target].push_back(Tap{ std::clamp(left + 1, 0, from - 1), right });
	}

	return taps;
}

Taps TapsFor(int from, int to)
{
	return to < from ? Shrinking(from, to) : Growing(from, to);
}

std::vector<float> Premultiplied(const ImageOps::Image& source)
{
	std::vector<float> out(source.pixels.size());

	for (size_t at = 0; at < source.pixels.size(); at += kChannels)
	{
		const float alpha = source.pixels[at + kAlpha] / kOpaque;

		for (int c = 0; c < kAlpha; ++c)
			out[at + c] = source.pixels[at + c] * alpha;

		out[at + kAlpha] = source.pixels[at + kAlpha];
	}

	return out;
}

uint8_t Byte(float value)
{
	return static_cast<uint8_t>(std::clamp(value + 0.5f, 0.0f, kOpaque));
}

void Store(const float* premultiplied, uint8_t* out)
{
	const float alpha = premultiplied[kAlpha];
	out[kAlpha] = Byte(alpha);

	if (alpha <= 0.0f)
	{
		out[0] = out[1] = out[2] = 0;
		return;
	}

	for (int c = 0; c < kAlpha; ++c)
		out[c] = Byte(premultiplied[c] * kOpaque / alpha);
}

bool Inside(const ImageOps::Image& image, int x, int y)
{
	return x >= 0 && y >= 0 && x < image.width && y < image.height;
}

uint8_t* PixelAt(ImageOps::Image& image, int x, int y)
{
	return &image.pixels[(static_cast<size_t>(y) * image.width + x) * kChannels];
}

const uint8_t* PixelAt(const ImageOps::Image& image, int x, int y)
{
	return &image.pixels[(static_cast<size_t>(y) * image.width + x) * kChannels];
}

constexpr int kMaxSide = 8192;
constexpr uint64_t kMaxPixels = 16777216ull;

bool ValidSize(int width, int height)
{
	if (width <= 0 || height <= 0 || width > kMaxSide || height > kMaxSide)
		return false;

	return static_cast<uint64_t>(width) * static_cast<uint64_t>(height) <= kMaxPixels;
}

bool HasValidPixels(const ImageOps::Image& image)
{
	if (!ValidSize(image.width, image.height))
		return false;

	return image.pixels.size() >= static_cast<uint64_t>(image.width) * static_cast<uint64_t>(image.height) * kChannels;
}

}

ImageOps::Image ImageOps::Blank(int width, int height, uint32_t bgra)
{
	Image out;

	if (!ValidSize(width, height))
		return out;

	out.width = width;
	out.height = height;
	out.pixels.resize(static_cast<size_t>(width) * static_cast<size_t>(height) * kChannels);

	for (size_t at = 0; at < out.pixels.size(); at += kChannels)
	{
		for (size_t c = 0; c < kChannels; ++c)
			out.pixels[at + c] = static_cast<uint8_t>(bgra >> (8 * c));
	}

	return out;
}

ImageOps::Image ImageOps::Crop(const Image& source, const Rect& area)
{
	Image out = Blank(area.width, area.height);

	if (!HasValidPixels(out) || !HasValidPixels(source))
		return out;

	for (int y = 0; y < area.height; ++y)
	{
		for (int x = 0; x < area.width; ++x)
		{
			if (!Inside(source, area.x + x, area.y + y))
				continue;

			memcpy(PixelAt(out, x, y), PixelAt(source, area.x + x, area.y + y), kChannels);
		}
	}

	return out;
}

ImageOps::Image ImageOps::Resized(const Image& source, int width, int height)
{
	if (!ValidSize(width, height) || !HasValidPixels(source))
		return Blank(width, height);

	const Taps across = TapsFor(source.width, width);
	const Taps down = TapsFor(source.height, height);
	const std::vector<float> premultiplied = Premultiplied(source);

	std::vector<float> rows(static_cast<size_t>(width) * source.height * kChannels, 0.0f);

	for (int y = 0; y < source.height; ++y)
	{
		for (int x = 0; x < width; ++x)
		{
			float* const sum = &rows[(static_cast<size_t>(y) * width + x) * kChannels];

			for (const Tap& tap : across[x])
			{
				const float* const in =
					&premultiplied[(static_cast<size_t>(y) * source.width + tap.index) * kChannels];

				for (size_t c = 0; c < kChannels; ++c)
					sum[c] += in[c] * tap.weight;
			}
		}
	}

	Image out = Blank(width, height);

	for (int y = 0; y < height; ++y)
	{
		for (int x = 0; x < width; ++x)
		{
			float sum[kChannels] = {};

			for (const Tap& tap : down[y])
			{
				const float* const in = &rows[(static_cast<size_t>(tap.index) * width + x) * kChannels];

				for (size_t c = 0; c < kChannels; ++c)
					sum[c] += in[c] * tap.weight;
			}

			Store(sum, PixelAt(out, x, y));
		}
	}

	return out;
}
