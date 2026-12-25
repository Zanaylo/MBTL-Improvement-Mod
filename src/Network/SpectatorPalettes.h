#pragma once

#include <cstddef>
#include <cstdint>

namespace SpectatorPalettes
{
	class AskRule
	{
	public:
		void Reset();
		void OnReceived(int side);
		bool TakeAsk(int framesInMatch);

	private:
		static constexpr int kSides = 2;

		bool m_received[kSides] = {};
		int m_asks = 0;
	};

	class AnswerSpacing
	{
	public:
		bool TakeAnswer(uint64_t spectator, uint32_t now);

	private:
		static constexpr size_t kRemembered = 8;

		struct Answer
		{
			uint64_t spectator;
			uint32_t at;
		};

		Answer m_answers[kRemembered] = {};
		size_t m_next = 0;
	};
}
