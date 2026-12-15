#pragma once

class ITickListener
{
public:
	virtual ~ITickListener() = default;

	virtual void BeforeBattleTick() {}
	virtual void OnBattleTick() = 0;
};
