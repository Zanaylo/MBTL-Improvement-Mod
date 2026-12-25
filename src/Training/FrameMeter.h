#pragma once

#include "Training/TickListener.h"

#include <cstdint>

namespace FrameMeter
{
	enum class State : uint8_t
	{
		None,
		Idle,
		Startup,
		Armor,
		Active,
		Recovery,
		Blockstun,
		Hitstun,
		Shield,
		Cancellable,
		Movement,
		Jump,
		AirMovement,
	};

	enum Marker
	{
		Marker_Projectile,
		Marker_Tech,

		Marker_Clash,
		Marker_FullInvuln,
		Marker_StrikeInvuln,
		Marker_ThrowInvuln,
		Marker_ProjectileInvuln,
		Marker_HeadInvuln,
		Marker_BodyInvuln,
		Marker_LegsInvuln,
		Marker_DiveInvuln,
		Marker_HighMidInvuln,
		Marker_LowMidInvuln,

		Marker_COUNT
	};

	enum AttackMark
	{
		AttackMark_Head,
		AttackMark_Foot,
		AttackMark_Air,

		AttackMark_COUNT
	};

	constexpr int kPlayers = 2;
	constexpr int kCapacity = 600;
	constexpr int kFirstStatusMarker = Marker_Clash;

	constexpr int kComboStops = 8;
	constexpr int kMinComboHits = 1;
	constexpr int kMaxComboHits = 99;
	constexpr int kMinResumeFrames = 5;
	constexpr int kMaxResumeFrames = 600;

	enum LeadInMode
	{
		LeadIn_WarmUp = 0,
		LeadIn_Still = 1
	};

	enum class PauseSource
	{
		MoveStarts,
		HitLands,
		ComboReaches,
		BlockReaches
	};

	struct AutoPauseConfig
	{
		bool player[kPlayers];

		bool onMoveStarts;
		bool onHit;

		bool onComboHits;
		int comboStop[kComboStops];

		bool onBlockedHits;
		int blockStop[kComboStops];

		bool onDummyRecord;
		bool reversalAfterRestart;
		bool reversalAfterCountdown;
		bool showP2Inputs;
		bool onDummyPlayback;

		int leadInMode;
		bool blockedAllowsGaps;

		bool resumeDelay;
		int resumeDelayFrames;

		bool delayOnMoveStarts;
		bool delayOnHitLands;
		bool delayOnComboReaches;
		bool delayOnBlockReaches;
		bool delayOnManualPause;
	};

	struct Frame
	{
		State state;
		bool projectileActive;
		bool teching;
		uint16_t status;
		bool airborne;
		uint16_t pattern;
		uint8_t attackMark;
		bool hitStart;
	};

	ITickListener* Listener();
	void Reset();

	AutoPauseConfig GetAutoPause();
	void SetAutoPause(const AutoPauseConfig& config);
	int PackAutoPause(const AutoPauseConfig& config);
	AutoPauseConfig UnpackAutoPause(int packed);

	int GetLength();
	bool GetFrame(int player, int index, Frame& out);

	bool GetAdvantageFor(int player, int& outAdvantage);
	bool GetAdvantageAfterRecoveryFor(int player, int& outAdvantage);
	bool WasTrade();
	bool GetLastMove(int player, int& outStartup, int& outActive, int& outRecovery, int& outTotal);
	const char* GetActionName(int player);
	int GetComboCount(int player);
	int GetComboDamage(int player);
	int GetBlockedRun(int player);
	int GetBlockedTotal(int player);
	int GetFlashFrames(int player);
	bool IsSuperFlashRunning();
	bool ConsumeMatchRestart();
	bool IsPlayerFree(int player);
	int GetTrailingRunLength(int player);

	const char* GetStateName(State state);
	uint32_t GetStateColor(State state);

	uint16_t GetMarkerStatusBit(Marker marker);
	const char* GetMarkerName(Marker marker);
	uint32_t GetMarkerColor(Marker marker);

	uint8_t GetAttackMarkBit(AttackMark mark);
	const char* GetAttackMarkName(AttackMark mark);
	uint32_t GetAttackMarkColor(AttackMark mark);
}
