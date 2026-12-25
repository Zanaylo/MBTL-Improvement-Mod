#include "Network/RoomDataThunk.h"

namespace {

void* g_original = nullptr;
RoomDataThunk::ShouldDropFn g_shouldDrop = nullptr;

// The game's compiler gave this function a private convention: two arguments in ecx and edx, three on the stack that
// the caller removes, and an int result. As __fastcall the stack drifts 12 bytes and opening a room crashes.
__declspec(naked) void Parse()
{
	__asm
	{
		push ecx
		push edx
		push ecx
		call g_shouldDrop
		add esp, 4
		pop edx
		pop ecx
		test al, al
		jnz refuse
		jmp g_original
	refuse:
		or eax, -1
		ret
	}
}

}

void RoomDataThunk::Bind(ShouldDropFn shouldDrop)
{
	g_shouldDrop = shouldDrop;
}

void** RoomDataThunk::OriginalSlot()
{
	return &g_original;
}

void* RoomDataThunk::Entry()
{
	return reinterpret_cast<void*>(&Parse);
}
