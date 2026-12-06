#pragma once

#include "CoreMinimal.h"

class FBattleStrikeClock
{
public:
	void Start(double NowSeconds)
	{
		StartTimeSeconds = FMath::IsFinite(NowSeconds) ? NowSeconds : 0.0;
		bRunning = true;
	}

	void Stop()
	{
		bRunning = false;
		StartTimeSeconds = 0.0;
	}

	bool IsRunning() const
	{
		return bRunning;
	}

	/** Seconds since Start; 0 when not running. Never negative. */
	double ElapsedAt(double NowSeconds) const
	{
		if (!bRunning || !FMath::IsFinite(NowSeconds))
		{
			return 0.0;
		}
		return FMath::Max(0.0, NowSeconds - StartTimeSeconds);
	}

private:
	double StartTimeSeconds = 0.0;
	bool bRunning = false;
};
