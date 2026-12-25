#include "Game/GameString.h"

#include "Game/GameField.h"
#include "Game/GameOffsets.h"

namespace {

namespace Off = GameOffsets::String;

}

const char* GameString::Text(uintptr_t string)
{
	if (GameField::At(string, Off::kCapacity) <= Off::kInlineCapacity)
		return reinterpret_cast<const char*>(string);

	return reinterpret_cast<const char*>(GameField::At(string, 0));
}
