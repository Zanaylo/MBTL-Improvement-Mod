#include "Core/Harness/PerfCommands.h"

#include "Core/Profiler.h"

#include <cstdio>

namespace {

std::string Describe(const char* label, const Profiler::Stats& stats)
{
	char text[160] = {};
	sprintf_s(text, "%s avg %.2fms median %.2fms p99 %.2fms max %.2fms slow %d/%d", label, stats.averageMs,
		stats.medianMs, stats.p99Ms, stats.maxMs, stats.slowFrames, stats.samples);
	return text;
}

std::string Sections()
{
	std::string out;

	for (int i = 0; i < Profiler::Section_COUNT; ++i)
	{
		const Profiler::Section section = static_cast<Profiler::Section>(i);
		char text[64] = {};
		sprintf_s(text, "|%s %.3fms", Profiler::GetSectionName(section), Profiler::GetSectionMs(section));
		out += text;
	}

	return out;
}

std::string Histogram()
{
	constexpr int kEdges[] = { 17, 20, 25, 34 };
	int counts[5] = {};

	for (int i = 0; i < Profiler::kHistogramBuckets; ++i)
	{
		int band = 0;

		while (band < 4 && i >= kEdges[band])
			++band;

		counts[band] += Profiler::GetHistogramBucket(i);
	}

	char text[128] = {};
	sprintf_s(text, "|frames <17ms %d, 17-20 %d, 20-25 %d, 25-34 %d, 34+ %d", counts[0], counts[1], counts[2],
		counts[3], counts[4]);
	return text;
}

std::string Report()
{
	if (!Profiler::IsEnabled())
		return "error perf start first";

	return "ok " + Describe("present", Profiler::GetPresentStats()) + "|" +
		Describe("tick", Profiler::GetTickStats()) + Histogram() + Sections();
}

}

bool PerfCommands::Execute(const std::vector<std::string>& words, std::string& reply)
{
	if (words[0] != "perf")
		return false;

	const std::string action = words.size() >= 2 ? words[1] : "";

	if (action == "start")
	{
		Profiler::SetEnabled(true);
		Profiler::Reset();
		reply = "ok measuring";
		return true;
	}

	if (action == "stop")
	{
		Profiler::SetEnabled(false);
		reply = "ok stopped";
		return true;
	}

	reply = Report();
	return true;
}
