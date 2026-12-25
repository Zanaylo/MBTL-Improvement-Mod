#pragma once

#include "Training/Dummy/ReversalSetup.h"

#include <string>
#include <vector>

namespace ReversalDelay
{
	struct Move
	{
		int id;
		std::string name;
	};

	bool Install();
	bool IsAvailable();
	void OnFrame();

	ReversalSetup Current();
	void Change(const ReversalSetup& setup);

	int HitMove(int slot);
	std::vector<Move> DummyMoves();
}
