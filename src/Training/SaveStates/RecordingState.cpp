#include "Training/SaveStates/RecordingState.h"

#include "Core/logger.h"
#include "Core/utils.h"
#include "Game/Anchors.h"
#include "Game/GameOffsets.h"
#include "Hooks/BytePattern.h"
#include "Hooks/ImageScanner.h"
#include "Training/Dummy/PlayerControl.h"
#include "Training/Dummy/TrainingInputMap.h"
#include "Training/PlayerState.h"
#include "Training/Players.h"

#include <cstring>
#include <set>

namespace {

namespace Dummy = GameOffsets::Dummy;
namespace Off = GameOffsets::Recording;

static_assert(RecordingState::kQueueBytes == Off::kQueueRecords * Off::kQueueRecordBytes, "queue layout");
static_assert(RecordingState::kRecorderBytes == Dummy::kRecorderTake, "recorder layout");

struct Addresses
{
	uint8_t* applySettings = nullptr;
	uintptr_t playbackType = 0;
	uintptr_t phase = 0;
	uintptr_t queues = 0;
};

Addresses g_addresses;

uintptr_t GlobalIn(const uint8_t* function, const char* pattern, size_t at)
{
	if (function == nullptr)
		return 0;

	const ImageSection body = { const_cast<uint8_t*>(function), ImageScanner::FunctionLength(function) };
	const uint8_t* const site = BytePattern::FindOnly(body, pattern);

	if (site == nullptr)
		return 0;

	const uintptr_t address = ImageScanner::ReadDword(site + at);
	return ImageScanner::InData(address) ? address : 0;
}

uint8_t* ResolveApplySettings()
{
	std::set<uint8_t*> targets;

	for (uint8_t* site : BytePattern::FindAll(ImageScanner::Code(), Off::kApplyAfterLoad))
		targets.insert(ImageScanner::CallTargetOf(site + Off::kApplyCallAt));

	return targets.size() == 1 ? *targets.begin() : nullptr;
}

uintptr_t Recorder()
{
	return TrainingInputMap::Addresses().recorder;
}

uintptr_t Queue(int player)
{
	return g_addresses.queues + player * RecordingState::kQueueBytes;
}

int32_t ReadInt(uintptr_t address)
{
	int32_t value = 0;
	TryRead(address, value);
	return value;
}

uintptr_t TakeRecord(int slot)
{
	const uintptr_t container = static_cast<uint32_t>(ReadInt(Recorder() + Dummy::kRecorderContainerPtr));

	if (container == 0 || slot < 0 || slot >= Dummy::kRecorderSlotCount)
		return 0;

	return container + Dummy::kRecorderTakeTable + slot * Dummy::kRecorderTakeStride;
}

RecordingPlan::Take ReadTake(int slot)
{
	RecordingPlan::Take take;
	const uintptr_t record = TakeRecord(slot);

	if (record == 0)
		return take;

	take.start = ReadInt(record + Dummy::kRecorderTakeStart);
	take.bytes = ReadInt(record + Dummy::kRecorderTakeLength);
	return take;
}

bool IsDummyBusy()
{
	PlayerState::State state = {};

	if (!PlayerState::Read(Players::Chara(PlayerControl::GetDummySide()), state))
		return false;

	return !state.actionable || PlayerState::IsAirborne(state);
}

RecordingPlan::Playback ReadPlayback(int slot)
{
	RecordingPlan::Playback playback;
	playback.playing = ReadInt(Recorder() + Dummy::kRecorderMode) == static_cast<int32_t>(Dummy::kRecorderModePlayback);
	playback.type = ReadInt(g_addresses.playbackType);
	playback.cursor = ReadInt(Recorder() + Dummy::kRecorderCursor);
	playback.take = ReadTake(slot);
	return playback;
}

int SavedSlot(const RecordingState& saved)
{
	int32_t slot = 0;
	std::memcpy(&slot, saved.recorder + Dummy::kRecorderSlot, sizeof(slot));
	return slot;
}

void ClearQueue(int player)
{
	uint8_t queue[RecordingState::kQueueBytes] = {};

	for (int record = 0; record < Off::kQueueRecords; ++record)
	{
		uint8_t* const at = queue + record * Off::kQueueRecordBytes;
		std::memcpy(at, &Off::kNeutralLever, sizeof(Off::kNeutralLever));
		std::memcpy(at + Off::kQueueRawLever, &Off::kNeutralLever, sizeof(Off::kNeutralLever));
	}

	TryWriteMemory(reinterpret_cast<void*>(Queue(player)), queue, sizeof(queue));
}

void RestoreQueue(int player, RecordingPlan::Queue source, const RecordingState& saved)
{
	if (source == RecordingPlan::Queue::Neutral)
	{
		ClearQueue(player);
		return;
	}

	TryWriteMemory(reinterpret_cast<void*>(Queue(player)), saved.queues[player], sizeof(saved.queues[player]));
}

void ResumePlayback(const RecordingState& saved)
{
	const uint32_t take = static_cast<uint32_t>(TakeRecord(SavedSlot(saved)));

	TryWriteMemory(reinterpret_cast<void*>(Recorder()), saved.recorder, sizeof(saved.recorder));
	TryWrite(Recorder() + Dummy::kRecorderTake, take);
	TryWrite(g_addresses.phase, saved.phase);

	for (int team = 0; team < Players::kTeams; ++team)
		Players::TakeFromAi(team);
}

}

bool RecordingStates::Resolve()
{
	Addresses found;
	found.applySettings = ResolveApplySettings();
	found.playbackType = GlobalIn(found.applySettings, Off::kPlaybackType, Off::kPlaybackTypeAt);
	found.phase = GlobalIn(found.applySettings, Off::kPlaybackPhase, Off::kPlaybackPhaseAt);
	found.queues = GlobalIn(TrainingInputMap::Addresses().resolvePlayerInput, Off::kInputQueues, Off::kInputQueuesAt);

	if (Recorder() == 0 || found.applySettings == nullptr || found.playbackType == 0 || found.phase == 0 || found.queues == 0)
	{
		LOG("RecordingState: unavailable (apply=%p type=0x%X phase=0x%X queues=0x%X)", found.applySettings,
			static_cast<unsigned>(found.playbackType), static_cast<unsigned>(found.phase),
			static_cast<unsigned>(found.queues));
		return false;
	}

	g_addresses = found;
	Anchors::Record("Apply dummy settings", reinterpret_cast<uintptr_t>(found.applySettings), "recording after a load");
	Anchors::Record("Dummy playback type", found.playbackType, "recording after a load");
	Anchors::Record("Input delay queues", found.queues, "recording after a load");
	return true;
}

void* RecordingStates::ApplyDummySettings()
{
	return g_addresses.applySettings;
}

RecordingState RecordingStates::Capture()
{
	RecordingState state;

	if (g_addresses.applySettings == nullptr)
		return state;

	state.valid = TryReadMemory(state.recorder, reinterpret_cast<const void*>(Recorder()), sizeof(state.recorder)) &&
		TryReadMemory(state.queues, reinterpret_cast<const void*>(g_addresses.queues), sizeof(state.queues));
	state.phase = ReadInt(g_addresses.phase);
	state.playback = ReadPlayback(SavedSlot(state));
	state.playback.dummyBusy = IsDummyBusy();
	return state;
}

void RecordingStates::Restore(const RecordingState& saved)
{
	if (g_addresses.applySettings == nullptr)
		return;

	const RecordingPlan::Playback* const playback = saved.valid ? &saved.playback : nullptr;
	const RecordingPlan::Plan plan = RecordingPlan::Decide(playback, ReadPlayback(SavedSlot(saved)));
	const int dummy = PlayerControl::GetDummySide();

	RestoreQueue(dummy, plan.dummy, saved);
	RestoreQueue(1 - dummy, plan.player, saved);

	if (plan.resume)
		ResumePlayback(saved);
}
