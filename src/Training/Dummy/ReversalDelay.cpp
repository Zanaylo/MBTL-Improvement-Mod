#include "Training/Dummy/ReversalDelay.h"

#include "Core/IniStore.h"
#include "Core/Settings.h"
#include "Core/logger.h"
#include "Core/utils.h"
#include "Game/GameOffsets.h"
#include "Game/GameString.h"
#include "Game/GameText.h"
#include "Hooks/HookManager.h"
#include "Training/Dummy/ReversalMap.h"
#include "Training/Dummy/ReversalPlan.h"
#include "Training/FrameStepper.h"
#include "Training/GameState.h"
#include "Training/TickListener.h"

#include <algorithm>
#include <mutex>

namespace {

namespace Off = GameOffsets::Reversal;

using TakeAction_t = int(__fastcall*)(void* chara, int* handled);
using FindTrigger_t = int(__cdecl*)();
using Random_t = int(__fastcall*)(void* state, void* unused, int count);

constexpr const char* kSection = "TrainingReversal";
constexpr int kNoCharacter = -1;
constexpr size_t kTextBytes = 256;
constexpr uintptr_t kLargestTable = 0x4000;

ReversalAddresses g_map;
TakeAction_t g_takeActionOriginal = nullptr;
FindTrigger_t g_findTriggerOriginal = nullptr;

bool g_installed = false;
bool g_hooksEnabled = true;
int g_character = kNoCharacter;
ReversalPlan::Trigger g_trigger = ReversalPlan::Trigger::Hit;

std::mutex g_setupMutex;
ReversalSetup g_setup;

class PendingMove
{
public:
	explicit PendingMove(int move)
	{
		std::copy_n(g_map.moves, ReversalList::kSlots, m_moves);
		std::fill_n(g_map.moves, ReversalList::kSlots, 0);
		g_map.moves[0] = move;
	}

	~PendingMove()
	{
		std::copy_n(m_moves, ReversalList::kSlots, g_map.moves);
	}

	PendingMove(const PendingMove&) = delete;
	PendingMove& operator=(const PendingMove&) = delete;

private:
	int m_moves[ReversalList::kSlots] = {};
};

ReversalList ListFor(ReversalPlan::Trigger trigger)
{
	const ReversalSetup setup = ReversalDelay::Current();
	if (trigger == ReversalPlan::Trigger::Block)
		return setup.block;

	ReversalList list;
	for (int slot = 0; slot < ReversalList::kSlots; ++slot)
		list.entries[slot] = { g_map.moves[slot], setup.hitDelays[slot], setup.hitEnabled[slot] };

	return list;
}

bool IsDummy(const void* chara)
{
	return static_cast<const uint8_t*>(chara)[g_map.charaSide] != *g_map.playerSide;
}

int Perform(void* chara, int* handled, int move)
{
	const PendingMove pending(move);
	return g_takeActionOriginal(chara, handled);
}

int Postpone(void* chara, int* handled, ReversalPlan::Pick pick, int delay)
{
	const int playback = *g_map.playback;
	*g_map.playback = Off::kPlaybackNone;
	const int result = Perform(chara, handled, 0);
	*g_map.playback = playback;

	if (*g_map.pending == ReversalPlan::kIdle)
		*g_map.pending = ReversalPlan::Wait(pick, delay);

	return result;
}

int Begin(void* chara, int* handled)
{
	const ReversalPlan::Trigger trigger = g_trigger;
	const ReversalList list = ListFor(trigger);
	int slots[ReversalList::kSlots] = {};
	const int count = ReversalPlan::Candidates(list, slots);
	if (count == 0)
		return Perform(chara, handled, 0);

	const auto random = reinterpret_cast<Random_t>(g_map.random);
	const int slot = slots[random(g_map.randomState, nullptr, count)];
	const ReversalEntry& entry = list.entries[slot];
	if (entry.delay == 0)
		return Perform(chara, handled, entry.move);

	return Postpone(chara, handled, { trigger, slot }, entry.delay);
}

int Fire(void* chara, int* handled, uint32_t due)
{
	const ReversalPlan::Pick pick = ReversalPlan::PickOf(due);
	const ReversalEntry entry = ListFor(pick.trigger).entries[pick.slot];

	*g_map.pending = Off::kPendingRequest;
	const int result = Perform(chara, handled, entry.IsActive() ? entry.move : 0);
	*g_map.pending = due;
	return result;
}

int __fastcall HookedTakeAction(void* chara, int* handled)
{
	const uint32_t state = *g_map.pending;
	const bool requested = state == Off::kPendingRequest;
	const bool due = ReversalPlan::IsDue(state);

	if ((!requested && !due) || !IsDummy(chara) || *g_map.playback == Off::kPlaybackOnReversal)
		return g_takeActionOriginal(chara, handled);

	return requested ? Begin(chara, handled) : Fire(chara, handled, state);
}

void ForgetWait()
{
	if (ReversalPlan::IsWaiting(*g_map.pending))
		*g_map.pending = ReversalPlan::kIdle;
}

int __cdecl HookedFindTrigger()
{
	const int kind = g_findTriggerOriginal();
	if (kind == 0)
		return kind;

	g_trigger = kind == Off::kTriggerBlock ? ReversalPlan::Trigger::Block : ReversalPlan::Trigger::Hit;
	ForgetWait();
	return kind;
}

class Clock : public ITickListener
{
public:
	void OnBattleTick() override
	{
		if (!g_hooksEnabled || GameState::IsGamePaused())
			return;

		*g_map.pending = ReversalPlan::Advance(*g_map.pending);
	}
};

Clock g_clock;

std::string KeyOf(int character)
{
	return "Character" + std::to_string(character);
}

void LoadFor(int character)
{
	char text[kTextBytes] = {};
	Ini::GetString(kSection, KeyOf(character).c_str(), "", text, sizeof(text), Settings::IniPath().c_str());

	std::lock_guard<std::mutex> lock(g_setupMutex);
	g_setup = ReversalSetup::Parse(text);
	g_character = character;
}

void FollowCharacter()
{
	const int character = GameState::LoadedCharacter(*g_map.playerSide == 0 ? 1 : 0);
	if (character != kNoCharacter && character != g_character)
		LoadFor(character);
}

// The game alone plays every move in its own list, so an unchecked one still needs the hooks.
bool HasMoves(ReversalPlan::Trigger trigger)
{
	return ReversalPlan::HasMoves(ListFor(trigger));
}

void EnableHooks(bool enabled)
{
	if (enabled == g_hooksEnabled)
		return;

	HookManager::SetHooksEnabled({ g_map.takeAction, g_map.findTrigger }, enabled);
	g_hooksEnabled = enabled;
	ForgetWait();
	LOG("ReversalDelay: hooks %s", enabled ? "on" : "parked");
}

std::string CommandName(uintptr_t command)
{
	char name[kTextBytes] = {};
	GameText::ToOverlay(GameString::Text(command + Off::kCommandName), name, sizeof(name));
	return name;
}

}

bool ReversalDelay::Install()
{
	if (g_installed)
		return true;

	if (!ReversalMap::Resolve(g_map))
	{
		LOG("ReversalDelay: does not work in this game version");
		return false;
	}

	g_installed = HookManager::CreateHook(g_map.takeAction, reinterpret_cast<void*>(&HookedTakeAction),
			reinterpret_cast<void**>(&g_takeActionOriginal), "ReversalDelay::TakeAction") &&
		HookManager::CreateHook(g_map.findTrigger, reinterpret_cast<void*>(&HookedFindTrigger),
			reinterpret_cast<void**>(&g_findTriggerOriginal), "ReversalDelay::FindTrigger");

	if (g_installed)
		FrameStepper::AddTickListener(&g_clock);

	LOG("ReversalDelay: %s", g_installed ? "ready" : "could not hook the reversal action");
	return g_installed;
}

bool ReversalDelay::IsAvailable()
{
	return g_installed && GameState::IsOfflineTraining();
}

void ReversalDelay::OnFrame()
{
	if (!g_installed)
		return;

	const bool available = IsAvailable();
	if (available)
		FollowCharacter();

	EnableHooks(available && (HasMoves(ReversalPlan::Trigger::Hit) || HasMoves(ReversalPlan::Trigger::Block)));
}

ReversalSetup ReversalDelay::Current()
{
	std::lock_guard<std::mutex> lock(g_setupMutex);
	return g_setup;
}

void ReversalDelay::Change(const ReversalSetup& setup)
{
	if (g_character == kNoCharacter)
		return;

	{
		std::lock_guard<std::mutex> lock(g_setupMutex);
		g_setup = setup;
	}

	Settings::SaveString(kSection, KeyOf(g_character).c_str(), setup.Format().c_str());
}

int ReversalDelay::HitMove(int slot)
{
	return g_installed && slot >= 0 && slot < ReversalList::kSlots ? g_map.moves[slot] : 0;
}

std::vector<ReversalDelay::Move> ReversalDelay::DummyMoves()
{
	std::vector<Move> moves;
	if (!IsAvailable())
		return moves;

	const uintptr_t begin = g_map.commands[0];
	const uintptr_t end = g_map.commands[1];
	if (begin == 0 || end <= begin || end - begin > kLargestTable)
		return moves;

	for (uintptr_t at = begin; at + Off::kCommandStride <= end; at += Off::kCommandStride)
	{
		const int command = *reinterpret_cast<const int*>(at);
		const int index = *reinterpret_cast<const int*>(at + Off::kCommandIndex);
		if (command > 0)
			moves.push_back({ command * Off::kMoveCommandScale + index + 1, CommandName(at) });
	}

	return moves;
}
