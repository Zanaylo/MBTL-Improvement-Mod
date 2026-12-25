#include "Overlay/Native/TrainingMenuItems.h"

#include "Game/Menus/TrainingMenu.h"
#include "Overlay/FrameMeterHud.h"
#include "Overlay/Hud/HealthReadout.h"
#include "Overlay/Hud/ProrationHud.h"
#include "Overlay/Window/HitboxOverlay.h"
#include "Training/BattleHud.h"
#include "Training/CharacterDraw.h"
#include "Training/FrameStepper.h"
#include "Training/GameState.h"
#include "Training/RapidBeat/RapidBeat.h"

#include <atomic>

namespace {

constexpr int kNoRequest = TrainingMenu::kNoValue;

const char* const kToggleChoices[] = { "Off", "On" };
constexpr int kToggleChoiceCount = static_cast<int>(sizeof(kToggleChoices) / sizeof(kToggleChoices[0]));

// The order is the game's own type number, as in character select.
const char* const kRapidBeatChoices[] = { "On", "On (A+B)", "Off", "Air Off" };
constexpr int kRapidBeatChoiceCount = static_cast<int>(sizeof(kRapidBeatChoices) / sizeof(kRapidBeatChoices[0]));

const TrainingMenu::PageSpec kPage = {
	"Improvement Mod",
	"Training tools added by MBTL Improvement Mod."
};

struct Binding
{
	int id;
	const char* word;
	const char* info;
	const char* const* choices;
	int choiceCount;
	int (*read)();
	void (*write)(int);
};

int ReadFrameMeter() { return FrameMeterHud::IsVisible() ? 1 : 0; }
void WriteFrameMeter(int v) { FrameMeterHud::SetVisible(v != 0); }

int ReadHitboxes() { return HitboxOverlay::IsShown() ? 1 : 0; }
void WriteHitboxes(int v) { HitboxOverlay::SetShown(v != 0); }

int ReadHealthValues() { return HealthReadout::IsVisible() ? 1 : 0; }
void WriteHealthValues(int v) { HealthReadout::SetVisible(v != 0); }

int ReadProration() { return ProrationHud::IsVisible() ? 1 : 0; }
void WriteProration(int v) { ProrationHud::SetVisible(v != 0); }

int ReadHideHud() { return BattleHud::IsHidden() ? 1 : 0; }
void WriteHideHud(int v) { BattleHud::SetHidden(v != 0); }

int ReadHideChars() { return (CharacterDraw::IsHidden() && CharacterDraw::EffectsHidden()) ? 1 : 0; }
void WriteHideChars(int v)
{
	CharacterDraw::SetHidden(v != 0);
	CharacterDraw::SetEffectsHidden(v != 0);
}

int ReadFreezeFrame() { return FrameStepper::IsPaused() ? 1 : 0; }
void WriteFreezeFrame(int v)
{
	FrameStepper::SetPaused(v != 0);
}

template <int Side>
int ReadRapidBeat() { return RapidBeat::Type(Side); }
template <int Side>
void WriteRapidBeat(int v) { RapidBeat::Choose(Side, v); }

const Binding kBindings[] = {
	{ 0x1008, "Rapid Beat (P1)",
		"Change player 1's Rapid Beat type without going back to character select.",
		kRapidBeatChoices, kRapidBeatChoiceCount, &ReadRapidBeat<0>, &WriteRapidBeat<0> },
	{ 0x1009, "Rapid Beat (P2)",
		"Change player 2's Rapid Beat type without going back to character select.",
		kRapidBeatChoices, kRapidBeatChoiceCount, &ReadRapidBeat<1>, &WriteRapidBeat<1> },
	{ 0x1001, "Frame Meter Display",
		"Show the live startup, active, recovery and advantage frame meter.",
		kToggleChoices, kToggleChoiceCount, &ReadFrameMeter, &WriteFrameMeter },
	{ 0x1002, "Hitbox Display",
		"Show pushboxes, hurtboxes, invulnerability and active hitboxes.",
		kToggleChoices, kToggleChoiceCount, &ReadHitboxes, &WriteHitboxes },
	{ 0x1003, "Health Values",
		"Show exact HP numbers under both health bars.",
		kToggleChoices, kToggleChoiceCount, &ReadHealthValues, &WriteHealthValues },
	{ 0x1004, "Proration Display",
		"Show combo scaling, proration and hit count while comboing.",
		kToggleChoices, kToggleChoiceCount, &ReadProration, &WriteProration },
	{ 0x1005, "Hide HUD",
		"Hide the in-game battle HUD for clean capture and labbing.",
		kToggleChoices, kToggleChoiceCount, &ReadHideHud, &WriteHideHud },
	{ 0x1006, "Hide Characters & Effects",
		"Hide characters, shadows and effects so only the stage is drawn.",
		kToggleChoices, kToggleChoiceCount, &ReadHideChars, &WriteHideChars },
	{ 0x1007, "Freeze Frame",
		"Freeze battle simulation to step frame by frame with the step hotkey.",
		kToggleChoices, kToggleChoiceCount, &ReadFreezeFrame, &WriteFreezeFrame },
};

constexpr int kBindingCount = static_cast<int>(sizeof(kBindings) / sizeof(kBindings[0]));

std::atomic<int> g_shown[kBindingCount];
std::atomic<int> g_requested[kBindingCount];

class Client : public TrainingMenu::IClient
{
public:
	TrainingMenu::PageSpec Page() const override
	{
		return kPage;
	}

	int ItemCount() const override
	{
		return GameState::AllowsTrainingTools() ? kBindingCount : 0;
	}

	TrainingMenu::ItemSpec Item(int index) const override
	{
		const Binding& b = kBindings[index];
		return { b.id, b.word, b.info, b.choices, b.choiceCount, g_shown[index].load(std::memory_order_acquire), false };
	}

	void BeforeUpdate() override
	{
		for (int i = 0; i < kBindingCount; ++i)
		{
			if (g_requested[i].load(std::memory_order_acquire) == kNoRequest)
				TrainingMenu::SetValue(kBindings[i].id, g_shown[i].load(std::memory_order_acquire));
		}
	}

	void AfterUpdate() override
	{
		for (int i = 0; i < kBindingCount; ++i)
		{
			const int value = TrainingMenu::GetValue(kBindings[i].id);
			if (value == TrainingMenu::kNoValue || value == g_shown[i].load(std::memory_order_acquire))
				continue;

			g_requested[i].store(value, std::memory_order_release);
			g_shown[i].store(value, std::memory_order_release);
		}
	}
};

Client g_client;

}

bool TrainingMenuItems::Install()
{
	for (int i = 0; i < kBindingCount; ++i)
	{
		g_shown[i].store(0, std::memory_order_release);
		g_requested[i].store(kNoRequest, std::memory_order_release);
	}

	return TrainingMenu::Install(&g_client);
}

void TrainingMenuItems::OnFrame()
{
	for (int i = 0; i < kBindingCount; ++i)
	{
		const int requested = g_requested[i].exchange(kNoRequest, std::memory_order_acq_rel);
		if (requested != kNoRequest)
			kBindings[i].write(requested);

		g_shown[i].store(kBindings[i].read(), std::memory_order_release);
	}
}
