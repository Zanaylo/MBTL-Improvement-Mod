#pragma once

#include "Core/FileIndex.h"

class IFileSource
{
public:
	virtual ~IFileSource() = default;

	virtual void Contribute(FileIndex& into) const = 0;
};
