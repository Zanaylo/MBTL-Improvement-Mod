#include "Stages/StageEffects.h"

#include "Core/logger.h"
#include "Game/Anchors.h"
#include "Game/GameOffsets.h"
#include "Hooks/HookManager.h"
#include "Hooks/ImageScanner.h"
#include "Stages/StageShaderText.h"

#include <windows.h>

#include <cstring>
#include <string>
#include <vector>

namespace {

namespace Model = GameOffsets::StageModel;

using Kind = StageShaderText::Kind;
using CreateEffect_t = HRESULT(WINAPI*)(void*, const void*, UINT, const void*, void*, DWORD, void*, void**, void**);
using DrawMesh_t = void(__fastcall*)(void*, void*, const uint8_t*);
using GetParameter_t = const char*(__stdcall*)(void*, const char*, const char*);
using SetValue_t = HRESULT(__stdcall*)(void*, const char*, const void*, UINT);

constexpr float kShipped = 1.0f;
constexpr const char* kNotCompiled = "The game has not compiled the stage shaders yet.";
constexpr const char* kNotHooked = "The shader compiler could not be hooked, so stages keep the game's colour.";
constexpr const char* kUnknownShader = "The game's stage shader changed in this version, so stages keep the game's colour.";
constexpr const char* kRefused = "The changed stage shader did not compile, so the game's shader is used.";

struct Constant
{
	void* effect;
	const char* handle;
};

CreateEffect_t oCreateEffect = nullptr;
DrawMesh_t oDrawMesh = nullptr;

std::vector<Constant> g_brightnessConstants;
std::vector<Constant> g_glowConstants;
size_t g_blendAt = 0;
bool g_drawHooked = false;
float g_brightness = kShipped;
float g_glow = kShipped;
float g_glowSent = kShipped;
unsigned long g_additiveDraws = 0;
const char* g_status = kNotCompiled;

template <typename T>
T Method(void* object, size_t index)
{
	return reinterpret_cast<T>((*static_cast<void***>(object))[index]);
}

void Send(const std::vector<Constant>& constants, float value)
{
	for (const Constant& constant : constants)
		Method<SetValue_t>(constant.effect, Model::kSetValue)(constant.effect, constant.handle, &value, sizeof(value));
}

void Remember(void* effect, Kind kind)
{
	const bool screen = kind == Kind::Screen;
	const char* const name = screen ? StageShaderText::kBrightness : StageShaderText::kGlow;
	const char* const handle = Method<GetParameter_t>(effect, Model::kGetParameterByName)(effect, nullptr, name);

	if (handle == nullptr)
	{
		LOG("StageEffects: the compiled shader does not carry %s", name);
		return;
	}

	(screen ? g_brightnessConstants : g_glowConstants).push_back({ effect, handle });

	if (screen)
		Send(g_brightnessConstants, g_brightness);

	g_status = "";
	LOG("StageEffects: the stage %s shader takes %s", screen ? "screen" : "model", name);
}

HRESULT WINAPI HookedCreateEffect(void* device, const void* source, UINT bytes, const void* defines, void* include,
	DWORD flags, void* pool, void** effect, void** errors)
{
	const auto original = [&](const void* text, UINT size)
	{
		return oCreateEffect(device, text, size, defines, include, flags, pool, effect, errors);
	};

	if (source == nullptr || bytes == 0 || effect == nullptr)
		return original(source, bytes);

	const std::string text(static_cast<const char*>(source), bytes);
	const Kind kind = StageShaderText::KindOf(text);

	if (kind == Kind::None)
		return original(source, bytes);

	std::string changed;

	if (!StageShaderText::Rewrite(text, changed))
	{
		g_status = kUnknownShader;
		LOG("StageEffects: %s", g_status);
		return original(source, bytes);
	}

	const HRESULT result = original(changed.data(), static_cast<UINT>(changed.size()));

	if (SUCCEEDED(result) && *effect != nullptr)
	{
		Remember(*effect, kind);
		return result;
	}

	g_status = kRefused;
	LOG("StageEffects: %s", g_status);
	return original(source, bytes);
}

void SendGlow(float glow)
{
	if (glow == g_glowSent)
		return;

	g_glowSent = glow;
	Send(g_glowConstants, glow);
}

void __fastcall HookedDrawMesh(void* self, void*, const uint8_t* mesh)
{
	int32_t blend = 0;
	std::memcpy(&blend, mesh + g_blendAt, sizeof(blend));

	const bool additive = blend == Model::kAdditive;

	if (additive && ++g_additiveDraws == 1)
		LOG("StageEffects: the first additive model is drawn");

	SendGlow(additive ? g_glow : kShipped);
	oDrawMesh(self, nullptr, mesh);
}

size_t BlendFieldOf(const uint8_t* function)
{
	const size_t length = ImageScanner::FunctionLength(function);

	if (!ImageScanner::Contains(function, length, Model::kPlainBlend, sizeof(Model::kPlainBlend)))
		return 0;

	size_t found = 0;

	for (size_t i = 0; i + Model::kIsAdditiveAt + sizeof(Model::kIsAdditive) <= length; ++i)
	{
		const uint8_t* const at = function + i;

		if (at[0] != Model::kLoadBlend || (at[1] & Model::kShortDispMask) != Model::kShortDisp ||
			(at[1] & Model::kOperandMask) == Model::kStackOperand ||
			std::memcmp(at + Model::kIsAdditiveAt, Model::kIsAdditive, sizeof(Model::kIsAdditive)) != 0)
		{
			continue;
		}

		if (found != 0)
			return 0;

		found = at[Model::kBlendDispAt];
	}

	return found;
}

uint8_t* ResolveDrawMesh()
{
	const uint8_t* const multiply = ImageScanner::ImportSlot(Model::kEffectLibrary, Model::kMultiply);

	if (multiply == nullptr)
		return nullptr;

	std::vector<uint8_t*> draws;

	for (uint8_t* function : ImageScanner::FunctionsReferencing({ const_cast<uint8_t*>(multiply) }))
	{
		if (BlendFieldOf(function) != 0 && ImageScanner::ReturnsWith(function, Model::kDrawStackBytes))
			draws.push_back(function);
	}

	if (draws.size() == 1)
		return draws.front();

	LOG("StageEffects: the model draw has %u candidate(s), expected exactly one", static_cast<unsigned>(draws.size()));
	return nullptr;
}

}

void StageEffects::Install()
{
	if (!HookManager::CreateApiHook(Model::kEffectLibraryWide, Model::kCompileEffect,
		reinterpret_cast<void*>(&HookedCreateEffect), reinterpret_cast<void**>(&oCreateEffect)))
	{
		g_status = kNotHooked;
		LOG("StageEffects: %s", g_status);
		return;
	}

	uint8_t* const draw = ResolveDrawMesh();
	Anchors::Record("Stage model draw", reinterpret_cast<uintptr_t>(draw), "stage glow");

	g_blendAt = draw != nullptr ? BlendFieldOf(draw) : 0;
	g_drawHooked = draw != nullptr && HookManager::CreateHook(draw, reinterpret_cast<void*>(&HookedDrawMesh),
		reinterpret_cast<void**>(&oDrawMesh), "stage model draw");

	LOG("StageEffects: brightness is armed, glow is %s", g_drawHooked ? "armed" : "not available in this game version");
}

bool StageEffects::IsAvailable()
{
	return !g_brightnessConstants.empty();
}

bool StageEffects::GlowAvailable()
{
	return g_drawHooked;
}

const char* StageEffects::StatusText()
{
	return g_status;
}

void StageEffects::SetBrightness(float brightness)
{
	if (brightness == g_brightness)
		return;

	g_brightness = brightness;
	Send(g_brightnessConstants, brightness);
}

void StageEffects::SetGlow(float glow)
{
	g_glow = glow;
}

unsigned long StageEffects::AdditiveDraws()
{
	return g_additiveDraws;
}
