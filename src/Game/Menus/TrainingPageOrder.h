#pragma once

namespace TrainingPageOrder
{
	constexpr int kMaxPages = 16;
	constexpr int kTextSize = 64;

	struct Page
	{
		char key[kTextSize];
		char name[kTextSize];
	};

	void Remember(const Page* gamePages, int count);
	int Arrange(const Page* current, int count, int* order);

	int Copy(Page* out, int capacity);
	void Move(int from, int to);
	void Reset();
	bool TakeRequest();
}
