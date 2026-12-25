#pragma once

#include "Training/SaveStates/RecordingPlan.h"

#include <cstdint>

struct RecordingState
{
	static constexpr int kPlayers = 2;
	static constexpr size_t kQueueBytes = 0x1F8;
	static constexpr size_t kRecorderBytes = 0x30;

	bool valid = false;
	RecordingPlan::Playback playback;
	int32_t phase = 0;
	uint8_t recorder[kRecorderBytes] = {};
	uint8_t queues[kPlayers][kQueueBytes] = {};
};

namespace RecordingStates
{
	bool Resolve();
	void* ApplyDummySettings();

	RecordingState Capture();
	void Restore(const RecordingState& saved);
}
