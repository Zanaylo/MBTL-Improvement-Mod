#pragma once

#include <cstdint>

namespace TrainingMenu
{
	constexpr int kNoValue = -1;
	constexpr int kMaxChoices = 16;
	constexpr int kMaxItems = 24;

	struct PageSpec
	{
		const char* title;
		const char* info;
	};

	struct ItemSpec
	{
		int id;
		const char* word;
		const char* info;
		const char* const* choices;
		int choiceCount;
		int value;
		bool action;
	};

	class IClient
	{
	public:
		virtual ~IClient() = default;

		virtual PageSpec Page() const = 0;
		virtual int ItemCount() const = 0;
		virtual ItemSpec Item(int index) const = 0;

		virtual void BeforeUpdate() = 0;
		virtual void AfterUpdate() = 0;
		virtual bool OnConfirm(int id) { return false; }
	};

	bool RegisterPage(IClient* client);
	bool Install(IClient* client);

	int GetValue(int id);
	bool SetValue(int id, int value);
	bool SetItemColour(int id, uint32_t colour);
	bool SetItemWord(int id, const char* word);
	bool Close(int actionId = 0);

	bool ShouldDrawHorizontalOverlay();
	void DrawHorizontalOverlay();

	bool IsActive();
	const char* StatusText();
}
