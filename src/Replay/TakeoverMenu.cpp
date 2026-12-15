#include "Replay/TakeoverMenu.h"

namespace {

constexpr TakeoverMenuEntry kStart = { TakeoverAction::Start, "Initiate Replay Assist",
	"Start Replay Assist.\nYou can take control of the player on the designated side.", true };
constexpr TakeoverMenuEntry kExit = { TakeoverAction::Exit, "Exit Replay Assist", "Exit Replay Assist feature." };
constexpr TakeoverMenuEntry kRestart = { TakeoverAction::Restart, "Restart Replay Assist",
	"Restart Replay Assist feature." };
constexpr TakeoverMenuEntry kStartPlus = { TakeoverAction::StartPlus, "Initiate Replay Assist Plus",
	"Start Replay Assist Plus. Any controls you've overwritten with Replay Assist will remain,\n"
	"allowing you to take control of the opposing side afterwards." };
constexpr TakeoverMenuEntry kExitPlus = { TakeoverAction::ExitPlus, "Exit Replay Assist Plus",
	"Exit Replay Assist Plus feature." };
constexpr TakeoverMenuEntry kRestartPlus = { TakeoverAction::Restart, "Restart Replay Assist Plus",
	"Restart Replay Assist Plus feature." };

}

int TakeoverMenu::Entries(const TakeoverSession& session, TakeoverMenuEntry (&out)[kMaxEntries])
{
	if (!session.IsRunning())
	{
		out[0] = kStart;
		return 1;
	}

	out[0] = kExit;

	if (session.IsPlus())
	{
		out[1] = kExitPlus;
		out[2] = kRestartPlus;
		return 3;
	}

	out[1] = kRestart;
	out[2] = kStartPlus;
	out[2].enabled = session.Allows(TakeoverAction::StartPlus);
	return 3;
}
