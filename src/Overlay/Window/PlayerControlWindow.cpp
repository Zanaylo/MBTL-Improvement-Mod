#include "Overlay/Window/PlayerControlWindow.h"

#include "Core/utils.h"
#include "Game/GameOffsets.h"
#include "Overlay/UiScale.h"
#include "Palette/Characters.h"
#include "Palette/PaletteOwner.h"
#include "Performance/InputLagMeter.h"
#include "Training/Dummy/PlayerControl.h"
#include "Training/GameState.h"
#include "Training/Players.h"

#include <imgui.h>

#include <cfloat>
#include <cstdint>

namespace {

constexpr ImU32 kLit = IM_COL32(110, 210, 255, 255);
constexpr ImU32 kDim = IM_COL32(55, 62, 78, 255);
constexpr ImU32 kEdge = IM_COL32(18, 20, 28, 255);

void DrawStick(uint8_t lever, float cell)
{
	const ImVec2 at = ImGui::GetCursorScreenPos();
	ImDrawList* const draw = ImGui::GetWindowDrawList();
	const float pad = 2.0f;

	for (int row = 0; row < 3; ++row)
	{
		for (int column = 0; column < 3; ++column)
		{
			const int number = 7 - row * 3 + column;
			const bool on = number == static_cast<int>(lever) || (number == 5 && lever == 0);
			const ImVec2 a(at.x + column * cell + pad, at.y + row * cell + pad);
			const ImVec2 b(a.x + cell - pad * 2.0f, a.y + cell - pad * 2.0f);

			draw->AddRectFilled(a, b, on ? kLit : kDim, 2.0f);
			draw->AddRect(a, b, kEdge, 2.0f);
		}
	}

	ImGui::Dummy(ImVec2(cell * 3.0f, cell * 3.0f));
}

void DrawButtons(uint8_t buttons, float size)
{
	const ImVec2 at = ImGui::GetCursorScreenPos();
	ImDrawList* const draw = ImGui::GetWindowDrawList();
	const float radius = size * 0.5f;

	for (int bit = 0; bit < 4; ++bit)
	{
		const bool on = (buttons & (1u << bit)) != 0;
		const ImVec2 centre(at.x + radius + bit * (size + 6.0f), at.y + radius);

		draw->AddCircleFilled(centre, radius, on ? kLit : kDim);
		draw->AddCircle(centre, radius, kEdge);

		const char name[2] = { "ABCD"[bit], '\0' };
		const ImVec2 text = ImGui::CalcTextSize(name);
		draw->AddText(ImVec2(centre.x - text.x * 0.5f, centre.y - text.y * 0.5f),
			on ? IM_COL32(10, 12, 18, 255) : IM_COL32(190, 198, 214, 255), name);
	}

	ImGui::Dummy(ImVec2((size + 6.0f) * 4.0f, size));
}

uint8_t MirrorLever(uint8_t lever, bool facingLeft)
{
	if (!facingLeft)
		return lever;

	switch (lever)
	{
	case 1: return 3;
	case 3: return 1;
	case 4: return 6;
	case 6: return 4;
	case 7: return 9;
	case 9: return 7;
	default: return lever;
	}
}

bool IsFacingLeft(int player)
{
	const uintptr_t chara = Players::Chara(player);
	if (chara == 0)
		return false;

	uint8_t facing = 0;
	return TryRead(chara + GameOffsets::Objects::kFacing, facing) && facing != 0;
}

}

PlayerControlWindow::PlayerControlWindow(const std::string& title, bool closable, ImGuiWindowFlags windowFlags)
	: IWindow(title, closable, windowFlags)
{
}

void PlayerControlWindow::BeforeDraw()
{
	ImGui::SetNextWindowSize(Ui::Scaled(440.0f, 360.0f), ImGuiCond_FirstUseEver);
	ImGui::SetNextWindowSizeConstraints(Ui::Scaled(360.0f, 220.0f), ImVec2(FLT_MAX, FLT_MAX));
}

void PlayerControlWindow::Draw()
{
	if (!PlayerControl::IsAvailable())
	{
		ImGui::TextDisabled("%s", PlayerControl::GetStatus());
		return;
	}

	if (!GameState::AllowsTrainingTools())
	{
		ImGui::TextDisabled("%s", GameState::StatusText());
		return;
	}

	const int home = PlayerControl::GetHomeSide();
	const int away = home == 0 ? 1 : 0;
	InputLagMeter::KeepAlive(PlayerControl::GetMode() == PlayerControl::Mode_Other ? away : home);

	if (ImGui::BeginTable("##sides", 2, ImGuiTableFlags_SizingStretchSame))
	{
		ImGui::TableNextRow();

		for (int player = 0; player < 2; ++player)
		{
			ImGui::TableNextColumn();
			DrawSide(player);
		}

		ImGui::EndTable();
	}

	DrawRoutingAndLag();
}

void PlayerControlWindow::DrawSide(int player)
{
	ImGui::PushID(player);

	const int chara = PaletteOwner::CharaNumber(player);
	const int dummy = PlayerControl::GetDummySide();

	ImGui::Text("P%d  %s", player + 1, chara >= 0 ? Characters::Name(chara) : "?");

	if (player == dummy)
	{
		ImGui::SameLine();
		ImGui::TextDisabled("(dummy)");
	}

	PlayerControl::Input input = {};
	PlayerControl::ReadInput(player, input);

	DrawStick(MirrorLever(input.lever, IsFacingLeft(player)), Ui::Scaled(16.0f));
	ImGui::Spacing();
	DrawButtons(input.buttons, Ui::Scaled(18.0f));

	ImGui::PopID();
}

void PlayerControlWindow::DrawRoutingAndLag()
{
	ImGui::Spacing();
	ImGui::SeparatorText("My controls drive");

	const int home = PlayerControl::GetHomeSide();
	const int away = home == 0 ? 1 : 0;

	const PlayerControl::Mode forP1 = home == 0 ? PlayerControl::Mode_Mine : PlayerControl::Mode_Other;
	const PlayerControl::Mode forP2 = home == 0 ? PlayerControl::Mode_Other : PlayerControl::Mode_Mine;

	int mode = static_cast<int>(PlayerControl::GetMode());

	if (ImGui::RadioButton("P1", &mode, forP1))
		PlayerControl::SetMode(forP1);

	ImGui::SameLine();
	if (ImGui::RadioButton("P2", &mode, forP2))
		PlayerControl::SetMode(forP2);

	ImGui::SameLine();
	if (ImGui::RadioButton("Both", &mode, PlayerControl::Mode_Both))
		PlayerControl::SetMode(PlayerControl::Mode_Both);

	switch (mode)
	{
	case PlayerControl::Mode_Mine:
		ImGui::TextDisabled("Normal controls.");
		break;
	case PlayerControl::Mode_Other:
		ImGui::TextDisabled("Your controls play P%d. P%d stands still.", away + 1, home + 1);
		break;
	case PlayerControl::Mode_Both:
		ImGui::TextDisabled("Your controls drive both P1 and P2 at the same time.");
		break;
	default:
		break;
	}

	ImGui::Spacing();
	ImGui::SeparatorText("Input lag");

	const float last = InputLagMeter::GetLastMs();
	const float average = InputLagMeter::GetAverageMs();
	const int trusted = InputLagMeter::GetTrustedCount();

	if (last >= 0.0f)
		ImGui::Text("Input lag: %.1f ms", last);
	else
		ImGui::TextDisabled("Input lag: press a key or button to measure");

	if (ImGui::IsItemHovered())
	{
		ImGui::SetTooltip("Time from pressing a key or pad button to the game registering it.\n"
			"Display lag is not included.");
	}

	if (average >= 0.0f)
	{
		ImGui::Text("Average %.1f ms over %d (about %.1f frames at 60 Hz)",
			average, trusted, average / (1000.0f / 60.0f));
	}

	if (ImGui::SmallButton("Clear history##inputlag"))
		InputLagMeter::Reset();
}

void PlayerControlWindow::AfterDraw()
{
	PlayerControl::KeepAlive();
}

void PlayerControlWindow::OnClosed()
{
	PlayerControl::Release();
}
