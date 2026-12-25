#include "Core/PadCombo.h"

#include <cstring>

namespace {

constexpr char kSeparator = '+';

const char* const kNames[PadCombo::kButtons] = {
	"DPad Up", "DPad Down", "DPad Left", "DPad Right",
	"Start", "Back", "L3", "R3",
	"LB", "RB", "Guide", "Unused",
	"A", "B", "X", "Y",
	"LT", "RT",
};

PadCombo::Buttons ButtonNamed(const std::string& name)
{
	for (int button = 0; button < PadCombo::kButtons; ++button)
	{
		if (_stricmp(kNames[button], name.c_str()) == 0)
			return 1u << button;
	}

	return 0;
}

std::string Trimmed(const std::string& text)
{
	const size_t first = text.find_first_not_of(' ');

	if (first == std::string::npos)
		return std::string();

	return text.substr(first, text.find_last_not_of(' ') - first + 1);
}

}

PadCombo::Buttons PadCombo::Parse(const std::string& text)
{
	Buttons combo = 0;
	size_t at = 0;

	while (at <= text.size())
	{
		const size_t end = text.find(kSeparator, at);
		const size_t length = end == std::string::npos ? text.size() - at : end - at;
		const Buttons button = ButtonNamed(Trimmed(text.substr(at, length)));

		if (button == 0)
			return 0;

		combo |= button;

		if (end == std::string::npos)
			break;

		at = end + 1;
	}

	return combo;
}

std::string PadCombo::Format(Buttons combo)
{
	std::string text;

	for (int button = 0; button < kButtons; ++button)
	{
		if ((combo & (1u << button)) == 0)
			continue;

		if (!text.empty())
			text += kSeparator;

		text += kNames[button];
	}

	return text;
}

bool PadCombo::Pressed(Buttons combo, Buttons now, Buttons before)
{
	return combo != 0 && (now & combo) == combo && (before & combo) != combo;
}

void PadCombo::Capture::Begin()
{
	m_collected = 0;
	m_ready = false;
}

PadCombo::Buttons PadCombo::Capture::Feed(Buttons now)
{
	if (!m_ready)
	{
		m_ready = now == 0;
		return 0;
	}

	if (now != 0)
	{
		m_collected |= now;
		return 0;
	}

	const Buttons combo = m_collected;
	m_collected = 0;
	return combo;
}

PadCombo::Buttons PadCombo::Capture::Collected() const
{
	return m_collected;
}
