#pragma once

#include "Training/RapidBeat/RapidBeatMap.h"
#include "Training/RapidBeat/RapidBeatSwitch.h"

class GameCommandLists : public ICommandListLoader
{
public:
	explicit GameCommandLists(const RapidBeatAddresses& map);

	bool Load(uintptr_t chara) override;

private:
	const RapidBeatAddresses& m_map;
};
