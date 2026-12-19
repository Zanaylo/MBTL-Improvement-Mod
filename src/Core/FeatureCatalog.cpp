#include "Core/FeatureCatalog.h"

namespace {

const FeatureCatalog::Entry kEntries[FeatureCatalog::Id_COUNT] = {
	{ "Training", "Training", "Hitboxes, the frame meter, frame stepping, the dummy and save states." },
	{ "Palettes", "Palettes", "Custom palettes, the colour editor, EX slots and sharing palettes online." },
	{ "NetcodePatches", "Netcode patches", "Time sync, round trip smoothing and match connection speedups." },
	{ "NetplayWindow", "Netplay window", "Rollback stats, ping, mid-match spectating and room overview." },
	{ "Replays", "Replays", "Replay library, playback controls and automatic replay export." },
	{ "ModPacks", "Mod packs", "Folders and zips in MBTL-IM\\Packs and mods that replace game files." },
	{ "Stages", "Stages", "Imported and hidden stages, stage cards and camera controls." },
	{ "Music", "Music", "Custom music, soundpacks and per-stage / per-character rules." },
	{ "Graphics", "Graphics", "Output resolution, shaders, POTATO MODE, Direct3D 12 and frame pacing." },
};

const FeatureCatalog::Entry kUnknown = { "Unknown", "Unknown", "Not a module." };

bool InRange(int id)
{
	return id >= 0 && id < FeatureCatalog::Id_COUNT;
}

}

const FeatureCatalog::Entry& FeatureCatalog::Get(Id id)
{
	if (!InRange(id))
		return kUnknown;

	return kEntries[id];
}
