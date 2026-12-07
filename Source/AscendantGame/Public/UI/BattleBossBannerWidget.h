#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "BattleElements.h"
#include "BattleBossBannerWidget.generated.h"

class UBorder;
class UProgressBar;
class UTextBlock;

/**
 * Pure C++ top-center boss health, phase/element badge, and telegraphed Sovereign Judgment warning banner.
 */
UCLASS()
class ASCENDANTGAME_API UBattleBossBannerWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual bool Initialize() override;

	void RefreshBossBanner(
		const FText& InBossName,
		int32 InPhaseNumber,
		EBattleElement InElement,
		int32 InHP,
		int32 InMaxHP,
		bool bInWindupActive);

	FText GetBossNameText() const;
	FText GetPhaseBadgeText() const;
	FText GetHPText() const;
	bool IsWarningVisible() const;
	FText GetWarningText() const;

protected:
	virtual void NativeOnInitialized() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UBorder> CardBorder;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> BossNameText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PhaseBadgeText;

	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> HPBar;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HPValueText;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> WarningBorder;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> WarningText;
};
