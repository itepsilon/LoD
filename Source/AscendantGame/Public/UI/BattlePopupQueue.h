#pragma once

#include "CoreMinimal.h"

enum class EBattlePopupStyle : uint8
{
	Damage,
	Heal,
	Perfect,
	Good,
	Miss,
	Counter,
	DialHit,
	Mastery,
	PowerUp,
	Weak,
	Resist,
	Status
};

struct FBattlePopup
{
	FText Text;
	FVector WorldLocation = FVector::ZeroVector;
	EBattlePopupStyle Style = EBattlePopupStyle::Damage;
	float Age = 0.0f;
	float Lifetime = 1.0f;
};

class ASCENDANTGAME_API FBattlePopupQueue
{
public:
	static constexpr int32 MaxPopups = 24;

	void Add(const FText& Text, const FVector& WorldLocation, EBattlePopupStyle Style);
	void Tick(float DeltaSeconds);
	const TArray<FBattlePopup>& GetPopups() const { return Popups; }

	static float RiseOffset(const FBattlePopup& Popup);
	static float Opacity(const FBattlePopup& Popup);

private:
	static float LifetimeForStyle(EBattlePopupStyle Style);

	TArray<FBattlePopup> Popups;
};
