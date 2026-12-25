#pragma once

#include <Windows.h>

#include <cstdint>

namespace Device11
{
	template <unsigned Size>
	class BitSet
	{
	public:
		void Set(unsigned index) { m_words[index / kWordBits] |= 1u << (index % kWordBits); }

		void SetRange(unsigned first, unsigned count)
		{
			for (unsigned index = first; index < first + count; ++index)
				Set(index);
		}

		void SetAll() { SetRange(0, Size); }

		template <typename Visit>
		void ForEach(Visit visit) const
		{
			for (unsigned word = 0; word < kWords; ++word)
			{
				unsigned long left = m_words[word];
				unsigned long bit = 0;

				while (_BitScanForward(&bit, left) != 0)
				{
					left &= left - 1;
					visit(word * kWordBits + bit);
				}
			}
		}

	private:
		static constexpr unsigned kWordBits = 32;
		static constexpr unsigned kWords = (Size + kWordBits - 1) / kWordBits;

		uint32_t m_words[kWords] = {};
	};
}
