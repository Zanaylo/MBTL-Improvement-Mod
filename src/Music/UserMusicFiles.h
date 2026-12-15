#pragma once

#include "Game/FileSource.h"

class UserMusicFiles : public IFileSource
{
public:
	void Contribute(FileIndex& into) const override;
};
