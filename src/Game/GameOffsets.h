#pragma once

#include <cstddef>
#include <cstdint>

namespace GameOffsets
{
	namespace Files
	{
		inline constexpr const char* kReaderOpenAnchor = "./grpdat/Title/title00.pat";
		inline constexpr uint16_t kReaderOpenStackBytes = 0x10;

		inline constexpr size_t kMaxReaderFromMemoryLength = 0x200;
		inline constexpr uint8_t kReaderTypeOffset = 0x1C;
		inline constexpr uint32_t kReaderTypeMemory = 2;
		inline constexpr uint16_t kReaderFromMemoryStackBytes = 0x08;

		inline constexpr uint8_t kStoreDword = 0xC7;
		inline constexpr uint8_t kCall = 0xE8;
		inline constexpr size_t kCallLength = 5;
		inline constexpr size_t kLoadCallWindow = 0x30;
		inline constexpr int kLeastLoadCallers = 50;

		inline constexpr uintptr_t kReaderData = 0x30;
		inline constexpr uintptr_t kReaderSize = 0x28;
		inline constexpr size_t kReaderBytes = 0x70;
		inline constexpr uint32_t kReaderTypeClosed = 5;
		inline constexpr int kOpenDecrypt = 1;
		inline constexpr int kOpenShare = 1;
		inline constexpr int kOpenFlags = 0;

		inline constexpr int kLeastCtorCallers = 100;

		inline constexpr const char* kTextureExtensionAnchor = ".png";
		inline constexpr const char* kTextureExtensionCheck = ".tga";
		inline constexpr const char* kKernelLibrary = "KERNEL32.dll";
		inline constexpr const char* kFileAttributesImport = "GetFileAttributesA";
	}

	namespace Battle
	{
		inline constexpr const char* kStepAnchor = "BattleProc Create";
		inline constexpr size_t kCallLength = 5;
		inline constexpr size_t kUpdateWindow = 0x30;
		inline constexpr int kLeastUpdateVotes = 3;
		inline constexpr int kSimFlag = 0;
		inline constexpr int kFirstFlag = 1;

		inline constexpr const char* kTrainingNative = "IsTrainingBattle";
		inline constexpr uintptr_t kFrameCounter = 0x34;
		inline constexpr uintptr_t kNotPlayMode = 0x40;
		inline constexpr uintptr_t kPlayerSide = 0xC0;
		inline constexpr uintptr_t kMode = 0xC8;
		inline constexpr uintptr_t kSubMode = 0xCC;
		inline constexpr int kModeSingle = 0;
		inline constexpr int kModeTraining = 3;
		inline constexpr int kSubModeTraining = 1;

		inline constexpr uint8_t kLoadEcxGlobal[] = { 0x8B, 0x0D };
		inline constexpr uint8_t kTestEcx[] = { 0x85, 0xC9 };
		inline constexpr size_t kNullTestAt = 6;
		inline constexpr size_t kNullTestLength = 8;
		inline constexpr int kLeastSessionTicks = 2;

		inline constexpr const char* kPauseAnchor = "PLAYER %d PAUSE";
		inline constexpr uint8_t kCompareGlobal[] = { 0x83, 0x3D };
		inline constexpr size_t kCompareValueAt = 6;
		inline constexpr uint8_t kStoreGlobal[] = { 0xC7, 0x05 };
		inline constexpr size_t kStoreGlobalLength = 10;
		inline constexpr size_t kStoreValueAt = 6;
		inline constexpr size_t kGlobalAt = 2;
		inline constexpr uint32_t kPauseRequested = 1;
		inline constexpr uintptr_t kPauseState = 0x00;
		inline constexpr uintptr_t kPauseRequest = 0x04;

		inline constexpr const char* kSetStopTimeAllNative = "SetStopTimeAll";
		inline constexpr uint8_t kLoadEcxImm = 0xB9;
		inline constexpr uint8_t kCallRel = 0xE8;
		inline constexpr uint16_t kStopTimeStackBytes = 0x04;
		inline constexpr uintptr_t kStopQueueBegin = 0x04;
		inline constexpr uintptr_t kStopQueueEnd = 0x08;
		inline constexpr uintptr_t kStopQueueCapacity = 0x0C;
		inline constexpr uintptr_t kStopMessageSize = 0x14;
		inline constexpr uintptr_t kStopMessageTargetId = 0x04;
		inline constexpr uintptr_t kStopMessageFrames = 0x0C;
		inline constexpr uint16_t kStopTargetAllCharacters = 0xFFFE;
	}

	namespace Objects
	{
		inline constexpr const char* kActivePlayerNative = "IsActivePlayer";
		inline constexpr size_t kStrideSearchWindow = 16;
		inline constexpr size_t kIndexerLength = 33;
		inline constexpr size_t kIndexedArrays = 2;
		inline constexpr uint8_t kImul = 0x69;
		inline constexpr uint8_t kAddEax = 0x05;
		inline constexpr uint8_t kAddGroup = 0x81;
		inline constexpr uint8_t kStoreByte = 0xC6;
		inline constexpr uint8_t kLoadEcxGlobal[] = { 0x8B, 0x0D };
		inline constexpr size_t kLoadEcxGlobalLength = 6;
		inline constexpr uint8_t kCountUp[] = { 0xFF, 0x05 };
		inline constexpr int kCharaSlots = 14;

		inline constexpr uintptr_t kActive = 0x864;
		inline constexpr uint8_t kEffectSpawnStore[] = { 0x64, 0x08, 0x00, 0x00, 0x01 };
		inline constexpr size_t kEffectListWindow = 0x20;
		inline constexpr int kMostEffects = 2000;
		inline constexpr uintptr_t kEffectPointers = 0x04;

		inline constexpr uintptr_t kPositionX = 0x64;
		inline constexpr uintptr_t kPositionY = 0x68;
		inline constexpr uintptr_t kOffsetX = 0x70;
		inline constexpr uintptr_t kOffsetY = 0x74;
		inline constexpr uintptr_t kExistFlags = 0x84;
		inline constexpr uintptr_t kFacing = 0x6EC;
		inline constexpr uintptr_t kFrame = 0x6FC;

		inline constexpr uint32_t kNoPush = 0x100;
		inline constexpr uint32_t kNoHurt = 0x200;
		inline constexpr uint32_t kNoAttack = 0x400;

		inline constexpr uintptr_t kFullInvulnLevel = 0x2A5;
		inline constexpr uintptr_t kFullInvulnGate = 0x2A7;
		inline constexpr uint8_t kFullInvulnLeast = 3;
		inline constexpr uintptr_t kDeathFlag = 0x2A4;
		inline constexpr uint8_t kDead = 1;
		inline constexpr uintptr_t kDeathRecord = 0x5D4;
		inline constexpr uintptr_t kRecordTime = 0x0C;
		inline constexpr uintptr_t kStrikeTimerHard = 0x2BA;
		inline constexpr uintptr_t kThrowTimerHard = 0x2BB;
		inline constexpr uintptr_t kLinkedObject = 0x4A4;
		inline constexpr uintptr_t kFrameRecord = 0xAC;
		inline constexpr uintptr_t kFrameInvuln = 0x0D;
		inline constexpr uint8_t kInvulnStrike = 3;
		inline constexpr uint8_t kInvulnThrow = 4;
		inline constexpr uint8_t kInvulnBoth = 5;

		inline constexpr uintptr_t kFrameAttackData = 0xB0;
		inline constexpr uintptr_t kFrameNormalCount = 0xB6;
		inline constexpr uintptr_t kFrameAttackCount = 0xB7;
		inline constexpr uintptr_t kFrameNormalBoxes = 0xC0;
		inline constexpr uintptr_t kFrameAttackBoxes = 0xC4;

		inline constexpr int kPushBox = 0;
		inline constexpr int kLastHurtBox = 8;
		inline constexpr int kFirstEtcBox = 9;
		inline constexpr int kLastEtcNumber = 16;
		inline constexpr int kClashBox = 11;
	}

	namespace Palette
	{
		inline constexpr uintptr_t kCharaOwner = 0x708;
		inline constexpr uintptr_t kOwnerFromLink = 0x518;
		inline constexpr uintptr_t kOwnerColour = 0x08;
		inline constexpr uintptr_t kOwnerEffectColours = 0x118;
		inline constexpr uintptr_t kOwnerShared = 0x51C;
		inline constexpr uintptr_t kOwnerHasRecipe = 0x524;
		inline constexpr uintptr_t kOwnerRecipe = 0x528;
		inline constexpr uintptr_t kOwnerChara = 0x548;
		inline constexpr uintptr_t kOwnerPaletteChara = 0x54C;
		inline constexpr uintptr_t kOwnerTexture = 0x558;
		inline constexpr uintptr_t kSharedTexture = 0x15050;
		inline constexpr uintptr_t kTextureInterface = 0x0C;
		inline constexpr int kMostCharas = 64;

		inline constexpr int kSubPalettes = 4;
		inline constexpr int kColours = 256;
		inline constexpr size_t kPageBytes = 1024;
		inline constexpr unsigned kTextureWidth = 256;
		inline constexpr unsigned kTextureRows = 8;

		inline constexpr size_t kFileHeader = 16;
		inline constexpr int kStockLimit = 42;
	}

	namespace SaveData
	{
		inline constexpr const wchar_t* kIncrementAnchor = L"!\"AchievementCountIncrement_Base type OutOfRange.\"";
		inline constexpr const wchar_t* kSetAnchor = L"!\"SetAchievementCount_Base type OutOfRange.\"";
		inline constexpr uint16_t kIncrementStackBytes = 0x08;
		inline constexpr uint16_t kSetStackBytes = 0x0C;

		inline constexpr uint8_t kTypeLowerCheck[] = { 0x83, 0x7D, 0x08, 0x00, 0x7C };
		inline constexpr size_t kTypeUpperCheckAt = 6;
		inline constexpr uint8_t kTypeUpperCheck[] = { 0x83, 0x7D, 0x08 };
		inline constexpr uint8_t kJumpLess = 0x7C;
		inline constexpr int kSharedType = -1;
	}

	namespace Asserts
	{
		inline constexpr const char* kRuntimeLibrary = "api-ms-win-crt-runtime-l1-1-0.dll";
		inline constexpr const char* kAssertImport = "_wassert";

		inline constexpr uint8_t kCallSlot[] = { 0xFF, 0x15 };
		inline constexpr size_t kCallLength = 6;
		inline constexpr uint8_t kCleanup[] = { 0x83, 0xC4, 0x0C };
		inline constexpr uint8_t kPushImm = 0x68;
		inline constexpr size_t kPushLength = 5;
		inline constexpr uint8_t kPushByte = 0x6A;
		inline constexpr size_t kPushByteLength = 2;
		inline constexpr uint32_t kLongestLine = 0xFFFF;
		inline constexpr size_t kLongestBlock = kPushLength * 3 + kCallLength + sizeof(kCleanup);

		inline constexpr uint8_t kCompareRegister = 0x83;
		inline constexpr uint8_t kCompareModRmMask = 0xF8;
		inline constexpr uint8_t kCompareModRm = 0xF8;
		inline constexpr size_t kCheckLength = 5;
		inline constexpr size_t kBoundAt = 2;
		inline constexpr size_t kJumpAt = 3;
		inline constexpr size_t kJumpDistanceAt = 4;
		inline constexpr uint8_t kJumpBelow = 0x72;
		inline constexpr uint8_t kJumpLess = 0x7C;

		inline constexpr uint8_t kFill = 0xCC;
		inline constexpr size_t kEntryWindow = 0x60;

		struct CharacterCheck
		{
			const wchar_t* file;
			const wchar_t* expression;
		};

		inline constexpr const wchar_t* kSaveDataFile = L"\\savedatacs.cpp";
		inline constexpr const wchar_t* kBattleStatusFile = L"\\networkbattleplayerstatusdata.cpp";

		inline constexpr CharacterCheck kCharacterChecks[] = {
			{ kSaveDataFile, L"CharID < SAVEDATACS_CHARACTER_NUM" },
			{ kSaveDataFile, L"CharID < SAVEDATACS_CHARACTER_NUM+1" },
			{ kBattleStatusFile, L"chara_no < MAX_NETWORK_BATTLE_CHARA_NUM" },
			{ kBattleStatusFile, L"src_chara_no < MAX_NETWORK_BATTLE_CHARA_NUM" },
			{ kBattleStatusFile, L"dst_chara_no < MAX_NETWORK_BATTLE_CHARA_NUM" },
		};

		inline constexpr const wchar_t* kUnlockedColourCheck = L"ColorID < SAVEDATACS_COLOR_NUM";
		inline constexpr uint16_t kColourGetterStackBytes = 0x08;
	}

	namespace Scenes
	{
		inline constexpr const char* kReturnTitleAnchor = "ReturnTitle";

		inline constexpr uint8_t kStoreGlobal[] = { 0xC7, 0x05 };
		inline constexpr size_t kStoreLength = 10;
		inline constexpr size_t kStoreAddressAt = 2;
		inline constexpr size_t kStoreValueAt = 6;
		inline constexpr size_t kTitleStores = 4;
		inline constexpr uint8_t kJump = 0xE9;
		inline constexpr size_t kJumpLength = 5;

		inline constexpr size_t kEnteringWindow = 0x40;
		inline constexpr int kLeastEnteringVotes = 32;
		inline constexpr int kEnteringMajority = 4;

		inline constexpr uint8_t kJumpTable[] = { 0xFF, 0x24 };
		inline constexpr size_t kJumpTableAddressAt = 3;
		inline constexpr size_t kJumpTableLength = 7;
		inline constexpr size_t kLeastSceneCases = 40;
		inline constexpr size_t kMostSceneCases = 300;

		inline constexpr uintptr_t kSceneId = 0x08;

		inline constexpr uint8_t kCountdownCompare[] = { 0x83, 0xF8, 0x1E };
		inline constexpr uint8_t kLoadEax = 0xA1;
		inline constexpr uint8_t kIncrementEax = 0x40;
		inline constexpr uint8_t kStoreEax = 0xA3;
		inline constexpr size_t kCountdownLength = 11;
		inline constexpr size_t kCountdownIncrementAt = 5;
		inline constexpr size_t kCountdownStoreAt = 6;
		inline constexpr int kLeastCountdownVotes = 3;
		inline constexpr int kCountdownMajority = 2;
	}

	namespace Draw
	{
		inline constexpr uint8_t kCallSlot = 0xFF;
		inline constexpr uint8_t kCallSlotDigit = 2;
		inline constexpr size_t kTypeCallLength = 3;
		inline constexpr size_t kTypeCompareWindow = 12;
		inline constexpr uint8_t kCompareEax[] = { 0x83, 0xF8 };
		inline constexpr uint8_t kCompareByte = 0x80;
		inline constexpr uint8_t kCompareDigit = 7;
		inline constexpr size_t kActiveTestLength = 7;
		inline constexpr uint8_t kActiveDisplacement[] = { 0x64, 0x08, 0x00, 0x00 };
		inline constexpr size_t kTypeSlot = 2;
		inline constexpr int kCharacterType = 1;
		inline constexpr int kEffectType = 2;

		inline constexpr uintptr_t kObjectFlags = 0x7C;
		inline constexpr uintptr_t kObjectTeam = 0x4EC;
		inline constexpr uint32_t kCutInPortraitMask = 0x00C00000;

		inline constexpr const char* kBlackoutAnchor = "spfinish_00";
		inline constexpr uint8_t kNoRenderBlackOutTest[] = { 0xF7, 0xC2, 0x00, 0x00, 0x20, 0x00 };
		inline constexpr size_t kBlackoutAlphaWindow = 24;
		inline constexpr uint8_t kBlackoutLoadEax = 0xA1;
		inline constexpr uint8_t kBlackoutImul[] = { 0x6B, 0xC8 };
		inline constexpr size_t kBlackoutGlobals = 5;
		inline constexpr size_t kBlackoutFadeSlots = 3;
		inline constexpr uintptr_t kBlackoutEntryDone = 0x0C;
		inline constexpr uintptr_t kBlackoutEntryTeam = 0x14;
	}

	namespace Bloom
	{
		inline constexpr const char* kBrightnessName = "g_Blightness";
		inline constexpr size_t kCallLength = 5;
		inline constexpr uint16_t kPassStackBytes = 0;
		inline constexpr uint8_t kPushImmediate = 0x68;
		inline constexpr size_t kPushLength = 5;
		inline constexpr uint8_t kLoadScalar[] = { 0xF3, 0x0F, 0x10, 0x05 };
		inline constexpr size_t kMultiplyScalarAt = 8;
		inline constexpr uint8_t kMultiplyScalar[] = { 0xF3, 0x0F, 0x59, 0x05 };
		inline constexpr size_t kScalarReadLength = 12;
		inline constexpr size_t kAlphaWindow = 0x320;
		inline constexpr int kFullPercent = 100;
		inline constexpr int kMostPercent = 200;
		inline constexpr float kMostBrightness = 2.0f;
		inline constexpr float kMostAlpha = 1.0f;
	}

	namespace Light
	{
		inline constexpr const char* kColourImage = "stage_color.img";
		inline constexpr const char* kSpecularImage = "stage_specular.img";
		inline constexpr const char* kBokashiImage = "stage_bokashi_alpha.img";

		inline constexpr uint8_t kPushImmediate = 0x68;
		inline constexpr size_t kPushLength = 5;
		inline constexpr uint8_t kCall = 0xE8;
		inline constexpr uint8_t kLea = 0x8D;
		inline constexpr uint8_t kLeaEaxDisp32Mask = 0xC7;
		inline constexpr uint8_t kLeaEaxDisp32 = 0x80;
		inline constexpr uint8_t kLeaEcx = 0x88;
		inline constexpr size_t kLeaLength = 6;
		inline constexpr int kRegisterShift = 3;
		inline constexpr uint8_t kRegisterMask = 7;
		inline constexpr int kRegisters = 8;
		inline constexpr uint8_t kMov = 0x8B;
		inline constexpr uint8_t kMovEcxFirst = 0xC8;
		inline constexpr uint8_t kMovEcxLast = 0xCF;

		inline constexpr uint8_t kPushByte = 0x6A;
		inline constexpr uint8_t kBankStride = 0x20;
		inline constexpr size_t kVectorPushes = 12;
		inline constexpr size_t kCtorPushAt = 5;
		inline constexpr size_t kCountPushAt = 10;
		inline constexpr uint8_t kSetVtable[] = { 0xC7, 0x41, 0x04 };
		inline constexpr uintptr_t kImageOffset = 4;
		inline constexpr size_t kReaderSlot = 1;

		inline constexpr int kColourChannels = 3;
		inline constexpr int kFullPercent = 100;
		inline constexpr int kWhite = 255;
		inline constexpr int kNone = 0;
	}

	namespace Cockpit
	{
		inline constexpr const char* kViewNative = "Cockpit_SetView";
		inline constexpr uint8_t kLoadEcxGlobal[] = { 0x8B, 0x0D };
		inline constexpr uint8_t kHideStore[] = { 0xC7, 0x41 };
		inline constexpr size_t kHideOffsetAt = 2;
		inline constexpr size_t kHideValueAt = 3;
		inline constexpr size_t kHideStoreLength = 7;
		inline constexpr uint32_t kViewShown = 0;
		inline constexpr uint32_t kViewHidden = 1;
	}

	namespace Roster
	{
		inline constexpr const char* kTableAnchor = "./System/BtlCharaTbl.txt";
		inline constexpr const char* kNetworkNative = "GetMvNetworkInfo";
		inline constexpr uint8_t kLoadEcx = 0xB9;
		inline constexpr size_t kThisWindow = 0x20;
		inline constexpr uint8_t kCompareByteGlobal[] = { 0x80, 0x3D };
		inline constexpr size_t kCompareLength = 7;

		inline constexpr uintptr_t kRecordsBegin = 0x04;
		inline constexpr uintptr_t kRecordsEnd = 0x08;
		inline constexpr uintptr_t kRecordBytes = 0xC0;
		inline constexpr uintptr_t kAlive = 0x68;
		inline constexpr uintptr_t kUnselect = 0x6C;
		inline constexpr int kMostCharas = 64;

		inline constexpr uintptr_t kGridColumns = 0x338;
		inline constexpr uintptr_t kGridRows = 0x33C;
		inline constexpr uintptr_t kGridBegin = 0x340;
		inline constexpr uintptr_t kGridRowBytes = 0x0C;
		inline constexpr int kMostGridSide = 16;
		inline constexpr int32_t kEmptyCell = -1;
	}

	namespace Colours
	{
		inline constexpr int kCharas = 28;
		inline constexpr int kMostCharas = 64;
		inline constexpr int kSlots = 0x30;
		inline constexpr int kPickerSlots = 42;
		inline constexpr int kStockSlots = 25;
		inline constexpr int kTableFirst = 0x0A;
		inline constexpr uint8_t kNarrowRange = static_cast<uint8_t>(kStockSlots - 1 - kTableFirst);
		inline constexpr uint8_t kWideRange = static_cast<uint8_t>(kPickerSlots - 1 - kTableFirst);
		inline constexpr uint8_t kGranted = 1;

		inline constexpr uint8_t kCompareEax[] = { 0x83, 0xF8 };
		inline constexpr size_t kRangeAt = 2;
		inline constexpr size_t kJumpAt = 3;
		inline constexpr size_t kCompareLength = 4;
		inline constexpr uint8_t kJumpAbove = 0x77;
		inline constexpr uint8_t kLoadAddress = 0x8D;
		inline constexpr size_t kLoadAddressLength = 3;

		inline constexpr uint8_t kLoadByte = 0x8A;
		inline constexpr uint8_t kModRmMask = 0xC0;
		inline constexpr uint8_t kDisplaced = 0x80;
		inline constexpr uint8_t kRegisterMask = 0x07;
		inline constexpr uint8_t kScaledIndex = 0x04;
		inline constexpr size_t kLoadByteLength = 3;
		inline constexpr uint8_t kCompareEaxImmediate = 0x3D;
		inline constexpr size_t kCompareImmediateLength = 5;
	}

	namespace ColourSelect
	{
		inline constexpr const char* kNameAnchor = "Customize Color %2d";

		inline constexpr const char* kListRow = "6B C3 70 03 C1 83 7C 87 0C 00";
		inline constexpr const char* kLoadWindows = "8B 3D ? ? ? ? 33 F6";
		inline constexpr const char* kCancelTest = "F7 42 08 00 00 00 40";
		inline constexpr const char* kConfirmResult = "B8 FF 00 00 00";
		inline constexpr const char* kLoadChara = "8B 93 ? ? ? ? 56 E8";
		inline constexpr const char* kLoadColour = "8B 83 ? ? ? ? 8B B3";
		inline constexpr const char* kLoadScreen = "8B 15 ? ? ? ? 2B CF C1 E1 03";
		inline constexpr const char* kLoadPreviews = "A1 ? ? ? ? 69 CF 24 0C 00 00";
		inline constexpr const char* kLoadNameIndex = "8B 04 85 ? ? ? ? 85 C0";
		inline constexpr const char* kAddNameTable = "C1 E0 08 05";
		inline constexpr uint16_t kTextStack = 0x1C;

		inline constexpr int kSides = 2;
		inline constexpr int kListCapacity = 64;
		inline constexpr uintptr_t kSideStride = 0x40;
		inline constexpr uintptr_t kSideColour = 0x04;

		inline constexpr uintptr_t kScreenSideStride = 0x38;
		inline constexpr uintptr_t kScreenSecondRow = 0xB8;

		inline constexpr int kConfirmed = 0xFF;
		inline constexpr int kCancelled = -1;
		inline constexpr uint8_t kLeverLeft = 4;
		inline constexpr uint8_t kLeverRight = 6;

		inline constexpr uintptr_t kWindowStride = 0x1C0;
		inline constexpr uintptr_t kWindowChara = 0x04;
		inline constexpr uintptr_t kWindowColour = 0x08;
		inline constexpr uintptr_t kWindowIndex = 0xE8;
		inline constexpr uintptr_t kWindowCount = 0xEC;
		inline constexpr int kNameText = 2;

		inline constexpr uintptr_t kPreviewStride = 0xC24;
		inline constexpr uintptr_t kPreviewReady = 0x1C;
		inline constexpr uintptr_t kPreviewOwner = 0x5C;
		inline constexpr uintptr_t kPreviewMemberStride = 0x5AC;

		inline constexpr uintptr_t kNameCharaStride = 0x900;
		inline constexpr uintptr_t kNameStride = 0x30;
		inline constexpr uintptr_t kNameSwatch = 0x04;
		inline constexpr int kSwatches = 3;
	}

	namespace Netplay
	{
		inline constexpr uintptr_t kPlayerType = 0x04;
		inline constexpr uintptr_t kPlayerNumber = 0x08;
		inline constexpr int32_t kPlayerLocal = 0;
		inline constexpr int32_t kPlayerRemote = 1;
		inline constexpr int32_t kFirstNumber = 1;
		inline constexpr int32_t kSides = 2;

		inline constexpr const char* kSteamLibrary = "steam_api.dll";
		inline constexpr int kMostAttempts = 20;
		inline constexpr int kSendReliable = 8;
		inline constexpr int kResultOk = 1;
		inline constexpr size_t kIdentityBytes = 136;
		inline constexpr int32_t kIdentitySteamId = 16;
		inline constexpr int32_t kIdentitySteamIdBytes = 8;
		inline constexpr uintptr_t kMessageData = 0x00;
		inline constexpr uintptr_t kMessageSize = 0x04;
		inline constexpr uintptr_t kMessageIdentityOffsets[] = { 0x10, 0x0C };
	}

	namespace NetplayCode
	{
		inline constexpr const char* kSaveState =
			"55 8B EC 8B 45 0C 85 C0 74 ?? C7 00 00 00 10 00 B8 00 00 10 00 EB ?? 8B 00 50 FF 15 ?? ?? ?? ?? "
			"8B 4D 08 83 C4 04 89 01 85 C0 75 ?? 32 C0 5D C3 51 50 6A 01 E8 ?? ?? ?? ?? 8B 45 10 FF 05 ?? ?? ?? ?? "
			"C7 00 00 00 00 00";
		inline constexpr size_t kSaveSerializeCallAt = 0x34;
		inline constexpr size_t kSaveCounterAt = 0x3E;

		inline constexpr const char* kLoadState =
			"8B 35 ?? ?? ?? ?? 2B 73 10 80 3D ?? ?? ?? ?? 00 57 89 75 F4 0F 84 ?? ?? ?? ?? 80 3D ?? ?? ?? ?? 00 "
			"0F 85 ?? ?? ?? ?? 51 FF 73 08 6A 01 E8 ?? ?? ?? ?? B9 ?? ?? ?? ?? 89 35 ?? ?? ?? ?? E8";
		inline constexpr size_t kLoadFrameAt = 0x02;
		inline constexpr size_t kLoadSimFrameAt = 0x39;

		inline constexpr const char* kEndSoundRollback =
			"B9 ?? ?? ?? ?? C7 05 ?? ?? ?? ?? 00 00 00 00 E8 ?? ?? ?? ?? B9 ?? ?? ?? ?? E8 ?? ?? ?? ?? B0 01 C3";
		inline constexpr size_t kEndSoundRollbackAt = 0x07;

		inline constexpr const char* kStartSession =
			"55 8B EC 83 EC 0C 53 56 8B F1 57 8B 06 85 C0 0F 84 ?? ?? ?? ?? 80 78 04 00 74 ?? C7 46 04 30 00 00 00";

		inline constexpr const char* kDeletePlayerBackend = "68 90 BA 04 00 56 E8 ?? ?? ?? ?? 83 C4 08";
		inline constexpr const char* kDeleteSpectatorBackend = "68 D4 34 00 00 56 E8 ?? ?? ?? ?? 83 C4 08";
		inline constexpr size_t kDeleteCallAt = 0x06;

		inline constexpr uint16_t kCtorStackBytes = 0x14;
	}

	namespace NetcodeSites
	{
		inline constexpr const char* kPacingSpread =
			"B8 F0 00 00 00 33 D2 F7 F1 89 0D ?? ?? ?? ?? B9 01 00 00 00 3B CE A3 ?? ?? ?? ?? 8B 44 24";
		inline constexpr const char* kPacingRearm =
			"B8 F0 00 00 00 33 D2 F7 F1 89 0D ?? ?? ?? ?? B9 01 00 00 00 3B CE A3 ?? ?? ?? ?? 5E 1B C9";
		inline constexpr size_t kPacingSpreadAt = 0x01;
		inline constexpr size_t kPacingSpreadPendingAt = 0x0B;
		inline constexpr size_t kPacingSpreadSpacingAt = 0x17;

		inline constexpr const char* kPacingNextCheck = "05 F0 00 00 00 89 0D ?? ?? ?? ?? 89 87 6C BA 04 00";
		inline constexpr size_t kPacingNextCheckAt = 0x01;

		inline constexpr const char* kPacingAverages = "F3 0F 10 15 ?? ?? ?? ?? 05 70 16 00 00 89 44 24 10";
		inline constexpr size_t kPacingAveragesAt = 0x04;

		inline constexpr const char* kPacingTail = "83 3D ?? ?? ?? ?? 01 76 0E 33 C9 E8 ?? ?? ?? ?? B0 01 E9";
		inline constexpr size_t kPacingTailLevelAt = 0x02;
		inline constexpr size_t kPacingTailBranchAt = 0x07;

		inline constexpr const char* kPacingRoundTrip = "8B 86 70 0A 00 00 8B C8 C1 E1 04 2B C8 B8 D3 4D 62 10";

		inline constexpr const char* kPacingGate =
			"83 3D ?? ?? ?? ?? 01 75 ?? 80 3D ?? ?? ?? ?? 00 74 ?? A1 ?? ?? ?? ?? 85 C0 74 ?? 8B 0D";
		inline constexpr size_t kPacingGateActiveAt = 0x0B;

		inline constexpr uint32_t kPacingInterval = 240;
		inline constexpr float kPacingAverageDivisor = 40.0f;
		inline constexpr uint8_t kJumpIfBelowOrEqual = 0x76;
		inline constexpr uint8_t kJumpAlways = 0xEB;

		inline constexpr const char* kSyncRetry = "B8 F4 01 00 00 B9 D0 07 00 00";
		inline constexpr size_t kSyncRetryAt = 0x06;
		inline constexpr uint32_t kSyncRetryMs = 2000;

		inline constexpr const char* kProfileChunk =
			"B8 00 04 00 00 C7 05 ?? ?? ?? ?? 00 00 00 00 66 A3 ?? ?? ?? ?? C7 05";
		inline constexpr size_t kProfileChunkAt = 0x01;
		inline constexpr uint32_t kProfileChunkBytes = 0x400;
		inline constexpr uint32_t kProfilePacketBytes = 0x1400;

		inline constexpr const char* kMatchProfileWait =
			"C7 05 ?? ?? ?? ?? 08 00 00 00 C7 05 ?? ?? ?? ?? 58 02 00 00";
		inline constexpr const char* kMatchConnectWait =
			"C7 05 ?? ?? ?? ?? 0A 00 00 00 C7 05 ?? ?? ?? ?? 58 02 00 00";
		inline constexpr const char* kRoomProfileWait =
			"C7 05 ?? ?? ?? ?? 08 00 00 00 C7 05 ?? ?? ?? ?? B0 04 00 00";
		inline constexpr size_t kWaitAt = 0x10;
		inline constexpr uint32_t kMatchWaitFrames = 600;
		inline constexpr uint32_t kRoomWaitFrames = 1200;

		inline constexpr const char* kProbeInterval = "B8 0A 00 00 00 66 A3 ?? ?? ?? ?? C2 04 00";
		inline constexpr size_t kProbeIntervalAt = 0x07;
		inline constexpr uint16_t kProbeIntervalTicks = 10;

		inline constexpr size_t kSaveAllocationAt = 0x1A;
		inline constexpr const char* kFreeState =
			"55 8B EC FF 75 08 FF 15 ?? ?? ?? ?? 83 C4 04 FF 05 ?? ?? ?? ?? 5D C3";
		inline constexpr size_t kFreeStateCallAt = 0x06;
		inline constexpr uint16_t kIndirectCall = 0x15FF;
		inline constexpr size_t kIndirectCallOperandAt = 0x02;
		inline constexpr size_t kSaveStateBytes = 0x100000;

		inline constexpr const char* kProtocolLog =
			"55 8B EC 81 EC 08 04 00 00 A1 ?? ?? ?? ?? 33 C5 89 45 FC 8B 45 08 FF 70 2C 8D 85 F8 FB FF FF 68";
		inline constexpr const char* kUdpLog =
			"55 8B EC 81 EC 08 04 00 00 A1 ?? ?? ?? ?? 33 C5 89 45 FC 68 ?? ?? ?? ?? 8D 85 F8 FB FF FF 68 00 04 00 00 "
			"50 FF 15 ?? ?? ?? ?? 8D 85 F8 FB FF FF 83 C4 0C";

		inline constexpr const char* kDefaultDelay = "C7 05 ?? ?? ?? ?? 02 32 32 32";
		inline constexpr size_t kDefaultDelayAt = 0x02;

		inline constexpr const char* kGgpoReceive =
			"68 00 10 00 00 6A 00 50 8B 77 04 E8 ?? ?? ?? ?? 56 FF 37 8D 85 ?? ?? ?? ?? 50 E8";
		inline constexpr size_t kGgpoReceiveCopyAt = 0x1A;
		inline constexpr size_t kGgpoPacketBytes = 0x1000;
		inline constexpr size_t kGgpoPacketTypeAt = 0x04;
		inline constexpr uint8_t kGgpoSyncRequestPacket = 1;
		inline constexpr uint8_t kGgpoSyncReplyPacket = 2;
		inline constexpr uint8_t kGgpoInputPacket = 3;
		inline constexpr size_t kGgpoInputStartFrameAt = 0x25;
		inline constexpr size_t kGgpoInputBitCountAt = 0x31;
		inline constexpr size_t kGgpoInputSizeAt = 0x33;
		inline constexpr size_t kGgpoMostInputBytes = 32;
		inline constexpr size_t kGgpoInputBitsAt = 0x34;
		inline constexpr const char* kPacketSend = "6A 01 6A 09 56 8B 01 52 8D 95 64 DF FF FF 52 FF 10";
		inline constexpr size_t kPacketSendIdentityBelowFrame = 0x209C;
		inline constexpr int kGgpoChannel = 1;
		inline constexpr int kSendReliableNoNagle = 9;
		inline constexpr int kSendUnreliableNoNagle = 1;

		inline constexpr const char* kMatchReceive = "8D 47 14 FF B7 14 14 00 00 FF 36 50 E8";
		inline constexpr size_t kMatchReceiveCopyAt = 0x0C;

		inline constexpr size_t kMatchStageAt = 0x02;
		inline constexpr const char* kReplaySaveMenu = "83 EC 28 56 8B 35 ?? ?? ?? ?? 57 89 75 F4 8B 7E 34 47";
		inline constexpr size_t kReplaySaveMenuAt = 0x06;
		inline constexpr uintptr_t kReplaySaveMenuState = 0x30;
	}

	namespace Standby
	{
		inline constexpr const char* kAbort =
			"55 8B EC 51 8B 45 08 B9 0C 00 00 00 A3 ?? ?? ?? ?? A1 ?? ?? ?? ?? 85 C0 C7 05";
		inline constexpr size_t kAbortExitReasonAt = 0x12;
		inline constexpr const char* kRestart =
			"55 8B EC 8B 0D ?? ?? ?? ?? 53 56 57 83 F9 08 0F 84 ?? ?? ?? ?? 8A 55 08 0F B6 DA 83 F3 01 83 C3 06";
		inline constexpr size_t kRestartStateAt = 0x05;
		inline constexpr const char* kPollStop =
			"53 32 DB 38 1D ?? ?? ?? ?? 74 3E B9 ?? ?? ?? ?? E8 ?? ?? ?? ?? 84 C0 75 30 B9";
		inline constexpr size_t kPollFlagAt = 0x05;
		inline constexpr size_t kPollMatchmakerAt = 0x0C;
		inline constexpr const char* kOfflineCheck =
			"80 3D ?? ?? ?? ?? 01 0F 84 ?? ?? ?? ?? 80 3D ?? ?? ?? ?? 01 0F 84 ?? ?? ?? ?? A1 ?? ?? ?? ?? D1 E8 A8 01 74 0C "
			"C7 46 08 08 00 00 00";
		inline constexpr size_t kOfflineFlagsAt[] = { 0x02, 0x0F };

		inline constexpr uintptr_t kPromptFromState = 0x04;
		inline constexpr uintptr_t kErrorCategory = 0x28;
		inline constexpr uintptr_t kStopStep = 0x2C;
		inline constexpr int32_t kMatchmakerStopped = 4;
		inline constexpr int32_t kStopFinished = 2;
	}

	namespace Ggpo
	{
		inline constexpr const char* kBackendTypeName = ".?AVPeer2PeerBackend@@";
		inline constexpr const char* kSpectatorTypeName = ".?AVSpectatorBackend@@";
		inline constexpr uintptr_t kTypeDescriptorFromName = 8;
		inline constexpr uintptr_t kLocatorTypeDescriptor = 12;
		inline constexpr uintptr_t kLocatorSignature = 0;
		inline constexpr uintptr_t kLocatorOffset = 4;
		inline constexpr uintptr_t kVTableFromLocator = 4;
		inline constexpr size_t kAddPlayerSlot = 2;
		inline constexpr uint16_t kAddPlayerStackBytes = 0x0C;
		inline constexpr size_t kSpectatorPollSlot = 1;
		inline constexpr size_t kSpectatorSyncInputSlot = 4;

		inline constexpr uintptr_t kSyncPlayers = 0x59C;
		inline constexpr uintptr_t kSyncInputSize = 0x5A0;
		inline constexpr uintptr_t kLastConfirmedFrame = 0x5A8;
		inline constexpr uintptr_t kInputQueues = 0x5B4;
		inline constexpr uintptr_t kLocalConnectStatus = 0xBC4;
		inline constexpr size_t kInputQueueStride = 0x1654;
		inline constexpr int kQueueSlots = 128;
		inline constexpr uintptr_t kQueueInputs = 0x28;
		inline constexpr size_t kQueueInputStride = 0x2C;
		inline constexpr uintptr_t kInputBits = 0x08;

		inline constexpr uintptr_t kPlayerEndpoints = 0xBD8;
		inline constexpr uintptr_t kSpectatorEndpoints = 0xBDC;
		inline constexpr uintptr_t kSpectatorCount = 0x4BA5C;
		inline constexpr uintptr_t kSynchronizing = 0x4BA64;
		inline constexpr uintptr_t kPlayerCount = 0x4BA68;
		inline constexpr uintptr_t kSpectatorCursor = 0x4BA70;
		inline constexpr uintptr_t kDisconnectTimeout = 0x4BA74;
		inline constexpr uintptr_t kSyncTimeout = 0x4BA7C;

		inline constexpr size_t kEndpointBytes = 0x2574;
		inline constexpr uintptr_t kEndpointUdp = 0x004;
		inline constexpr uintptr_t kEndpointSteamLow = 0x018;
		inline constexpr uintptr_t kEndpointSteamHigh = 0x01C;
		inline constexpr uintptr_t kEndpointQueue = 0x02C;
		inline constexpr uintptr_t kEndpointRoundTrip = 0xA70;
		inline constexpr uintptr_t kEndpointKbpsSent = 0xA7C;
		inline constexpr uintptr_t kEndpointState = 0xA98;
		inline constexpr uintptr_t kEndpointLocalBehind = 0xAA8;
		inline constexpr uintptr_t kEndpointRemoteBehind = 0xAAC;
		inline constexpr uintptr_t kEndpointPendingOutput = 0x15B8;
		inline constexpr uintptr_t kEndpointLastReceived = 0x15BC;
		inline constexpr uintptr_t kEndpointSyncTimeout = 0x164C;

		inline constexpr uintptr_t kSpectatorOnEvent = 0x28;
		inline constexpr uintptr_t kSpectatorHostEndpoint = 0x450;
		inline constexpr uintptr_t kSpectatorSynchronizing = 0x29C4;
		inline constexpr uintptr_t kSpectatorNextFrame = 0x29D0;
		inline constexpr uintptr_t kSpectatorInputs = 0x29D4;
		inline constexpr int kSpectatorInputSlots = 64;
		inline constexpr size_t kSpectatorInputBytes = 0x2C;

		inline constexpr uint32_t kSteamIdIndividualHigh = 0x01100001;
		inline constexpr int kMostPlayers = 4;
		inline constexpr int kMostSpectators = 32;
		inline constexpr uint16_t kLocalPort = 0xE4A;

		inline constexpr uint32_t kStateSyncing = 0;
		inline constexpr uint32_t kStateSynchronized = 1;
		inline constexpr uint32_t kStateRunning = 2;
		inline constexpr uint32_t kStateDisconnected = 3;
		inline constexpr int kEventSynchronized = 1002;
		inline constexpr int kEventRunning = 1003;
		inline constexpr int kEventDisconnected = 1004;
		inline constexpr int kNotReady = 4;
	}

	namespace SearchChibi
	{
		inline constexpr const char* kRowDraw =
			"53 8B DC 83 EC 08 83 E4 F8 83 C4 04 55 8B 6B 04 89 6C 24 04 8B EC 6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 "
			"50 53 81 EC A8 03 00 00 A1 ?? ?? ?? ?? 33 C5 89 45 EC 56 57 50 8D 45 F4 64 A3 00 00 00 00 89 8D 78 FC FF FF "
			"83 7B 08 00 8B 73 0C 0F 8C C0 02 00 00 85 F6 0F 84 B8 02 00 00 8B 46 58 0F 57 C0";
		inline constexpr const char* kPanelDraw =
			"55 8B EC 83 EC 08 F3 0F 2C 91 30 83 00 00 53 56 8B 71 08 8D 59 14 57 8B 79 04 81 C6 A0 00 00 00";

		inline constexpr uintptr_t kFirstShown = 0x18;
		inline constexpr uintptr_t kRowChibis = 0x84CC;
		inline constexpr size_t kRowStride = 0x41800;

		inline constexpr uintptr_t kEntrySteamId = 0x28;
		inline constexpr uintptr_t kEntryFirstMember = 0x58;

		inline constexpr uintptr_t kPanelChibi = 0x14;
		inline constexpr uintptr_t kPanelSteamIdBeforeLook = 0x28;
	}

	namespace MirrorColour
	{
		inline constexpr const char* kRule =
			"55 8B EC 51 8B 55 08 E8 ?? ?? ?? ?? 84 C0 74 69 A1 ?? ?? ?? ?? 3B 05 ?? ?? ?? ?? 75 5C";
		inline constexpr size_t kFirstRecipeAt = 0x11;
		inline constexpr size_t kSecondRecipeAt = 0x17;
		inline constexpr uint8_t kNothingReplaced[] = { 0x32, 0xC0, 0xC3 };
	}

	namespace TitleMouse
	{
		inline constexpr const char* kRead = "38 05 ?? ?? ?? ?? BE 01 00 00 00 0F 44 D0 8B 42 08 8B 4A 0C 0F AF C9";
		inline constexpr size_t kNullSelectAt = 0x0B;
		inline constexpr uint8_t kKeepState[] = { 0x0F, 0x1F, 0x00 };
	}

	namespace ChibiHolder
	{
		inline constexpr uintptr_t kPicked = 0x04;
		inline constexpr uintptr_t kAvatars = 0x28;
		inline constexpr size_t kAvatarStride = 0x416C;
		inline constexpr uintptr_t kAvatarChara = 0x04;
		inline constexpr uintptr_t kAvatarPalette = 0x08;
		inline constexpr uintptr_t kAvatarColour = 0x40F8;
	}

	namespace DotFace
	{
		inline constexpr const char* kRowDraw =
			"55 8B EC 51 8B 15 ?? ?? ?? ?? 53 56 8B 75 08 8B D9 8B C6 C1 E0 04 2B C6 57 8D 3C 85 60 00 00 00";
		inline constexpr uintptr_t kRowFaces = 0x34;
		inline constexpr uintptr_t kRowSteamIdFromLook = 0x3C;

		inline constexpr size_t kStride = 0x4564;
		inline constexpr uintptr_t kPalette = 0x40E8;
		inline constexpr uintptr_t kLoaded = 0x453C;
		inline constexpr uintptr_t kPicked = 0x4540;
		inline constexpr uintptr_t kColour = 0x4548;
	}

	namespace MenuChibi
	{
		inline constexpr const char* kConstructed = "B9 ?? ?? ?? ?? C7 45 FC 00 00 00 00 E8 ?? ?? ?? ??";
		inline constexpr const char* kNetworkConstructed =
			"B9 ?? ?? ?? ?? C7 45 FC 00 00 00 00 E8 ?? ?? ?? ?? C7 05 ?? ?? ?? ?? ?? ?? ?? ?? "
			"C7 05 ?? ?? ?? ?? 00 00 00 00 C7 05 ?? ?? ?? ?? FF FF FF FF";
		inline constexpr size_t kWidgetAt = 0x01;
		inline constexpr size_t kConstructorAt = 0x0D;
		inline constexpr uintptr_t kHolder = 0x9C;
	}

	namespace MatchingChibi
	{
		inline constexpr const char* kDraw =
			"56 51 B9 ?? ?? ?? ?? E8 ?? ?? ?? ?? 8D 46 01 B9 ?? ?? ?? ?? 50 68 ?? ?? ?? ?? E8";
		inline constexpr size_t kDrawDialogAt = 0x03;
		inline constexpr size_t kDrawInfoAt = 0x16;

		inline constexpr int32_t kFirstShownState = 1;
		inline constexpr int32_t kLastShownState = 3;

		inline constexpr uintptr_t kChibis = 0xA58;
		inline constexpr size_t kChibiStride = 0x8300;
		inline constexpr uintptr_t kCardSteamId = 0x300;
		inline constexpr size_t kCardStride = 0x4E0;
		inline constexpr uintptr_t kLocalSide = 0x50;
	}

	namespace RoomChibi
	{
		inline constexpr const char* kLoop =
			"BF ?? ?? ?? ?? 8D 5E 08 0F 1F 40 00 0F 1F 84 00 00 00 00 00 0F B7 C6 69 C0 C8 01 00 00 "
			"83 B8 ?? ?? ?? ?? FF";
		inline constexpr size_t kLoopEntriesAt = 0x01;
		inline constexpr size_t kLoopMembersAt = 0x1F;

		inline constexpr size_t kEntryStride = 0x83E0;
		inline constexpr uintptr_t kEntryActive = 0x08;
		inline constexpr uintptr_t kEntryHolder = 0x20;

		inline constexpr uintptr_t kMemberSteamId = 0x10;
		inline constexpr uintptr_t kLocalSlotBefore = 0x06;
		inline constexpr int32_t kNoMember = -1;
	}

	namespace RoomData
	{
		// Verified against MBTL.exe PE stamp 0x6B0E6993 (mbtl_decomp FUN_004e2c40 / FUN_006593b0): both read a
		// room's RoomData* lobby-data blobs into fixed 0x3F4-byte stack buffers with no length cap.
		inline constexpr uintptr_t kFnRoomDataExternal = 0x0E2C40;
		inline constexpr uintptr_t kFnRoomDataExternalInvite = 0x2593B0;
		inline constexpr size_t kRoomDataBufferBytes = 0x3F4;
		inline constexpr const char* kKeyRoomDataSize = "RoomDataSize0";
		inline constexpr const char* kKeyRoomData = "RoomData0";
		inline constexpr const char* kKeyRoomDataOther = "RoomDataOther0";
		inline constexpr uint8_t kParsePrologue[] =
			{ 0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8, 0x81, 0xEC, 0x6C, 0x08, 0x00, 0x00 };
		inline constexpr uint8_t kInvitePrologue[] =
			{ 0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8, 0x81, 0xEC, 0x74, 0x05, 0x00, 0x00 };
	}

	namespace MatchPicks
	{
		inline constexpr uint32_t kVerifiedStamp = 0x6B0E6993;
		inline constexpr uintptr_t kLocal = 0x17A8114;
		inline constexpr uintptr_t kRemote = 0x17A8154;
		inline constexpr size_t kPickBytes = 0x20;
	}

	namespace RoomWatch
	{
		// Verified against MBTL.exe PE stamp 0x6B0E6993 (mbtl_decomp).
		inline constexpr const char* kFrameWaitSkipRead =
			"83 3D ?? ?? ?? ?? 00 0F 85 9A 01 00 00 83 3D ?? ?? ?? ?? 00 75 12";
		inline constexpr size_t kFrameWaitSkipReadAt = 0x02;
		inline constexpr const char* kFrameWaitSkipClear =
			"83 3D ?? ?? ?? ?? 00 C7 05 ?? ?? ?? ?? 00 00 00 00 74 3B 8B 0D ?? ?? ?? ?? 8B C1 8B 15";
		inline constexpr size_t kFrameWaitSkipClearAt = 0x09;

		inline constexpr uintptr_t kSceneId = 0x6657B0;
		inline constexpr int32_t kSceneBattle = 1;
		inline constexpr int32_t kSceneWinDemo = 12;
		inline constexpr int32_t kSceneBattleStart = 0x0F;
		inline constexpr int32_t kSceneNetwork = 0x31;

		inline constexpr uintptr_t kRoomExtraMenu = 0xD4D828;
		inline constexpr uintptr_t kRoomExtraMenuState = 0x1C;
		inline constexpr uintptr_t kRoomExtraMenuClosing = 0x20;
		inline constexpr uintptr_t kRoomExtraMenuHidden = 0x52B8C4;
		inline constexpr uintptr_t kRoomExtraMenuLabels = 0x875CD0;
		inline constexpr uintptr_t kFnRoomExtraMenuDraw = 0x345B60;
		inline constexpr uintptr_t kFnRoomExtraMenuClose = 0x3458C0;
		inline constexpr uintptr_t kFnRoomExtraMenuFirstItem = 0x3478F0;
		inline constexpr uintptr_t kFnTextDraw = 0x0AEE10;

		inline constexpr uintptr_t kRoomTaskState = 0xD46E24;
		inline constexpr int32_t kRoomTaskPostMatchBarrier1 = 0x0D;
		inline constexpr int32_t kRoomTaskPostMatchBarrier2 = 0x0E;
		inline constexpr int32_t kRoomTaskPostMatchCleanup = 0x0F;
		inline constexpr int32_t kRoomTaskPostMatchBarrier3 = 0x10;
		inline constexpr int32_t kRoomTaskIdle = 0x11;
		inline constexpr int32_t kRoomTaskWaitingForMatch = 0x12;
		inline constexpr int32_t kRoomTaskCharSelect = 0x13;
		inline constexpr int32_t kRoomTaskBattleStarting = 0x14;
		inline constexpr int32_t kRoomTaskBarrier = 0x15;
		inline constexpr int32_t kRoomTaskBattle = 0x16;
		inline constexpr int32_t kRoomTaskLeavingBattle = 0x17;
		inline constexpr int32_t kRoomTaskReloadScreen = 0x18;

		inline constexpr uintptr_t kFnRoomPostBattleReset = 0x1A95E0;
		inline constexpr uintptr_t kFnRoomEnterIdle = 0x268160;
		inline constexpr uintptr_t kFnRoomSpectatorPrepare = 0x267DE0;
		inline constexpr uintptr_t kFnRoomRulesToBattle = 0x265F30;
		inline constexpr uintptr_t kFnRoomMatchStarting = 0x267D10;
		inline constexpr uintptr_t kFnLobbyMatchList = 0x0CCEE0;
		inline constexpr uintptr_t kSearchLobbyCountA = 0x6EA658;
		inline constexpr uintptr_t kSearchLobbyCountB = 0x6EA65C;
		inline constexpr uintptr_t kSearchNodeListHead = 0x6EA660;

		inline constexpr uintptr_t kRoomSeatReady = 0x18F60E8;
		inline constexpr uintptr_t kRoomOrder = 0x18F613A;
		inline constexpr uintptr_t kRoomLocalMember = 0xD4718A;
		inline constexpr uintptr_t kRoomOwner = 0xD47FD4;
		inline constexpr uint16_t kRoomNoOwner = 0xFFFF;
		inline constexpr uintptr_t kRoomQuestion = 0xD47FD8;
		inline constexpr int32_t kRoomQuestionNone = 0;
		inline constexpr uintptr_t kRoomCloseReason = 0xD46E38;
		inline constexpr uintptr_t kNetworkCloseReason = 0x80B760;
		inline constexpr int32_t kNetworkCloseReasonSpectatorLeft = 0x0F;
		inline constexpr uintptr_t kRoomMemberSlotBase = 0xD47190;
		inline constexpr uintptr_t kRoomMemberBarrierBase = 0xD47194;
		inline constexpr uintptr_t kRoomMemberTakesPartBase = 0xD47198;
		inline constexpr int kRoomMembers = 8;
		inline constexpr uintptr_t kRoomMemberVerBase = 0xD471AA;
		inline constexpr uintptr_t kRoomMemberNetIdxBase = 0xD471AC;
		inline constexpr size_t kRoomMemberStride = 0x1C8;
		inline constexpr uintptr_t kRoomNetTable = 0x89D648;
		inline constexpr size_t kRoomNetStride = 0x118;
		inline constexpr uintptr_t kRoomNetVerOffset = 0x02;
		inline constexpr uintptr_t kRoomNetSteamIdOffset = 0x08;

		inline constexpr uintptr_t kPlayerInfo = 0x17A8930;
		inline constexpr size_t kPlayerInfoStride = 0x4140;
		inline constexpr uintptr_t kPlayerInfoAbsent = 0x0C;
		inline constexpr uintptr_t kPlayerInfoHasId = 0x40E8;
		inline constexpr uintptr_t kPlayerInfoSteamId = 0x40F0;

		inline constexpr uintptr_t kMatchKind = 0x17A7734;
		inline constexpr int32_t kMatchKindRoom = 2;
		inline constexpr uintptr_t kOnlineMatchFlag = 0x17A7C7D;
		inline constexpr uintptr_t kExternalInputFlag = 0x17A7C7C;
		inline constexpr uintptr_t kExternalInputExtra = 0x17A7C80;
		inline constexpr uintptr_t kNetplayPadSlot = 0x80B758;
		inline constexpr uintptr_t kNetplayPadSlotA = 0x68DBD4;
		inline constexpr uintptr_t kNetplayPadSlotB = 0x68DBD8;
		inline constexpr uintptr_t kNetplayPadOwnerA = 0x68DBDC;
		inline constexpr uintptr_t kNetplayPadOwnerB = 0x68DBE0;

		inline constexpr uintptr_t kMatchLocalSide = 0x17A7BB0;
		inline constexpr uintptr_t kMatchRemoteSide = 0x17A7BB4;
		inline constexpr int32_t kMatchSpectatorSide = -1;
		inline constexpr uintptr_t kMatchSideFlag = 0x62FD70;
		inline constexpr uintptr_t kMatchViewSide = 0x62E448;
		inline constexpr int32_t kMatchViewSpectator = 2;

		inline constexpr uintptr_t kMatchSeedCounter = 0x18F60F4;
		inline constexpr uintptr_t kMatchSeedA = 0x17A7C70;
		inline constexpr uintptr_t kMatchSeedB = 0x17A7C74;
		inline constexpr uintptr_t kMatchSeedC = 0x17A7C78;
		inline constexpr uintptr_t kRoomMatchPicks = 0x17A5B78;
		inline constexpr size_t kRoomMatchPicksBytes = 0xC0;
		inline constexpr size_t kRoomPickStride = 0x60;
		inline constexpr size_t kRoomPickChara = 0x04;
		inline constexpr size_t kRoomPickColour = 0x08;
		inline constexpr int32_t kRoomPickCharaLimit = 0x40;
		inline constexpr int32_t kRoomPickColourLimit = 100;
		inline constexpr uintptr_t kRoomRulesBytes = 0x668E08;
		inline constexpr size_t kRoomRulesSize = 10;
		inline constexpr uintptr_t kRoomRematchFlag = 0xD46E50;
		inline constexpr uintptr_t kRoomRematchStage = 0x18F61A4;
		inline constexpr uintptr_t kRoomRematchBgm = 0x18F61A8;
		inline constexpr uintptr_t kBgPendingNumber = 0x6FC04C;
		inline constexpr uintptr_t kBattleBgm = 0x324B320;

		inline constexpr uintptr_t kNetworkCommand = 0x18FE6F4;
		inline constexpr int32_t kNetworkCommandRoomBattle = 7;
		inline constexpr uintptr_t kNetworkCommandSkipVersus = 0x18FE6FC;
		inline constexpr uintptr_t kNetworkExitStage = 0x17A76FC;
		inline constexpr int32_t kNetworkExitStageDispatch = 3;
		inline constexpr uintptr_t kNetworkExitResult = 0x17A7700;
		// 7 also frees the room screen's textures, and the VS screen still draws the rank icon: joining mid-match crashed at
		// 0x3130EF. The room's own matches leave with 1.
		inline constexpr int32_t kNetworkExitResultRoom = 1;
		inline constexpr uintptr_t kNetworkRoomScreenLight = 0x18F61DC;
	}

	namespace Display
	{
		// Verified against MBTL.exe PE stamp 0x6B0E6993 (FUN_004be730 / FUN_0084f320).
		inline constexpr uintptr_t kFrameWaitPassCallback = 0x6EA614;
		inline constexpr uintptr_t kFrameWaitHasQpc = 0x87FA68;
		inline constexpr uintptr_t kFrameWaitFrozenNow = 0x87FA78;
		inline constexpr uintptr_t kFrameWaitStart = 0x87FA88;

		inline constexpr uintptr_t kSitePassCallback = 0x0BE8A0;
		inline constexpr uintptr_t kSiteHasQpc = 0x0BE8AB;
		inline constexpr uintptr_t kSiteFrozenNow = 0x0BE8B4;
		inline constexpr uintptr_t kSiteLoopStartRead = 0x0BE8DF;
		inline constexpr uintptr_t kSiteStartWrite = 0x0BEA42;

		inline constexpr uintptr_t kSleepImport = 0x498018;
		inline constexpr uintptr_t kSitePostPresentSleepCall = 0x44FC65;
		inline constexpr uintptr_t kSitePostPresentSleepReturn = 0x44FC6B;
	}

	namespace CgFree
	{
		// Verified against MBTL.exe PE stamp 0x6B0E6993 (FUN_0048b680 / FUN_0048b6e0).
		inline constexpr uintptr_t kFreeImport = 0x49838C;
		inline constexpr uintptr_t kFnCgFreeBuffers = 0x08B680;
		inline constexpr uintptr_t kFnCgFreeResources = 0x08B6E0;
		inline constexpr uintptr_t kSiteCgFreeBuffersImport = 0x08B685;
		inline constexpr uintptr_t kSiteCgFreeResourcesImport = 0x08B70F;

		inline constexpr int kSlotCount = 3000;
		inline constexpr size_t kLoadedFlagOffset = 0x3700;
		inline constexpr size_t kSizeArrayOffset = 0x3704;
		inline constexpr size_t kBufferArrayOffset = 0x65E4;
		inline constexpr size_t kResourceArrayOffset = 0x94C4;
		inline constexpr size_t kResourceStride = 0x10;
		inline constexpr size_t kResourcePtrAOffset = 0x04;
		inline constexpr size_t kResourcePtrBOffset = 0x08;
	}

	namespace Render
	{
		inline constexpr int kSceneWidth = 1280;
		inline constexpr int kSceneHeight = 720;

		inline constexpr const char* kStageDrawAnchor = "TinyFXAA";
		inline constexpr const char* kStageSpecularAnchor = "TecBgSpeculer";
		inline constexpr uint8_t kGlobalCompare[] = { 0x83, 0x3D };
		inline constexpr size_t kGlobalCompareLength = 7;
		inline constexpr int kGateCompares = 3;
		inline constexpr size_t kGateWindow = 0x80;
		inline constexpr uint8_t kSkipBranch[] = { 0x84, 0xC0, 0x0F, 0x84 };
		inline constexpr size_t kSkipTestLength = 2;
		inline constexpr size_t kSkipBranchLength = 6;
		inline constexpr size_t kSkipOpcodeLength = 2;
		inline constexpr uint8_t kSkipAlways[] = { 0x90, 0xE9 };

		inline constexpr uint8_t kCompareByteGlobal[] = { 0x80, 0x3D };
		inline constexpr size_t kCompareByteLength = 7;

		inline constexpr uint8_t kCallMemory = 0xFF;
		inline constexpr uint8_t kCallDisp32First = 0x90;
		inline constexpr uint8_t kCallDisp32Last = 0x97;
		inline constexpr uint8_t kStretchRectSlot[] = { 0x88, 0x00, 0x00, 0x00 };
		inline constexpr size_t kStretchRectLength = 6;
		inline constexpr uint8_t kPushGlobal[] = { 0xFF, 0x35 };
		inline constexpr size_t kPushWindow = 0x20;

		inline constexpr uint8_t kLoadSamples[] = { 0x8B, 0x9E };
		inline constexpr size_t kLoadSamplesLength = 6;
		inline constexpr uint8_t kTestSamples[] = { 0x85, 0xDB, 0x74 };
		inline constexpr size_t kTestSamplesWindow = 8;
		inline constexpr uint8_t kStoreSamples[] = { 0x89, 0x1D };
		inline constexpr size_t kStoreSamplesLength = 6;
		inline constexpr uintptr_t kSurfaceFields = 0x20;
		inline constexpr uint8_t kNoSamples[] = { 0x33, 0xDB, 0x90, 0x90, 0x90, 0x90 };
	}

	namespace Input
	{
		inline constexpr const char* kStickNative = "GetStickHold";
		inline constexpr uint8_t kLoadLeverByte[] = { 0x0F, 0xB6 };
		inline constexpr uint8_t kLoadLeverModRmMask = 0xC7;
		inline constexpr uint8_t kLoadLeverModRm = 0x86;
		inline constexpr size_t kLoadLeverOffsetAt = 3;
		inline constexpr size_t kLoadLeverLength = 7;
		inline constexpr int kLeverShift = 24;
		inline constexpr uint32_t kButtonMask = 0x00FFFFFF;
		inline constexpr const char* kXInputLibrary = "xinput1_3.dll";
		inline constexpr int kXInputGetStateOrdinal = 2;

		inline constexpr const char* kReadKeyboardDevice = "68 ?? ?? ?? ?? 68 00 01 00 00 53 FF 50 24";
		inline constexpr size_t kReadKeyboardArrayAt = 1;
		inline constexpr uint8_t kKeyReleased = 0x20;
	}

	namespace Dummy
	{
		inline constexpr uint8_t kStoreCharaInput[] = { 0x89, 0x86 };
		inline constexpr size_t kCallSearchBack = 20;
		inline constexpr uint8_t kLoadPadSlot[] = { 0x8B, 0x04, 0xB5 };
		inline constexpr uint8_t kLoadEaxGlobal = 0xA1;
		inline constexpr uint8_t kCompareModePlay[] = { 0x83, 0xF8, 0x02 };
		inline constexpr uint8_t kSlotSpanImul[] = { 0x69, 0xCF, 0x33, 0x33, 0x00, 0x00 };
		inline constexpr uint8_t kCompareEnemyStatus[] = { 0x83, 0xF8, 0x05 };

		inline constexpr int32_t kPadSlotNone = -1;
		inline constexpr uint32_t kEnemyStatusController = 4;

		inline constexpr uintptr_t kRecorderMode = 0x00;
		inline constexpr uintptr_t kRecorderStarted = 0x04;
		inline constexpr uintptr_t kRecorderSlot = 0x08;
		inline constexpr uintptr_t kRecorderCursor = 0x0C;
		inline constexpr uintptr_t kRecorderLength = 0x10;
		inline constexpr uintptr_t kRecorderCapacity = 0x14;
		inline constexpr uintptr_t kRecorderRunning = 0x18;
		inline constexpr uintptr_t kRecorderLoop = 0x1C;
		inline constexpr uintptr_t kRecorderLimit = 0x24;
		inline constexpr uintptr_t kRecorderLiveInput = 0x28;
		inline constexpr uintptr_t kRecorderOverran = 0x2C;
		inline constexpr uintptr_t kRecorderTake = 0x30;
		inline constexpr uintptr_t kRecorderContainerPtr = 0x34;

		inline constexpr uint32_t kRecorderModeIdle = 0;
		inline constexpr uint32_t kRecorderModeRecord = 1;
		inline constexpr uint32_t kRecorderModePlayback = 2;

		inline constexpr int kRecorderSlotCount = 5;
		inline constexpr uintptr_t kRecorderTakeTable = 0x28;
		inline constexpr uintptr_t kRecorderTakeStride = 0x60;
		inline constexpr uintptr_t kRecorderTakeStart = 0x58;
		inline constexpr uintptr_t kRecorderTakeLength = 0x5C;
		inline constexpr uintptr_t kRecorderDataBase = 0x3E8;
		inline constexpr uint32_t kRecorderDataSize = 0x10000;
		inline constexpr uint32_t kRecorderSlotSpan = 0x3330;
		inline constexpr int kRecorderSlotFrames = static_cast<int>(kRecorderSlotSpan / 4);
	}

	namespace String
	{
		inline constexpr uintptr_t kCapacity = 0x14;
		inline constexpr uint32_t kInlineCapacity = 15;
	}

	namespace RapidBeat
	{
		inline constexpr const char* kTypeNative = "GetRapidBeatType";
		inline constexpr const char* kTableSuffix = "_CommandTable";
		inline constexpr const char* kStoreCommandList = "89 ? F8 08 00 00";
		inline constexpr const char* kReadType = "8B 49 14 83 F9 03";
		inline constexpr const char* kLoadCurrentEnd = "8B 0D ? ? ? ? 83 C1 F8";
		inline constexpr size_t kLoadCurrentEndAt = 2;
		inline constexpr const char* kRestoreType = "0F B6 47 04 88 46 10 8B 47 05 0F C8 89 46 14";

		inline constexpr uintptr_t kType = 0x14;
		inline constexpr uintptr_t kCommandList = 0x8F8;
		inline constexpr uintptr_t kCurrentStride = 0x08;

		inline constexpr uintptr_t kListReady = 0x10;
		inline constexpr uintptr_t kListTable = 0x14;
		inline constexpr uintptr_t kListEntries = 0x2C;
		inline constexpr uintptr_t kListProgress = 0x38;
		inline constexpr int kListProgressWords = 3;
		inline constexpr uintptr_t kEntryStride = 0xD4;
		inline constexpr uintptr_t kEntryProgress = 0xD0;
	}

	namespace Reversal
	{
		inline constexpr const char* kRollMove =
			"51 B9 ?? ?? ?? ?? E8 ?? ?? ?? ?? 8B 5C 85 ?? A1 ?? ?? ?? ?? 89 3D ?? ?? ?? ?? 83 E8 03";
		inline constexpr size_t kRollStateAt = 2;
		inline constexpr size_t kRollCallAt = 6;
		inline constexpr size_t kRollPlaybackAt = 16;
		inline constexpr size_t kRollPendingAt = 22;
		inline constexpr const char* kLoadMoves =
			"A1 ?? ?? ?? ?? 83 E8 01 0F 85 ?? ?? ?? ?? A1 ?? ?? ?? ?? 33 C9 85 C0";
		inline constexpr size_t kLoadMovesAt = 15;
		inline constexpr const char* kLoadPlayerSide = "8B 0D ?? ?? ?? ?? 33 FF 33 DB 8B C1";
		inline constexpr size_t kLoadPlayerSideAt = 2;
		inline constexpr const char* kLoadCharaSide = "0F B6 86 ?? ?? ?? ?? 3B C1 0F 84";
		inline constexpr size_t kLoadCharaSideAt = 3;
		inline constexpr const char* kLoadCommands = "8B 0D ?? ?? ?? ?? F7 EB 33 FF C1 FA 05";
		inline constexpr size_t kLoadCommandsAt = 2;
		inline constexpr const char* kTriggerKind = "33 C0 38 86 ?? ?? ?? ?? 5F 0F 95 C0 5E 40 5B C3";

		inline constexpr uint32_t kPendingRequest = 1;
		inline constexpr int kTriggerBlock = 2;
		inline constexpr int kPlaybackNone = 0;
		inline constexpr int kPlaybackOnReversal = 3;
		inline constexpr int kPlaybackWithReversal = 5;

		inline constexpr size_t kCommandStride = 0x20;
		inline constexpr uintptr_t kCommandName = 0x04;
		inline constexpr uintptr_t kCommandIndex = 0x1C;
		inline constexpr int kMoveCommandScale = 100;
		inline constexpr int kFirstMoveItemId = 0x1F;
	}

	namespace Recording
	{
		inline constexpr const char* kApplyAfterLoad =
			"C7 05 ?? ?? ?? ?? 00 00 00 00 84 DB 74 ?? 8B 0D ?? ?? ?? ?? 33 D2 8B 35 ?? ?? ?? ?? E8 ?? ?? ?? ??";
		inline constexpr size_t kApplyCallAt = 28;
		inline constexpr const char* kPlaybackType = "83 3D ?? ?? ?? ?? 00 74 ?? 53 E8";
		inline constexpr size_t kPlaybackTypeAt = 2;
		inline constexpr const char* kPlaybackPhase = "C7 05 ?? ?? ?? ?? 02 00 00 00";
		inline constexpr size_t kPlaybackPhaseAt = 2;
		inline constexpr const char* kInputQueues = "81 C1 ?? ?? ?? ?? 89 4D FC 8B 31 C1 E6 18";
		inline constexpr size_t kInputQueuesAt = 2;

		inline constexpr int kQueueRecords = 9;
		inline constexpr size_t kQueueRecordBytes = 0x38;
		inline constexpr uintptr_t kQueueRawLever = 0x34;
		inline constexpr uint32_t kNeutralLever = 0x00FFFF00u;
	}

	namespace SaveState
	{
		inline constexpr uint8_t kSaveGameStateSizePattern[] = {
			0xC7, 0x00, 0x00, 0x00, 0x10, 0x00, 0xB8, 0x00, 0x00, 0x10, 0x00
		};
		inline constexpr uint8_t kPushMode1 = 0x01;
		inline constexpr uint8_t kPushMode0 = 0x00;
		inline constexpr uint8_t kPushImm32 = 0x68;
		inline constexpr uint8_t kPushImm8 = 0x6A;
		inline constexpr uint8_t kCall = 0xE8;
		inline constexpr uint8_t kStoreEcxGlobal[] = { 0x89, 0x0D };
		inline constexpr uint8_t kStoreEaxGlobal = 0xA3;
		inline constexpr uint8_t kStoreZeroGlobal[] = { 0xC7, 0x05 };
		inline constexpr size_t kBufferSize = 0x100000;

		inline constexpr uintptr_t kCharaPattern = 0x1C;
		inline constexpr uintptr_t kCharaFrameIndex = 0x20;
		inline constexpr uintptr_t kCharaSubObjAsset = 0x54;
		inline constexpr uintptr_t kCharaSubObjFlag = 0x58;
		inline constexpr uintptr_t kCharaSubObjPrev = 0x5C;
		inline constexpr uintptr_t kObjChildVecTag = 0x4B4;
		inline constexpr uintptr_t kObjChildVecBegin = 0x4B8;
		inline constexpr uintptr_t kObjChildVecEnd = 0x4BC;
		inline constexpr uintptr_t kCharaPatternPtr = 0x6F8;
		inline constexpr uintptr_t kCharaFramePtr = 0x6FC;
		inline constexpr uintptr_t kCharaFrameExtraPtr = 0x700;
		inline constexpr uintptr_t kCharaAssetRef0 = 0x704;
		inline constexpr uintptr_t kCharaAssetAnchor = 0x708;
		inline constexpr uintptr_t kCharaAssetRef2 = 0x70C;
		inline constexpr uintptr_t kCharaChildSlots = 0x870;
		inline constexpr int kCharaChildSlotCount = 32;

		inline constexpr uintptr_t kHa6RootPatternsBegin = 0x04;
		inline constexpr uintptr_t kHa6RootPatternsEnd = 0x08;
		inline constexpr uintptr_t kHa6PatternFramesBegin = 0x30;
		inline constexpr uintptr_t kHa6PatternFramesEnd = 0x34;
		inline constexpr uintptr_t kHa6FrameExtra = 0xB0;

		inline constexpr uint32_t kSubObjSerializedBytes = 0x41u;
		inline constexpr uint32_t kSubObjAssetBufOffset = 0x3Du;
		inline constexpr uint32_t kTrackedSlotHeaderBackOffset = 0x0Du;
		inline constexpr uintptr_t kTrackedSlotOwnerOffset = 0x10u;
		inline constexpr int kHudOverlaySlotCount = 3;
		inline constexpr uint32_t kHudOverlayBufOffset = 0x10u;
		inline constexpr uint32_t kBufOffPattern = 0x13Bu;
		inline constexpr uint32_t kBufOffFrame = 0x13Fu;
		inline constexpr uint32_t kBufOffFrameExtra = 0x143u;

		inline constexpr uint8_t kActiveObjectStep[] = { 0x89, 0x70, 0x01, 0x83, 0xC0, 0x05 };
		inline constexpr uint8_t kCharaLoopCall[] = { 0x8B, 0xD6, 0x8B, 0xCF, 0xE8 };
		inline constexpr uint8_t kEffectListCall[] = { 0x57, 0xE8 };
		inline constexpr uint8_t kCommonObjCall[] = { 0x8B, 0xCE, 0xE8 };
		inline constexpr uint8_t kHitRecordCallHead[] = { 0x8B, 0xD3, 0x8B, 0xCF, 0xE8 };
		inline constexpr uint8_t kHitRecordCallTail[] = { 0x03, 0xF8, 0x83, 0xC3, 0x18 };
		inline constexpr uint8_t kTrackedSlotsLoop[] = { 0x83, 0xC7, 0x50, 0x81, 0xFF, 0x40, 0x01, 0x00, 0x00 };
		inline constexpr uint8_t kTrackedSlotCall[] = { 0x56, 0xE8 };
		inline constexpr uint8_t kHudOverlayLoad[] = { 0x8B, 0x8F };
		inline constexpr uint8_t kHudOverlayLoop[] = { 0x83, 0xC7, 0x04, 0x83, 0xFF, 0x0C };
		inline constexpr uint8_t kPaniAnimeCallHead[] = { 0x8B, 0x0C, 0x91, 0xE8 };
		inline constexpr uint8_t kPaniAnimeCallTail[] = { 0x8B, 0x4D, 0xFC, 0x03, 0xD8 };
		inline constexpr uint8_t kEffectSpawnActive[] = { 0xC6, 0x86, 0x64, 0x08, 0x00, 0x00, 0x01 };
		inline constexpr uint8_t kEffectAllocCheck[] = { 0x8B, 0xF0, 0x85, 0xF6 };
		inline constexpr uint8_t kEffectAllocImul[] = { 0x69, 0xC0 };
		inline constexpr uint8_t kEffectAllocCmpCount[] = { 0x81, 0xF9 };
		inline constexpr uint8_t kMovEsiImm = 0xBE;
		inline constexpr uint8_t kMovEdxImm = 0xBA;
		inline constexpr uint8_t kMovEcxImm = 0xB9;
		inline constexpr uint8_t kAddEaxImm = 0x05;

		inline constexpr uint8_t kCmpGlobalZero[] = { 0x83, 0x3D };
		inline constexpr uint8_t kTestEaxJe[] = { 0x85, 0xC0, 0x0F, 0x84 };
		inline constexpr uint8_t kLoadEdiGlobal[] = { 0x8B, 0x3D };
		inline constexpr uint8_t kPushZeroMovEdxEdi[] = { 0x6A, 0x00, 0x8B, 0xD7 };
		inline constexpr uint8_t kPadCleanTail[] = { 0x33, 0xF6, 0x83, 0xC4, 0x04 };
		inline constexpr size_t kPadInputSize = 0x3C;
		inline constexpr uint32_t kPadLeverInit = 0x00FFFF00u;
		inline constexpr uint32_t kRequestNone = 0;
		inline constexpr uint32_t kRequestSave = 1;
		inline constexpr uint32_t kRequestLoad = 2;
	}

	namespace MainMenu
	{
		inline constexpr const char* kLineAnchor = "mainmenu_line000";
		inline constexpr uint32_t kSceneMainMenu = 5;
		inline constexpr uint32_t kScenePreBattle = 15;
		inline constexpr uint32_t kSceneCharaSelect = 24;
		inline constexpr uint32_t kSceneNetwork = 49;
		inline constexpr uint32_t kActionTraining = 8;
		inline constexpr uint32_t kStateReady = 3;
		inline constexpr uint32_t kStateFadeLaunch = 5;

		inline constexpr uintptr_t kObjSide = 0x00;
		inline constexpr uintptr_t kObjAction = 0x08;
		inline constexpr uintptr_t kObjListTexture = 0x14;
		inline constexpr uintptr_t kObjHelpTexts = 0x20;
		inline constexpr uintptr_t kObjLevel = 0x2FC;
		inline constexpr uintptr_t kObjRootItemIds = 0x300;
		inline constexpr uintptr_t kObjLineAnim = 0x76C;
		inline constexpr uintptr_t kObjLineCursor = 0x864;
		inline constexpr uintptr_t kObjRootCount = 0x890;
		inline constexpr uintptr_t kObjActionCursorTable = 0x8CC;
		inline constexpr uintptr_t kObjRootSpriteRows = 0x92C;
		inline constexpr uintptr_t kObjReadyFlag = 0xB9C;
		inline constexpr int kMaxRootItems = 16;

		inline constexpr uintptr_t kObjPromptText = 0x5D0;

		inline constexpr size_t kPadDirection = 0x05;
		inline constexpr size_t kPadButtons = 0x08;
		inline constexpr size_t kPadButtonCount = 0x20;
		inline constexpr uint8_t kPadTriggered = 0x02;
		inline constexpr int kButtonFastTraining = 0;

		inline constexpr uintptr_t kTeamActive = 0x28;
		inline constexpr uintptr_t kTeamChara = 0x2C;
		inline constexpr uintptr_t kTeamColour = 0x30;
		inline constexpr uintptr_t kTeamStyle = 0x34;
		inline constexpr uintptr_t kTeamPalette = 0x44;
		inline constexpr size_t kBattleSlotStride = 0x1C;
		inline constexpr size_t kCharaMirrorStride = 0x40;

		inline constexpr uint8_t kTablePush[] = { 0xFF, 0x34, 0x85 };
		inline constexpr uint8_t kCmpUp[] = { 0x80, 0xFC, 0x08 };
		inline constexpr uint8_t kCmpReadyFlag[] = { 0x80, 0xB8, 0x9C, 0x0B, 0x00, 0x00, 0x01 };
		inline constexpr uint8_t kLoadEsiGlobal[] = { 0x8B, 0x35 };
		inline constexpr uint8_t kLoadEdxImm = 0xBA;
		inline constexpr uint8_t kLoadEcxImm = 0xB9;
		inline constexpr uint8_t kStoreEsiGlobal[] = { 0x89, 0x35 };
	}

	namespace GameSound
	{
		inline constexpr const char* kBank = "normal_se";
		inline constexpr int kConfirmSound = 0x9C;
		inline constexpr int kCursorSound = 0x96;
		inline constexpr uint8_t kPushConfirm[] = { 0x6A, 0x00, 0x68, 0x9C, 0x00, 0x00, 0x00 };
		inline constexpr uint8_t kPushImm32 = 0x68;
		inline constexpr uint8_t kLoadEcxImm = 0xB9;
		inline constexpr uint8_t kCall = 0xE8;
		inline constexpr uint8_t kReturn = 0xC3;
		inline constexpr size_t kLoadManagerAt = 12;
		inline constexpr size_t kCallAt = 17;
		inline constexpr size_t kReturnAt = 22;
	}

	namespace ButtonPrompts
	{
		inline constexpr uint8_t kLoadIconWidth[] = { 0x8B, 0x34, 0x8D };
		inline constexpr uint8_t kLoadIconHeight[] = { 0x8B, 0x1C, 0x8D };
		inline constexpr size_t kIconHeightAt = 7;
		inline constexpr uint8_t kPushIconCell[] = { 0xFF, 0x34, 0x8D };
		inline constexpr int kIconCount = 26;

		inline constexpr const char* kKeyboardSheetAnchor = "grpdat/System/keybord_icon";
		inline constexpr uint8_t kLoadEcxImm = 0xB9;
		inline constexpr uint8_t kStoreEax = 0xA3;
		inline constexpr uint8_t kCall = 0xE8;

		inline constexpr uint8_t kCopyFirstBind[] = { 0x88, 0x45, 0xDC, 0x0F, 0xB6, 0x05 };
		inline constexpr uint8_t kCopySecondBind[] = { 0x88, 0x45, 0xDD };
		inline constexpr uint8_t kTestKeyState[] = { 0x80, 0xB8 };
		inline constexpr size_t kKeyStateSearch = 0x200;
		inline constexpr uint8_t kKeyDown = 0x80;

		inline constexpr int kKeycapColumns = 15;
		inline constexpr int kKeycapCell = 32;
		inline constexpr int kFullScale = 100;
	}

	namespace GameText
	{
		inline constexpr const char* kKeyGuideTableAnchor = "System/str_jp/key_guide_replace_word.csv";
		inline constexpr const char* kReplaceTableAnchor = "System/str_jp/global_replace_word.csv";
		inline constexpr uint8_t kPushImm = 0x68;
		inline constexpr uint8_t kLoadEcxImm = 0xB9;
		inline constexpr uint8_t kStoreGlobalImm[] = { 0xC7, 0x05 };
		inline constexpr size_t kLookupSlot = 2;
		inline constexpr char kTagOpen = '<';

		inline constexpr uint8_t kCopyLanguageRoot[] = { 0xC1, 0xE0, 0x05, 0x69, 0xC9, 0x04, 0x01, 0x00, 0x00, 0x8D, 0x80 };
		inline constexpr uint8_t kLeaRoots[] = { 0x2B, 0xC8, 0x8D, 0x91 };
		inline constexpr size_t kLeaRootsAt = sizeof(kCopyLanguageRoot) + sizeof(uint32_t);
		inline constexpr int kSearchRoots = 4;
		inline constexpr size_t kSearchRootStride = 0x104;
		inline constexpr const char* kLanguagePrefix = "___";
	}

	namespace MenuPad
	{
		inline constexpr uint8_t kFetchCall[] = { 0x8B, 0x56, 0x10, 0x8D, 0x4D, 0xC0, 0x6A, 0x00, 0xE8 };
		inline constexpr uint8_t kConfirmCall[] = { 0x6A, 0x01, 0x8D, 0x4D, 0xC0, 0xE8 };
		inline constexpr uint8_t kCancelCall[] = { 0x51, 0x8D, 0x4D, 0xC0, 0xE8 };
		inline constexpr size_t kSize = 0x3C;
		inline constexpr size_t kDirection = 0x05;
		inline constexpr size_t kButtons = 0x08;
		inline constexpr uint8_t kTriggered = 0x02;
		inline constexpr int kButtonDelay = 0;
		inline constexpr int kButtonOpenMenu = 1;
		inline constexpr uint8_t kLeverDown = 2;
		inline constexpr uint8_t kLeverLeft = 4;
		inline constexpr uint8_t kLeverRight = 6;
		inline constexpr uint8_t kLeverUp = 8;
	}

	namespace TrainingMenu
	{
		inline constexpr const char* kIniPathAnchor = "./System/str_jp/trainingmenu.ini";
		inline constexpr uint8_t kOnActionPattern[] = {
			0x8D, 0x46, 0xDB, 0x83, 0xF8, 0x14, 0x77, 0x07, 0xBE, 0x39, 0x00, 0x00, 0x00
		};
		inline constexpr uint8_t kPushItemsCall[] = { 0x8D, 0x8E, 0x80, 0x00, 0x00, 0x00, 0xE8 };
		inline constexpr uint8_t kVisibleReallocCall[] = { 0x8D, 0x8E, 0xEC, 0x00, 0x00, 0x00, 0xE8 };
		inline constexpr uint8_t kCloseStateWrite[] = { 0xC7, 0x41, 0x50, 0x04, 0x00, 0x00, 0x00 };
		inline constexpr uint8_t kLoadEdiGlobal[] = { 0x8B, 0x3D };
		inline constexpr uint8_t kDrawSubModalLoad[] = { 0x8B, 0x8F, 0x10, 0x01, 0x00, 0x00 };
		inline constexpr uint8_t kJumpCategoryCall[] = { 0x51, 0x8B, 0xCE, 0xE8 };
		inline constexpr uint8_t kMoveCursorCall[] = { 0x50, 0x8B, 0xCE, 0xE8 };
		inline constexpr uint8_t kFooterPromptCall[] = { 0x51, 0x6A, 0x00, 0x33, 0xC9, 0xE8 };
		inline constexpr uint8_t kChangeValueCall[] = { 0x85, 0xFF, 0x74, 0x08, 0x57, 0x8B, 0xCE, 0xE8 };
		inline constexpr int kFooterX = 0;
		inline constexpr int kFooterY = 0x2AF;
		inline constexpr uint32_t kFooterTint = 0x00FFFFFFu;
		inline constexpr int kAlphaShift = 24;

		inline constexpr uintptr_t kBuilt = 0x04;
		inline constexpr uintptr_t kPlayer = 0x10;
		inline constexpr uintptr_t kCategoryIndex = 0x1C;
		inline constexpr uintptr_t kWindowActive = 0x2C;
		inline constexpr uintptr_t kWindowShown = 0x34;
		inline constexpr uintptr_t kState = 0x50;
		inline constexpr uintptr_t kCursor = 0x68;
		inline constexpr uintptr_t kItems = 0x80;
		inline constexpr uintptr_t kCategoryStarts = 0xE0;
		inline constexpr uintptr_t kVisibleRows = 0xEC;
		inline constexpr uintptr_t kSubModal0 = 0x110;
		inline constexpr uintptr_t kSubModal1 = 0x114;
		inline constexpr uintptr_t kSubModal2 = 0x118;
		inline constexpr uintptr_t kSubModal3 = 0x11C;
		inline constexpr uintptr_t kSubModal4 = 0x124;
		inline constexpr uintptr_t kWindowAlpha = 0x38;
		inline constexpr uintptr_t kLayer = 0x0C;
		inline constexpr uintptr_t kPromptScroll = 0x60;
		inline constexpr size_t kVectorStride = 0x0C;

		inline constexpr int kStateInteractive = 3;
		inline constexpr int kItemTypeTitle = -1;
		inline constexpr int kItemTypeAction = 0;
		inline constexpr int kItemTypeList = 1;
		inline constexpr int kItemTypeListAlt = 2;
		inline constexpr int kItemTypeGauge = 3;
		inline constexpr uint32_t kDefaultColour = 0xFFFFFFFFu;
		inline constexpr uint32_t kSelectedColour = 0xFFFFDE28u;
		inline constexpr uint32_t kEmptyColour = 0xFF9098A8u;
	}

	namespace Replay
	{
		inline constexpr uint8_t kSnapshottingOn[] = { 0x84, 0x00, 0x10, 0x00, 0x01 };
		inline constexpr uint8_t kCompareGlobal[] = { 0x83, 0x3D };
		inline constexpr size_t kCompareLength = 7;
		inline constexpr size_t kCompareValueAt = 6;
		inline constexpr size_t kSeekHeadLength = 0x80;
		inline constexpr size_t kSeekGuardBack = 14;
		inline constexpr size_t kSeekObjectBack = 5;
		inline constexpr uint8_t kLoadEcxImm = 0xB9;
		inline constexpr uint8_t kScaleRound[] = { 0x69, 0x05 };
		inline constexpr size_t kScaleLength = 10;
		inline constexpr uint8_t kAddRounds[] = { 0x03, 0x05 };
		inline constexpr size_t kAddLength = 6;
		inline constexpr uint8_t kLoadStreams[] = { 0x8B, 0x90 };
		inline constexpr uint8_t kPushZeroCall[] = { 0x6A, 0x00, 0xE8 };
		inline constexpr size_t kLoadStateWindow = 0x18;
		inline constexpr uint16_t kLoadStateStackBytes = 0x0C;

		inline constexpr uint8_t kFeedCall[] = { 0x0F, 0xB6, 0x57, 0x04, 0x8B, 0xCF, 0xE8 };
		inline constexpr uint8_t kClearKeyDisplay[] = { 0xC7, 0x87, 0xC4, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 };
		inline constexpr uint8_t kDeciderHead[] = { 0x00, 0x74, 0x06, 0xB8, 0x01, 0x00, 0x00, 0x00, 0xC3, 0x8B, 0x0D };
		inline constexpr uint8_t kTestRequest[] = { 0x83, 0x3E, 0x00, 0x0F, 0x84 };
		inline constexpr size_t kTestRequestWindow = 0x40;
		inline constexpr uint8_t kPadButtons[] = {
			0x69, 0xDE, 0x9C, 0x00, 0x00, 0x00, 0x8D, 0x4F, 0x08, 0xBA, 0x20, 0x00, 0x00, 0x00, 0x8B, 0xC3, 0x2B, 0xC1, 0x8D, 0xB0
		};
		inline constexpr uint8_t kResetPadButtons[] = { 0x69, 0xC1, 0x84, 0x00, 0x00, 0x00, 0x8B, 0x80 };
		inline constexpr uint8_t kResetPadTest[] = {
			0x85, 0xC0, 0x78, 0x08, 0xF6, 0x44, 0x05, 0xC8, 0x02, 0x0F, 0x45, 0xF2, 0xC1, 0xE1, 0x04, 0x0F, 0xB6, 0x81
		};
		inline constexpr uint8_t kResetKeyState[] = { 0x80, 0xB8 };
		inline constexpr size_t kResetPadTestAt = sizeof(kResetPadButtons) + sizeof(uint32_t);
		inline constexpr size_t kResetKeyBindsAt = kResetPadTestAt + sizeof(kResetPadTest);
		inline constexpr size_t kResetKeyStateAt = kResetKeyBindsAt + sizeof(uint32_t);
		inline constexpr size_t kResetKeyArrayAt = kResetKeyStateAt + sizeof(kResetKeyState);
		inline constexpr size_t kResetKeyCompareAt = kResetKeyArrayAt + sizeof(uint32_t);
		inline constexpr uint32_t kPadStride = 0x9C;
		inline constexpr uint32_t kPadBindStride = 0x84;
		inline constexpr uint32_t kKeyBindStride = 0x10;
		inline constexpr int kPadButtonCount = 0x20;
		inline constexpr int kPadCount = 4;
		inline constexpr int kKeyBindPads = 2;
		inline constexpr uint8_t kPadButtonDown = 0x03;
		inline constexpr uint8_t kPadButtonPressed = 0x02;
		inline constexpr uint8_t kKeyDown = 0x80;
		inline constexpr uint8_t kKeyUnbound = 0xFF;

		inline constexpr int kModeNone = 0;
		inline constexpr int kModePlayback = 2;
		inline constexpr int kIntroRunning = 2;
		inline constexpr int kHoldHere = 1;

		inline constexpr uintptr_t kSeekFrame = 0x04;
		inline constexpr uintptr_t kSeekBuffer = 0x14;
		inline constexpr size_t kSeekBufferSize = 0x100000;
		inline constexpr uintptr_t kSeekRewind = 0x100015;
		inline constexpr uintptr_t kSeekHold = 0x100018;
		inline constexpr uintptr_t kSeekHoldToggle = 0x10001C;
		inline constexpr uintptr_t kSeekStep = 0x100020;
		inline constexpr uintptr_t kSeekSnapshotting = 0x100084;
		inline constexpr uintptr_t kSeekMoved = 0x100085;
		inline constexpr uintptr_t kSeekSlow = 0x100086;

		inline constexpr uintptr_t kStreamStride = 0x1C;
		inline constexpr uintptr_t kStreamCursor = 0x0C;
		inline constexpr uintptr_t kStreamEntry = 0x14;
		inline constexpr uintptr_t kStreamRepeat = 0x18;

		inline constexpr int kRequestNextRound = 0xFF;
		inline constexpr int kRequestRestartRound = 200;
	}

	namespace ReplayControls
	{
		inline constexpr size_t kCallLength = 5;
		inline constexpr size_t kShortJumpLength = 2;
		inline constexpr size_t kLongJumpLength = 6;
		inline constexpr size_t kUpdateAfterSeek = 3;
		inline constexpr uint8_t kCompareByte[] = { 0x80, 0x3D };
		inline constexpr size_t kByteCompareLength = 7;
		inline constexpr uint8_t kPushPressedLoadPad[] = { 0x6A, 0x01, 0x8D, 0x4D };
		inline constexpr uint8_t kLoadSlowLabel[] = { 0xB9, 0x20, 0x00, 0x00, 0x00 };
		inline constexpr uint8_t kLoadGuideX[] = { 0xB9, 0x00, 0x05, 0x00, 0x00 };

		inline constexpr size_t kCancelMaskMethod = 4;
		inline constexpr size_t kConfirmMaskMethod = 5;
		inline constexpr uint8_t kDown = 0x01;
		inline constexpr uint8_t kPressed = 0x02;
		inline constexpr int kButtonR1 = 4;
		inline constexpr int kButtonL1 = 5;
		inline constexpr int kButtonR2 = 6;
		inline constexpr int kButtonL2 = 7;

		inline constexpr int kRoundOverLeaving = 0xFD;

		inline constexpr int kGuideFirstY = 0x250;
		inline constexpr int kGuideSecondY = 0x270;
		inline constexpr uint32_t kLabelGuide = 0x19;
		inline constexpr uint32_t kLabelInputs = 0x1A;
		inline constexpr uint32_t kLabelStepFrame = 0x1C;
		inline constexpr uint32_t kLabelRewind = 0x1D;
		inline constexpr uint32_t kLabelPause = 0x1E;
		inline constexpr uint32_t kLabelResume = 0x1F;
		inline constexpr uint32_t kLabelSlowOn = 0x20;
		inline constexpr uint32_t kLabelSlowOff = 0x21;
		inline constexpr uint32_t kLabelNextRound = 0x22;
		inline constexpr uint32_t kLabelPreviousRound = 0x23;
	}

	namespace ReplayList
	{
		inline constexpr uint32_t kSceneList = 46;
		inline constexpr uint32_t kMenuAction = 5;
		inline constexpr const char* kPlateFormat = "grpdat/plate/%04d.dds";
		inline constexpr int kFirstCharacterPlate = 1000;

		inline constexpr size_t kPlaySiteLength = 31;
		inline constexpr size_t kPlayInputsChosenAt = 6;
		inline constexpr size_t kPlayCounterAt = 12;
		inline constexpr size_t kPlayInputsShownAt = 17;
		inline constexpr size_t kPlayGuideChosenAt = 22;
		inline constexpr size_t kPlayGuideShownAt = 27;
		inline constexpr uint8_t kLoadList[] = { 0x8B, 0x35 };

		inline constexpr int kOriginList = 0;
		inline constexpr size_t kState = 0x00;
		inline constexpr size_t kResult = 0x08;
		inline constexpr int kStateLoaded = 2;
		inline constexpr int kStateChoosing = 3;
		inline constexpr int kStateLeft = 0x12;
		inline constexpr int kResultPlays = -2;

		inline constexpr uint8_t kAutoSaveRoom[] = { 0x38, 0x0D };
		inline constexpr uint8_t kAutoSaveNext[] = { 0x0F, 0x95, 0xC0, 0xC3, 0x83, 0xF8, 0x01, 0x75 };
		inline constexpr size_t kAutoSaveNextAt = 6;
		inline constexpr size_t kAutoSaveKinds = 3;
		inline constexpr size_t kResultStepLeastBytes = 0x400;
	}

	namespace PauseMenu
	{
		inline constexpr const char* kNextRound = "ID_REPLAY_NEXTROUND";
		inline constexpr const char* kPreviousRound = "ID_REPLAY_PREVROUND";
		inline constexpr const char* kContinue = "ID_CONTINUE";
		inline constexpr uint16_t kAddItemStackBytes = 0x10;
		inline constexpr uint16_t kPushItemStackBytes = 0x04;
		inline constexpr uint8_t kAllocateItem[] = { 0x6A, 0x04, 0x6A, 0x34, 0xE8 };
		inline constexpr uint8_t kConfirmSwitch[] = { 0x83, 0xFE, 0x18, 0x0F, 0x87 };
		inline constexpr size_t kConfirmJumpAt = 9;
		inline constexpr uint8_t kConfirmJump[] = { 0xFF, 0x24, 0xB5 };

		inline constexpr uintptr_t kState = 0x48;
		inline constexpr uintptr_t kChosen = 0x54;
		inline constexpr uintptr_t kCursor = 0x58;
		inline constexpr uintptr_t kItems = 0x5C;
		inline constexpr int kStateClosing = 4;
		inline constexpr int kChoseContinue = 0;
	}

	namespace Meter
	{
		inline constexpr uintptr_t kTeamSlot = 0x00;
		inline constexpr uintptr_t kTeamPoint = 0x14;

		inline constexpr const char* kComboNatives[] = { "GetComboInfo", "AddComboCount", "ComboView_Set" };
		inline constexpr uintptr_t kComboRecordSkip = 0x08;
		inline constexpr uintptr_t kComboActive = 0x08;
		inline constexpr uintptr_t kComboHits = 0x20;
		inline constexpr uintptr_t kComboRate = 0x24;
		inline constexpr uintptr_t kComboSecondRate = 0x2C;
		inline constexpr uintptr_t kComboDamage = 0x38;
		inline constexpr uintptr_t kComboTimer = 0x5C;
		inline constexpr uintptr_t kComboExplicitRate = 0x68;

		inline constexpr const char* kFontPath = "grpdat/Font/NewLodinB_30.fnt";

		namespace Chara
		{
			inline constexpr uintptr_t kAiControlled = 0x06;
			inline constexpr uintptr_t kObjectId = 0x08;
			inline constexpr uintptr_t kPattern = 0x1C;
			inline constexpr uintptr_t kHp = 0x8C;
			inline constexpr uintptr_t kHpTrailing = 0x90;
			inline constexpr uintptr_t kHitstop = 0x298;
			inline constexpr uintptr_t kInGuard = 0x29E;
			inline constexpr uintptr_t kShield = 0x2A0;
			inline constexpr uintptr_t kFullInvulnLevel = 0x2A5;
			inline constexpr uintptr_t kFullInvulnGate = 0x2A7;
			inline constexpr uint8_t kFullInvulnLeast = 3;
			inline constexpr uintptr_t kInvulnCountdowns = 0x2B8;
			inline constexpr uintptr_t kReaction = 0x2D8;
			inline constexpr uintptr_t kReactionStun = 0x2DC;
			inline constexpr uintptr_t kOwner = 0x4AC;
			inline constexpr uintptr_t kOwnedObjects = 0x4B4;
			inline constexpr uintptr_t kSide = 0x4EC;
			inline constexpr uintptr_t kMoveAble = 0x4F4;
			inline constexpr int kMoveAbleRecords = 2;
			inline constexpr uintptr_t kRecordStride = 0x10;
			inline constexpr uintptr_t kRecordTime = 0x0C;
			inline constexpr uintptr_t kCancelBoost = 0x514;
			inline constexpr uint8_t kCancelUnset = 0xFF;
			inline constexpr uintptr_t kStanceOverride = 0x524;
			inline constexpr uintptr_t kHitCheck = 0x554;
			inline constexpr uintptr_t kAttackHitCheck = 0x564;
			inline constexpr uintptr_t kArmor = 0x618;
			inline constexpr uintptr_t kCatchBox = 0x6BC;
			inline constexpr uintptr_t kCatchTime = 0x6C8;
			inline constexpr uintptr_t kStatusObject = 0x704;
			inline constexpr uintptr_t kRunning = 0x722;
			inline constexpr uintptr_t kMvCountFrame = 0x72C;
			inline constexpr uintptr_t kCommand = 0x73C;
			inline constexpr uintptr_t kMoveCodes = 0x75C;

			inline constexpr uintptr_t kFrameRecord = 0xAC;
			inline constexpr uintptr_t kFrameStance = 0x0C;
			inline constexpr uintptr_t kFrameInvuln = 0x0D;
			inline constexpr uintptr_t kFrameCancelNormal = 0x0E;
			inline constexpr uintptr_t kFrameCancelSpecial = 0x0F;
			inline constexpr uintptr_t kFrameFree = 0x11;

			inline constexpr uint8_t kStanceAir = 1;
			inline constexpr uint8_t kCancelAlways = 2;

			inline constexpr uint8_t kInvulnHighMid = 1;
			inline constexpr uint8_t kInvulnLowMid = 2;
			inline constexpr uint8_t kInvulnStrike = 3;
			inline constexpr uint8_t kInvulnThrow = 4;
			inline constexpr uint8_t kInvulnBoth = 5;

			inline constexpr uint8_t kHitHead = 0x01;
			inline constexpr uint8_t kHitBody = 0x02;
			inline constexpr uint8_t kHitLegs = 0x04;
			inline constexpr uint8_t kHitFireBall = 0x08;
			inline constexpr uint8_t kHitThrow = 0x10;
			inline constexpr uint8_t kHitAirDive = 0x40;
		}

		namespace Codes
		{
			inline constexpr uint32_t kAttackBits = 0x01 | 0x02 | 0x04 | 0x20 | 0x40 | 0x80;
			inline constexpr uint32_t kRecovery = 0x10;
			inline constexpr uint32_t kJump = 0x400000;
			inline constexpr uint32_t kFromAssault = 0x10;
			inline constexpr uint32_t kEnemyAntenStop = 0x100000;
			inline constexpr uint32_t kAnten = 0x8000;
			inline constexpr uint32_t kSousaiMuteki = 0x1000;
		}
	}

	namespace Camera
	{
		inline constexpr const char* kPositionNative = "GetCameraPosition";
		inline constexpr uint8_t kLoadEaxGlobal = 0xA1;
		inline constexpr uintptr_t kElementBytes = 0x18;
		inline constexpr uintptr_t kElementX = 0x08;
		inline constexpr uintptr_t kElementY = 0x0C;
		inline constexpr uintptr_t kElementZoom = 0x14;
		inline constexpr int kElementCount = 3;

		inline constexpr float kReferenceWidth = 1280.0f;
		inline constexpr float kReferenceHeight = 720.0f;
		inline constexpr float kReferenceOriginX = 640.0f;
		inline constexpr float kReferenceOriginY = 640.0f;
		inline constexpr float kSubpixels = 128.0f;

		inline constexpr const char* kQuakeNative = "SetCamera_Quake";
		inline constexpr uint16_t kQuakeStackBytes = 0x0C;
		inline constexpr uint8_t kLea = 0x8D;
		inline constexpr uint8_t kLeaEcxDisp32Mask = 0xC7;
		inline constexpr uint8_t kLeaEcxDisp32 = 0x81;
		inline constexpr size_t kLeaDisp32Length = 6;
		inline constexpr size_t kQuakeListBytes = 0x44;
		inline constexpr int kQuakeSilent = -100;
	}

	namespace Stages
	{
		inline constexpr const char* kListAnchor = "./bg/BgList.txt";
		inline constexpr const char* kRandomFilterAnchor = "RANDOMFILTER_MAX_OVER";
		inline constexpr size_t kRecordBytes = 0x234;
		inline constexpr uint8_t kPushRecordBytes[] = { 0x68, 0x34, 0x02, 0x00, 0x00 };
		inline constexpr uintptr_t kRecordSelectDisable = 0x60;
		inline constexpr uintptr_t kRecordRandomDisable = 0x64;
		inline constexpr uintptr_t kRecordVsDisable = 0x68;
		inline constexpr size_t kCountStoreWindow = 0x20;
		inline constexpr size_t kTinyFunction = 0x20;

		inline constexpr int kTableReferences = 10;
		inline constexpr int kListReferences = 4;
		inline constexpr int kBoundSites = 8;
		inline constexpr int kLimitSites = 1;
		inline constexpr int kLeastArrayCells = 2;
		inline constexpr int kMostArrayCells = 12;

		inline constexpr uint8_t kBelowCount = 0x63;
		inline constexpr uint8_t kAtCount = 0x64;

		inline constexpr int32_t kExclusionBase = -0x204;
		inline constexpr int kExclusionCells = 4;
		inline constexpr uint8_t kFilterRead[] = { 0x0F, 0xB6, 0x42, 0x40, 0x85, 0xC0, 0x74 };
		inline constexpr size_t kFilterReadLength = 8;
		inline constexpr uint8_t kFilterIndexCompare[] = { 0x81, 0x7D, 0xFC };
		inline constexpr uint32_t kFilterEntries = 0x80;
	}

	namespace StageModel
	{
		inline constexpr const char* kEffectLibrary = "d3dx9_42.dll";
		inline constexpr const wchar_t* kEffectLibraryWide = L"d3dx9_42.dll";
		inline constexpr const char* kCompileEffect = "D3DXCreateEffect";
		inline constexpr const char* kMultiply = "D3DXMatrixMultiply";
		inline constexpr uint8_t kPlainBlend[] = { 0x6A, 0x06, 0xEB };
		inline constexpr uint8_t kLoadBlend = 0x8B;
		inline constexpr uint8_t kShortDispMask = 0xC0;
		inline constexpr uint8_t kShortDisp = 0x40;
		inline constexpr uint8_t kStackOperand = 0x04;
		inline constexpr uint8_t kOperandMask = 0x07;
		inline constexpr uint8_t kIsAdditive[] = { 0x83, 0xE8, 0x01, 0x74 };
		inline constexpr size_t kBlendDispAt = 2;
		inline constexpr size_t kIsAdditiveAt = 3;
		inline constexpr uint16_t kDrawStackBytes = 4;
		inline constexpr int32_t kAdditive = 1;
		inline constexpr size_t kGetParameterByName = 9;
		inline constexpr size_t kSetValue = 20;
	}

	namespace Cards
	{
		inline constexpr const char* kFirstSheetAnchor = "grpdat/CSel/stage_thumb00";
		inline constexpr const char* kSecondSheetAnchor = "grpdat/CSel/stage_thumb01";
		inline constexpr const char* kSecondSheetFile = "grpdat/CSel/stage_thumb01.dds";
		inline constexpr size_t kStoreWindow = 0x20;
		inline constexpr uint8_t kCall = 0xE8;
		inline constexpr size_t kCallLength = 5;
		inline constexpr uint8_t kLoadEcxName = 0xB9;
		inline constexpr uint8_t kStoreSheet[] = { 0x89, 0x86 };
		inline constexpr size_t kStoreSheetDispAt = 2;
		inline constexpr size_t kStoreSheetLength = 6;

		inline constexpr uint8_t kClampAndFetch[] = { 0x33, 0xC0, 0x83, 0xF9, 0x01, 0x0F, 0x4E, 0xC1, 0x8B, 0x84, 0x83 };
		inline constexpr size_t kFetchDispAt = 11;
		inline constexpr size_t kClampLength = 15;
		inline constexpr uint8_t kDivide[] = { 0xB8, 0x31, 0x0C, 0xC3, 0x30, 0xF3, 0x0F, 0x10, 0x4B, 0x4C, 0xF7, 0xEF,
			0x0F, 0x57, 0xC0, 0xC1, 0xFA, 0x02, 0x8B, 0xCA, 0xC1, 0xE9, 0x1F, 0x03, 0xCA, 0x6B, 0xC1, 0xEB, 0x03, 0xF8 };
		inline constexpr uint8_t kNop = 0x90;

		inline constexpr int kPerSheet = 21;
		inline constexpr int kPerRow = 7;
		inline constexpr int kStockRows = 3;
		inline constexpr uint32_t kCellHeight = 336;
		inline constexpr uint32_t kCellWidth = 144;
		inline constexpr int kStockFirstFree = 31;
		inline constexpr int kArtX = 20;
		inline constexpr int kArtY = 3;
		inline constexpr int kArtWidth = 104;
		inline constexpr int kArtHeight = 330;
		inline constexpr size_t kDdsHeightAt = 12;
		inline constexpr size_t kDdsHeaderBytes = 16;
	}

	namespace Tint
	{
		inline constexpr const char* kLoaderAnchor = "%s\\%s\\bg.fbx";
		inline constexpr uint8_t kMoveFromEcx = 0x8B;
		inline constexpr uint8_t kFromEcxMask = 0xC7;
		inline constexpr uint8_t kFromEcxBase = 0xC1;
		inline constexpr uint8_t kStoreGlobal = 0x89;
		inline constexpr uint8_t kStoreGlobalModRm = 0x05;
		inline constexpr size_t kEntryWindow = 0x20;

		inline constexpr uintptr_t kTint = 0x3B4;
		inline constexpr uintptr_t kTimeAt = 0x4;
		inline constexpr uintptr_t kTotalAt = 0x6;
		inline constexpr uintptr_t kInAt = 0x8;
		inline constexpr uintptr_t kTypeAt = 0xA;
		inline constexpr uint8_t kTypeSolid = 3;
		inline constexpr int16_t kHoldFrames = 3;
		inline constexpr int kSeats = 4;
	}

	namespace Pictures
	{
		inline constexpr const char* kVsPrefix = "grpdat\\vsscreen\\vs_bg\\vs_demo_bg";
		inline constexpr const char* kMenuPrefix = "grpdat\\menucommon\\menu_bg";
		inline constexpr const char* kSuffix = ".pat";
		inline constexpr int kDonorNumber = 1;

		inline constexpr uint8_t kTextureTag[] = { 'P', 'G', 'T', '2' };
		inline constexpr uint8_t kDdsMagic[] = { 'D', 'D', 'S', ' ' };
		inline constexpr size_t kTextureBytesAt = 4;
		inline constexpr size_t kTextureWidthAt = 8;
		inline constexpr size_t kTextureHeightAt = 12;
		inline constexpr size_t kTextureFormatAt = 16;
		inline constexpr size_t kTextureDdsAt = 28;
		inline constexpr size_t kDdsHeader = 128;
		inline constexpr uint32_t kFormatBgra = 21;
		inline constexpr int kVsSide = 1024;
		inline constexpr int kMenuSide = 2048;
	}

	namespace Music
	{
		inline constexpr const char* kLoaderAnchor = "BGM_%03d";
		inline constexpr const char* kExtensionAnchor = ".ogg";
		inline constexpr const char* kSetNative = "BGM_Set";
		inline constexpr const char* kSetNumberNative = "BGM_SetNum";
		inline constexpr uint8_t kPushImm32 = 0x68;
		inline constexpr uint8_t kCallIndirect[] = { 0xFF, 0x15 };
		inline constexpr uint8_t kNop = 0x90;
		inline constexpr uint8_t kLoadTrackReturn[] = { 0xC2, 0x08, 0x00 };
		inline constexpr uint8_t kDestroyTrackReturn[] = { 0xC2, 0x04, 0x00 };

		inline constexpr uint8_t kClearTable[] = { 0x68, 0x00, 0x32, 0x00, 0x00, 0x6A, 0x00, 0x68 };
		inline constexpr size_t kClearTableValueAt = 8;
		inline constexpr uint8_t kJumpNear = 0xE9;
		inline constexpr size_t kJumpNearLength = 5;
		inline constexpr uint8_t kStoreEax = 0xA3;
		inline constexpr uint8_t kLoadEdx[] = { 0x8B, 0x15 };
		inline constexpr uint8_t kLoadEcx[] = { 0x8B, 0x0D };
		inline constexpr uint8_t kStoreConstant[] = { 0xC7, 0x05 };
		inline constexpr uint8_t kCompareGlobal[] = { 0x83, 0x3D };
		inline constexpr size_t kOperandAt = 2;
		inline constexpr size_t kConstantAt = 6;
		inline constexpr uint8_t kCompareZeroAt = 6;
		inline constexpr uint32_t kNoTrack = 0xFFFFFFFF;
		inline constexpr size_t kLeastSetCalls = 2;

		inline constexpr int kSlotCount = 200;
		inline constexpr uintptr_t kSlotBytes = 0x40;
		inline constexpr uintptr_t kSlotRoot = 0x00;
		inline constexpr uintptr_t kSlotPresent = 0x04;
		inline constexpr uintptr_t kSlotLoop = 0x08;
		inline constexpr uintptr_t kSlotLoopPosition = 0x10;
		inline constexpr uintptr_t kSlotVolume = 0x18;
		inline constexpr uintptr_t kSlotNoRecording = 0x1C;
		inline constexpr uintptr_t kSlotFile = 0x20;
		inline constexpr size_t kSlotFileBytes = 32;
		inline constexpr int kFullVolume = 10000;
		inline constexpr int32_t kRootBgm = 0;
	}
}
