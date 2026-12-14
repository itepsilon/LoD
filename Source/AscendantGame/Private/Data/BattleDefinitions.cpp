#include "Data/BattleDefinitions.h"
#include "Data/BattleSetupBuilder.h"
#include "BattleSetupValidator.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

EBattleElement BattleElementToCore(EBattleElementType InElement)
{
	switch (InElement)
	{
	case EBattleElementType::None:
		return EBattleElement::None;
	case EBattleElementType::Ember:
		return EBattleElement::Ember;
	case EBattleElementType::Gale:
		return EBattleElement::Gale;
	case EBattleElementType::Stone:
		return EBattleElement::Stone;
	case EBattleElementType::Astral:
		return EBattleElement::Astral;
	case EBattleElementType::Eclipse:
		return EBattleElement::Eclipse;
	}
	return EBattleElement::None;
}

EBattleSpellTarget BattleSpellTargetToCore(EBattleSpellTargetType InTarget)
{
	switch (InTarget)
	{
	case EBattleSpellTargetType::SingleEnemy:
		return EBattleSpellTarget::SingleEnemy;
	case EBattleSpellTargetType::AllEnemies:
		return EBattleSpellTarget::AllEnemies;
	case EBattleSpellTargetType::SingleAlly:
		return EBattleSpellTarget::SingleAlly;
	case EBattleSpellTargetType::AllAllies:
		return EBattleSpellTarget::AllAllies;
	}
	return EBattleSpellTarget::SingleEnemy;
}

EBattleStatus BattleStatusToCore(EBattleStatusType InStatus)
{
	switch (InStatus)
	{
	case EBattleStatusType::None:
		return EBattleStatus::None;
	case EBattleStatusType::Burn:
		return EBattleStatus::Burn;
	case EBattleStatusType::Barrier:
		return EBattleStatus::Barrier;
	case EBattleStatusType::Sunder:
		return EBattleStatus::Sunder;
	case EBattleStatusType::Haste:
		return EBattleStatus::Haste;
	}
	return EBattleStatus::None;
}

FBeatDefinition FBeatSpec::ToCore() const
{
	FBeatDefinition Core;
	Core.TargetTime = TargetTime;
	Core.PerfectWindow = PerfectWindow;
	Core.GoodWindow = GoodWindow;
	Core.DamageMultiplier = DamageMultiplier;
	Core.SpiritGain = SpiritGain;
	Core.AnimCueTag = BattleAnimCueToTag(AnimCue);
	return Core;
}

FAscendedStrikeDefinition FAscendedStrikeSpec::ToCore() const
{
	FAscendedStrikeDefinition Core;
	Core.SweepPeriod = SweepPeriod;
	Core.Zones.Reserve(Zones.Num());
	for (const FDialZoneSpec& ZoneSpec : Zones)
	{
		FDialZone& Zone = Core.Zones.AddDefaulted_GetRef();
		Zone.Start = ZoneSpec.Start;
		Zone.End = ZoneSpec.End;
	}
	Core.MaxPresses = MaxPresses;
	Core.MoveMultiplier = MoveMultiplier;
	return Core;
}

FChainStrikeDefinition UChainStrikeDefinition::ToCore() const
{
	FChainStrikeDefinition Core;
	Core.Id = ChainId.IsNone() ? GetFName() : ChainId;
	Core.Beats.Reserve(Beats.Num());
	for (const FBeatSpec& BeatSpec : Beats)
	{
		Core.Beats.Add(BeatSpec.ToCore());
	}
	return Core;
}

FBattleSpellSpec UBattleSpellDefinition::ToCore() const
{
	FBattleSpellSpec Core;
	Core.Id = EffectiveId();
	Core.Element = BattleElementToCore(Element);
	Core.Target = BattleSpellTargetToCore(Target);
	Core.MPCost = MPCost;
	Core.DamageMultiplier = DamageMultiplier;
	Core.HealAmount = HealAmount;
	Core.InflictStatus = BattleStatusToCore(InflictStatus);
	Core.StatusTurns = StatusTurns;
	return Core;
}

namespace
{
	void AssignVisualWeapon(
		FCombatantVisualSpec& InVisual,
		UStaticMesh* InWeaponMesh,
		FName InSocketName,
		const FTransform& InRelativeTransform,
		const FLinearColor& InWeaponTint)
	{
		InVisual.WeaponMesh = TSoftObjectPtr<UStaticMesh>(InWeaponMesh);
		InVisual.WeaponSocketName = InSocketName;
		InVisual.WeaponRelativeTransform = InRelativeTransform;
		InVisual.WeaponTint = InWeaponTint;
	}
}

UCombatantAnimSet* FCombatantVisualSpec::ResolveAnimSet() const
{
	return AscendantAnimData::ResolveSoftAssetQuietly(AnimSet);
}

USkeletalMesh* FCombatantVisualSpec::ResolveSkeletalMesh() const
{
	return AscendantAnimData::ResolveSoftAssetQuietly(SkeletalMesh);
}

UAnimSequence* FCombatantVisualSpec::ResolveIdleAnimation() const
{
	return AscendantAnimData::ResolveSoftAssetQuietly(IdleAnimation);
}

UStaticMesh* FCombatantVisualSpec::ResolveWeaponMesh() const
{
	return AscendantAnimData::ResolveSoftAssetQuietly(WeaponMesh);
}

const UChainStrikeDefinition* UCombatantDefinition::GetEquippedChainStrike() const
{
	return ChainStrikes.IsValidIndex(EquippedChainStrike) ? ChainStrikes[EquippedChainStrike].Get() : nullptr;
}

void UCombatantDefinition::SetAscendSequenceOverride(ULevelSequence* InSequence)
{
	AscendSequenceOverride = TSoftObjectPtr<ULevelSequence>(InSequence);
}

ULevelSequence* UCombatantDefinition::ResolveAscendSequence() const
{
	return AscendantAnimData::ResolveSoftAssetQuietly(AscendSequenceOverride);
}

void UCombatantDefinition::SetVisualAnimSet(UCombatantAnimSet* InAnimSet)
{
	Visual.AnimSet = TSoftObjectPtr<UCombatantAnimSet>(InAnimSet);
}

void UCombatantDefinition::SetVisualWeapon(
	UStaticMesh* InWeaponMesh,
	FName InSocketName,
	const FTransform& InRelativeTransform,
	const FLinearColor& InWeaponTint)
{
	AssignVisualWeapon(Visual, InWeaponMesh, InSocketName, InRelativeTransform, InWeaponTint);
}

void UCombatantDefinition::SetVisualUseAuthoredMeshMaterials(bool bInUseAuthored)
{
	Visual.bUseAuthoredMeshMaterials = bInUseAuthored;
}

FBossPhaseSpec FBossPhaseSpecDef::ToCore() const
{
	FBossPhaseSpec Core;
	Core.MaxHPPercentThreshold = MaxHPPercentThreshold;
	Core.Element = BattleElementToCore(Element);
	Core.Behavior.BasicWeight = BasicWeight;
	Core.Behavior.StrongWeight = StrongWeight;
	Core.Behavior.BuffWeight = BuffWeight;
	Core.Behavior.CounterChance = CounterChance;
	Core.JudgmentWeight = JudgmentWeight;
	Core.StrongAttackStatus = BattleStatusToCore(StrongAttackStatus);
	Core.BonusAttack = BonusAttack;
	Core.BonusSpeed = BonusSpeed;
	return Core;
}

void UEnemyDefinition::ClearBossPhases()
{
	BossPhases.Reset();
}

void UEnemyDefinition::AddBossPhase(
	float InMaxHPPercentThreshold,
	EBattleElementType InElement,
	float InBasicWeight,
	float InStrongWeight,
	float InBuffWeight,
	float InJudgmentWeight,
	float InCounterChance,
	EBattleStatusType InStrongAttackStatus,
	int32 InBonusAttack,
	int32 InBonusSpeed)
{
	FBossPhaseSpecDef& Phase = BossPhases.AddDefaulted_GetRef();
	Phase.MaxHPPercentThreshold = InMaxHPPercentThreshold;
	Phase.Element = InElement;
	Phase.BasicWeight = InBasicWeight;
	Phase.StrongWeight = InStrongWeight;
	Phase.BuffWeight = InBuffWeight;
	Phase.JudgmentWeight = InJudgmentWeight;
	Phase.CounterChance = InCounterChance;
	Phase.StrongAttackStatus = InStrongAttackStatus;
	Phase.BonusAttack = InBonusAttack;
	Phase.BonusSpeed = InBonusSpeed;
}

void UEnemyDefinition::SetBossJudgment(float InDamageMultiplier, int32 InCooldownTurns)
{
	JudgmentDamageMultiplier = InDamageMultiplier;
	JudgmentCooldownTurns = InCooldownTurns;
}

void UEnemyDefinition::SetVisualAnimSet(UCombatantAnimSet* InAnimSet)
{
	Visual.AnimSet = TSoftObjectPtr<UCombatantAnimSet>(InAnimSet);
}

void UEnemyDefinition::SetVisualWeapon(
	UStaticMesh* InWeaponMesh,
	FName InSocketName,
	const FTransform& InRelativeTransform,
	const FLinearColor& InWeaponTint)
{
	AssignVisualWeapon(Visual, InWeaponMesh, InSocketName, InRelativeTransform, InWeaponTint);
}

void UBattleEncounterDefinition::SetJuiceTheme(UBattleJuiceTheme* InTheme)
{
	JuiceTheme = TSoftObjectPtr<UBattleJuiceTheme>(InTheme);
}

UBattleJuiceTheme* UBattleEncounterDefinition::ResolveJuiceTheme() const
{
	return AscendantAnimData::ResolveSoftAssetQuietly(JuiceTheme);
}

void UBattleEncounterDefinition::SetArenaTheme(UBattleArenaTheme* InArenaTheme)
{
	ArenaTheme = TSoftObjectPtr<UBattleArenaTheme>(InArenaTheme);
}

UBattleArenaTheme* UBattleEncounterDefinition::ResolveArenaTheme() const
{
	return AscendantAnimData::ResolveSoftAssetQuietly(ArenaTheme);
}

#if WITH_EDITOR

namespace
{
	FCombatantSetup MakeDummyEnemyForValidation()
	{
		FCombatantSetup DummyEnemy;
		DummyEnemy.Id = FName(TEXT("ValidationEnemy"));
		DummyEnemy.Side = EBattleSide::Enemy;
		DummyEnemy.Stats.MaxHP = 100;
		DummyEnemy.Stats.Attack = 10;
		DummyEnemy.Stats.Defense = 5;
		DummyEnemy.Stats.Speed = 5;
		DummyEnemy.Behavior.BasicWeight = 1.0f;
		return DummyEnemy;
	}

	FCombatantSetup MakeDummyHeroForValidation()
	{
		FCombatantSetup DummyHero;
		DummyHero.Id = FName(TEXT("ValidationHero"));
		DummyHero.Side = EBattleSide::Party;
		DummyHero.Stats.MaxHP = 100;
		DummyHero.Stats.Attack = 20;
		DummyHero.Stats.Defense = 5;
		DummyHero.Stats.Speed = 10;
		DummyHero.ChainStrike.Id = FName(TEXT("ValidationChain"));
		FBeatDefinition& Beat = DummyHero.ChainStrike.Beats.AddDefaulted_GetRef();
		Beat.TargetTime = 0.8;
		Beat.PerfectWindow = 0.05;
		Beat.GoodWindow = 0.12;
		Beat.DamageMultiplier = 1.0f;
		Beat.SpiritGain = 10;
		DummyHero.AscendedStrike.SweepPeriod = 1.0;
		DummyHero.AscendedStrike.Zones.Add(FDialZone{ 0.2f, 0.3f });
		DummyHero.AscendedStrike.MaxPresses = 3;
		DummyHero.AscendedStrike.MoveMultiplier = 0.8f;
		return DummyHero;
	}

	void AddDiagnostics(FDataValidationContext& Context, const TArray<FString>& Errors, EDataValidationResult& InOutResult)
	{
		for (const FString& Error : Errors)
		{
			Context.AddError(FText::FromString(Error));
			InOutResult = EDataValidationResult::Invalid;
		}
	}
}

EDataValidationResult UChainStrikeDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = CombineDataValidationResults(Super::IsDataValid(Context), EDataValidationResult::Valid);
	if (DisplayName.IsEmpty())
	{
		Context.AddError(FText::FromString(TEXT("DisplayName must not be empty")));
		Result = EDataValidationResult::Invalid;
	}

	FBattleSetup ValidationSetup;
	FCombatantSetup Hero = MakeDummyHeroForValidation();
	Hero.ChainStrike = ToCore();
	ValidationSetup.Combatants.Add(Hero);
	ValidationSetup.Combatants.Add(MakeDummyEnemyForValidation());
	ValidationSetup.Settings.bTimingAssist = true;

	TArray<FString> Errors;
	FBattleSetupValidator::Validate(ValidationSetup, Errors);
	AddDiagnostics(Context, Errors, Result);
	return Result;
}

EDataValidationResult UBattleSpellDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = CombineDataValidationResults(Super::IsDataValid(Context), EDataValidationResult::Valid);
	if (DisplayName.IsEmpty())
	{
		Context.AddError(FText::FromString(TEXT("DisplayName must not be empty")));
		Result = EDataValidationResult::Invalid;
	}

	FBattleSetup ValidationSetup;
	FCombatantSetup Hero = MakeDummyHeroForValidation();
	Hero.Spells.Add(ToCore());
	ValidationSetup.Combatants.Add(Hero);
	ValidationSetup.Combatants.Add(MakeDummyEnemyForValidation());

	TArray<FString> Errors;
	FBattleSetupValidator::Validate(ValidationSetup, Errors);
	AddDiagnostics(Context, Errors, Result);
	return Result;
}

EDataValidationResult UCombatantDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = CombineDataValidationResults(Super::IsDataValid(Context), EDataValidationResult::Valid);
	if (DisplayName.IsEmpty())
	{
		Context.AddError(FText::FromString(TEXT("DisplayName must not be empty")));
		Result = EDataValidationResult::Invalid;
	}
	if (!GetEquippedChainStrike())
	{
		Context.AddError(FText::FromString(TEXT("EquippedChainStrike must reference a valid UChainStrikeDefinition")));
		Result = EDataValidationResult::Invalid;
	}
	for (int32 ChainIndex = 0; ChainIndex < ChainStrikes.Num(); ++ChainIndex)
	{
		if (!ChainStrikes[ChainIndex])
		{
			Context.AddError(FText::FromString(FString::Printf(TEXT("ChainStrikes[%d] is null"), ChainIndex)));
			Result = EDataValidationResult::Invalid;
		}
	}
	for (int32 SpellIndex = 0; SpellIndex < Spells.Num(); ++SpellIndex)
	{
		if (!Spells[SpellIndex])
		{
			Context.AddError(FText::FromString(FString::Printf(TEXT("Spells[%d] is null"), SpellIndex)));
			Result = EDataValidationResult::Invalid;
		}
	}
	if (Result == EDataValidationResult::Invalid)
	{
		return Result;
	}

	FBattleSetup ValidationSetup;
	ValidationSetup.Combatants.Add(FBattleSetupBuilder::MakeHeroSetup(*this));
	ValidationSetup.Combatants.Add(MakeDummyEnemyForValidation());
	ValidationSetup.Settings.bTimingAssist = true;

	TArray<FString> Errors;
	FBattleSetupValidator::Validate(ValidationSetup, Errors);
	AddDiagnostics(Context, Errors, Result);
	return Result;
}

EDataValidationResult UEnemyDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = CombineDataValidationResults(Super::IsDataValid(Context), EDataValidationResult::Valid);
	if (DisplayName.IsEmpty())
	{
		Context.AddError(FText::FromString(TEXT("DisplayName must not be empty")));
		Result = EDataValidationResult::Invalid;
	}

	FBattleSetup ValidationSetup;
	ValidationSetup.Combatants.Add(MakeDummyHeroForValidation());
	ValidationSetup.Combatants.Add(FBattleSetupBuilder::MakeEnemySetup(*this));

	TArray<FString> Errors;
	FBattleSetupValidator::Validate(ValidationSetup, Errors);
	AddDiagnostics(Context, Errors, Result);
	return Result;
}

EDataValidationResult UBattleEncounterDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = CombineDataValidationResults(Super::IsDataValid(Context), EDataValidationResult::Valid);
	FBattleSetup BuiltSetup;
	TArray<FString> Errors;
	if (!FBattleSetupBuilder::Build(*this, FBattleSettings(), BuiltSetup, Errors))
	{
		AddDiagnostics(Context, Errors, Result);
	}
	return Result;
}

#endif
