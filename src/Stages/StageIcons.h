#pragma once

#include "Stages/FbGameFolder.h"

#include <string>

namespace StageIcons
{
	bool Apply(FbGameFolder::Game game, const std::string& source, const std::string& name, const std::string& target);
	void Refresh();
}
