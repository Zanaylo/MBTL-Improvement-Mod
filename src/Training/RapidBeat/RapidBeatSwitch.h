#pragma once

#include <array>
#include <cstdint>
#include <unordered_map>

class ICommandListLoader
{
public:
	virtual ~ICommandListLoader() = default;
	virtual bool Load(uintptr_t chara) = 0;
};

class RapidBeatSwitch
{
public:
	static constexpr int kTypes = 4;

	explicit RapidBeatSwitch(ICommandListLoader& loader);

	void Observe(uintptr_t chara);
	bool Use(uintptr_t chara, int type);
	bool FollowType(uintptr_t chara);
	void Forget();

private:
	struct Known
	{
		std::array<uint32_t, kTypes> lists = {};
		int live = 0;
	};

	bool Install(uintptr_t chara, Known& known, int type);

	ICommandListLoader& m_loader;
	std::unordered_map<uintptr_t, Known> m_known;
};
