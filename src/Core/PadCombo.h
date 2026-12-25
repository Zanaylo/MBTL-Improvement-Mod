#pragma once

#include <cstdint>
#include <string>

namespace PadCombo
{
	using Buttons = uint32_t;

	constexpr int kButtons = 18;
	constexpr int kLeftTrigger = 16;
	constexpr int kRightTrigger = 17;

	Buttons Parse(const std::string& text);
	std::string Format(Buttons combo);
	bool Pressed(Buttons combo, Buttons now, Buttons before);

	class Capture
	{
	public:
		void Begin();
		Buttons Feed(Buttons now);
		Buttons Collected() const;

	private:
		Buttons m_collected = 0;
		bool m_ready = false;
	};
}
