#pragma once

#include "Game/Menus/MenuItems.h"

#include <cstdint>

namespace TrainingMenu
{
	constexpr int kNoValue = MenuItems::kNoId;
	constexpr int kMaxItems = 24;
	constexpr int kMaxDelay = 99;

	struct PageSpec
	{
		const char* title = nullptr;
		const char* info = nullptr;
	};

	using ItemSpec = MenuItems::Spec;

	class IClient
	{
	public:
		virtual ~IClient() = default;

		virtual PageSpec Page() const { return {}; }
		virtual int ItemCount() const = 0;
		virtual ItemSpec Item(int index) const = 0;

		virtual void BeforeUpdate() = 0;
		virtual void AfterUpdate() = 0;
		virtual bool OnConfirm(int id) { return false; }

		virtual bool HasMarks(int id) const { return false; }
		virtual int Delay(int id) const { return 0; }
		virtual void SetDelay(int id, int frames) {}
		virtual bool IsChecked(int id) const { return false; }
		virtual bool ToggleCheck(int id) { return false; }
	};

	bool RegisterPage(IClient* client);
	bool Install(IClient* client);

	int GetValue(int id);
	bool SetValue(int id, int value);
	int GetChoiceId(int id);
	bool SetChoiceId(int id, int choiceId);
	bool SetItemColour(int id, uint32_t colour);
	bool SetItemWord(int id, const char* word);
	bool Close(int actionId = 0);

	bool ShouldDrawHorizontalOverlay();
	void DrawHorizontalOverlay();

	bool IsActive();
	const char* StatusText();
}
