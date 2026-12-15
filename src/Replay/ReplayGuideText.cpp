#include "Replay/ReplayGuideText.h"

#include <cstdio>
#include <string>

void ReplayGuideText::Compose(const ReplayGuideLabels& labels, char* out, size_t size)
{
	const struct
	{
		const char* icon;
		const char* label;
	} entries[] = {
		{ "%OK%", labels.confirm },
		{ "%CANCEL%", labels.stepFrame },
		{ "%DPAD_L%", labels.rewind },
		{ "%DPAD_R%", labels.skip },
		{ "%L1%", labels.slow },
		{ "%R1%", labels.fast },
		{ "%L2%", labels.previousRound },
		{ "%R2%", labels.nextRound },
	};

	std::string text;

	for (const auto& entry : entries)
	{
		if (entry.label == nullptr)
			continue;

		text += text.empty() ? "" : " ";
		text += entry.icon;
		text += entry.label;
	}

	snprintf(out, size, "%s", text.c_str());
}
