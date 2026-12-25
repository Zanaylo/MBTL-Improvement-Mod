#include "Network/SpectatorPalettes.h"

namespace {

constexpr int kFirstAskFrame = 60;
constexpr int kFramesBetweenAsks = 180;
constexpr int kMostAsks = 3;
constexpr uint32_t kAnswerSpacingMs = 2000;

}

void SpectatorPalettes::AskRule::Reset()
{
	*this = {};
}

void SpectatorPalettes::AskRule::OnReceived(int side)
{
	if (side >= 0 && side < kSides)
		m_received[side] = true;
}

bool SpectatorPalettes::AskRule::TakeAsk(int framesInMatch)
{
	if ((m_received[0] && m_received[1]) || m_asks >= kMostAsks ||
		framesInMatch < kFirstAskFrame + m_asks * kFramesBetweenAsks)
	{
		return false;
	}

	++m_asks;
	return true;
}

bool SpectatorPalettes::AnswerSpacing::TakeAnswer(uint64_t spectator, uint32_t now)
{
	if (spectator == 0)
		return false;

	for (Answer& answer : m_answers)
	{
		if (answer.spectator != spectator)
			continue;

		if (now - answer.at < kAnswerSpacingMs)
			return false;

		answer.at = now;
		return true;
	}

	m_answers[m_next] = { spectator, now };
	m_next = (m_next + 1) % kRemembered;
	return true;
}
