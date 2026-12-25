#pragma once

#include "Hooks/HookManager.h"

template <typename Fn>
class MethodHook
{
public:
	explicit MethodHook(const char* label)
		: m_label(label)
	{
	}

	bool Install(void* target, Fn handler)
	{
		if (!HookManager::CreateAndEnableHook(target, reinterpret_cast<void*>(handler),
			reinterpret_cast<void**>(&m_original), m_label))
		{
			m_original = nullptr;
			return false;
		}

		m_target = target;
		return true;
	}

	Fn Original() const { return m_original; }
	bool IsLive() const { return m_original != nullptr; }
	void* Target() const { return m_target; }
	const char* Label() const { return m_label; }

private:
	const char* m_label;
	void* m_target = nullptr;
	Fn m_original = nullptr;
};
