#pragma once

#include <cstdint>
#include <vector>

struct PacingSites
{
	uint8_t* spread = nullptr;
	uint8_t* rearmSpread = nullptr;
	uint8_t* nextCheck = nullptr;
	uint8_t* averageDivisor = nullptr;
	uint8_t* tailBranch = nullptr;
	uint8_t* roundTripRead = nullptr;
};

struct ConnectSites
{
	uint8_t* syncRetry = nullptr;
	uint8_t* profileChunk = nullptr;
	std::vector<uint8_t*> matchWaits;
	uint8_t* roomWait = nullptr;
	uintptr_t probeInterval = 0;
};

struct SaveStateSites
{
	uint8_t* allocation = nullptr;
	uint8_t* release = nullptr;
};

struct NetcodeAddresses
{
	PacingSites pacing;
	ConnectSites connect;
	SaveStateSites saveState;

	uint8_t* udpLog = nullptr;
	uint8_t* protocolLog = nullptr;

	uintptr_t active = 0;
	uintptr_t pendingHolds = 0;
	uintptr_t holdLevel = 0;
	uintptr_t inputDelay = 0;
};

namespace NetcodeMap
{
	bool Initialize();
	const NetcodeAddresses& Addresses();
}
