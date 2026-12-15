#include "Replay/ReplayDebugSection.h"

#include "Replay/ReplayPlayback.h"
#include "Replay/ReplayTakeover.h"
#include "Replay/ReplayTransport.h"
#include "Replay/TakeoverPads.h"
#include "Replay/TakeoverPauseMenu.h"

#include <imgui.h>

namespace {

const char* PhaseName(const TakeoverSession& session)
{
	if (session.IsStandby())
		return "standby";

	return session.IsActive() ? "active" : "idle";
}

}

void ReplayDebugSection::Draw()
{
	ImGui::Text("Status: %s", ReplayTakeover::StatusText());

	if (!ReplayTakeover::IsAvailable())
		return;

	const TakeoverSession& session = ReplayTakeover::Session();
	const ReplayTakeover::Stats& stats = ReplayTakeover::GetStats();

	ImGui::Text("Replay playing %s, menu items %d", ReplayPlayback::IsPlaying() ? "yes" : "no",
		TakeoverPauseMenu::ItemsShown());
	ImGui::Text("Session %s%s, controls %dP, lead-in %d, take %s", PhaseName(session), session.IsPlus() ? " (Plus)" : "",
		session.ControlledSide() + 1, session.LeadInLeft(), session.HasTake() ? "yes" : "no");
	ImGui::Text("Pad %d, pressed now %d, slots %d / %d", stats.pad, TakeoverPads::Pressed(), TakeoverPads::Slot(0),
		TakeoverPads::Slot(1));
	ImGui::Text("Replay buttons %s, fast forward %s, slow motion %s, held %s", ReplayTransport::IsAvailable() ? "ready" :
		"not available", ReplayTransport::IsFast() ? "on" : "off", ReplayPlayback::IsSlow() ? "on" : "off",
		ReplayPlayback::IsHolding() ? "yes" : "no");
	ImGui::Text("Seek steps %u, input steps %u, feeds %u", stats.seekSteps, stats.inputSteps, stats.feeds);
	ImGui::Text("Player frames %u, take frames %u, frozen frames %u", stats.playerFrames, stats.takeFrames,
		stats.frozenFrames);
	ImGui::Text("Snapshot at replay frame %d, loads %u, rounds over %u", stats.snapshotFrame, stats.loads,
		stats.roundOvers);
}
