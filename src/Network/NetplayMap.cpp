#include "Network/NetplayMap.h"

#include "Core/logger.h"
#include "Game/Anchors.h"
#include "Game/GameOffsets.h"
#include "Hooks/BytePattern.h"
#include "Hooks/ImageScanner.h"
#include "Network/GgpoLayout.h"
#include "Training/BattleMap.h"

#include <vector>

namespace {

namespace Code = GameOffsets::NetplayCode;

NetplayAddresses g_addresses;
bool g_complete = false;

uint8_t* Find(const char* pattern)
{
	return BytePattern::FindOnly(ImageScanner::Code(), pattern);
}

uintptr_t Operand(const uint8_t* match, size_t offset)
{
	const uintptr_t global = match != nullptr ? ImageScanner::ReadDword(match + offset) : 0;
	return ImageScanner::InData(global) ? global : 0;
}

uint8_t* BackendCtor()
{
	uint8_t* ctor = nullptr;
	const auto* const table = reinterpret_cast<const uint8_t*>(GgpoLayout::BackendTable());

	if (table == nullptr)
		return nullptr;

	for (uint8_t* function : ImageScanner::FunctionsReferencing({ const_cast<uint8_t*>(table) }))
	{
		if (!ImageScanner::ReturnsWith(function, Code::kCtorStackBytes))
			continue;

		if (ctor != nullptr)
			return nullptr;

		ctor = function;
	}

	return ctor;
}

uint8_t* OperatorDelete()
{
	const uint8_t* const player = Find(Code::kDeletePlayerBackend);
	const uint8_t* const spectator = Find(Code::kDeleteSpectatorBackend);

	if (player == nullptr || spectator == nullptr)
		return nullptr;

	uint8_t* const target = ImageScanner::CallTargetOf(player + Code::kDeleteCallAt);
	return target == ImageScanner::CallTargetOf(spectator + Code::kDeleteCallAt) ? target : nullptr;
}

bool Check(const char* name, uintptr_t address)
{
	Anchors::Record(name, address, "netplay add-ons");

	if (address != 0)
		return true;

	LOG("NetplayMap: %s was not found in this game version", name);
	return false;
}

bool Check(const char* name, const uint8_t* address)
{
	return Check(name, reinterpret_cast<uintptr_t>(address));
}

}

bool NetplayMap::Initialize()
{
	if (!ImageScanner::Initialize() || !GgpoLayout::Resolve())
		return false;

	const uint8_t* const load = Find(Code::kLoadState);

	g_addresses.saveState = Find(Code::kSaveState);
	g_addresses.startSession = Find(Code::kStartSession);
	g_addresses.backendCtor = BackendCtor();
	g_addresses.operatorDelete = OperatorDelete();
	g_addresses.serializeState = g_addresses.saveState != nullptr
		? ImageScanner::CallTargetOf(g_addresses.saveState + Code::kSaveSerializeCallAt)
		: nullptr;

	g_addresses.session = BattleMap::Addresses().session;
	g_addresses.savedFrames = Operand(g_addresses.saveState, Code::kSaveCounterAt);
	g_addresses.netplayFrame = Operand(load, Code::kLoadFrameAt);
	g_addresses.simFrame = Operand(load, Code::kLoadSimFrameAt);
	g_addresses.soundRollback = Operand(Find(Code::kEndSoundRollback), Code::kEndSoundRollbackAt);

	bool complete = Check("Netplay session start", g_addresses.startSession);
	complete &= Check("GGPO player backend constructor", g_addresses.backendCtor);
	complete &= Check("Game sized delete", g_addresses.operatorDelete);
	complete &= Check("Battle state writer", g_addresses.serializeState);
	complete &= Check("GGPO saved frames", g_addresses.savedFrames);
	complete &= Check("Netplay frame", g_addresses.netplayFrame);
	complete &= Check("Netplay simulated frame", g_addresses.simFrame);
	complete &= Check("Sound rollback flag", g_addresses.soundRollback);

	g_complete = complete && g_addresses.session != 0;
	return g_complete;
}

bool NetplayMap::IsComplete()
{
	return g_complete;
}

const NetplayAddresses& NetplayMap::Addresses()
{
	return g_addresses;
}
