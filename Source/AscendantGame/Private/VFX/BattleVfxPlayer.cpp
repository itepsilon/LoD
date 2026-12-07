#include "VFX/BattleVfxPlayer.h"
#include "Arena/BattleCombatantActor.h"
#include "Data/BattleDefinitions.h"
#include "Engine/World.h"
#include "Misc/App.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraTypes.h"

void UBattleVfxPlayer::InitializeForEncounter(UWorld* InWorld, const UBattleEncounterDefinition* InEncounter)
{
	CachedWorld = InWorld;
	PreloadedSystems.Reset();
	CombatantOverrides.Reset();
	TriggeredBurstCounts.Reset();

	int32 TotalCombatants = 0;
	if (InEncounter)
	{
		ActiveTheme = InEncounter->ResolveJuiceTheme();
		if (ActiveTheme)
		{
			ActiveTheme->PreloadAll();
			for (const TPair<EBattleVfxCue, TSoftObjectPtr<UNiagaraSystem>>& Pair : ActiveTheme->Effects)
			{
				if (UNiagaraSystem* System = ActiveTheme->ResolveEffect(Pair.Key))
				{
					PreloadedSystems.AddUnique(System);
				}
			}
		}

		for (const UCombatantDefinition* HeroDef : InEncounter->Party)
		{
			if (HeroDef)
			{
				HeroDef->JuiceOverrides.Preload();
				if (UNiagaraSystem* OverrideVfx = HeroDef->JuiceOverrides.ResolveHitVfx())
				{
					PreloadedSystems.AddUnique(OverrideVfx);
				}
				CombatantOverrides.Add(HeroDef->JuiceOverrides);
				++TotalCombatants;
			}
		}
		for (const UEnemyDefinition* EnemyDef : InEncounter->Enemies)
		{
			if (EnemyDef)
			{
				EnemyDef->JuiceOverrides.Preload();
				if (UNiagaraSystem* OverrideVfx = EnemyDef->JuiceOverrides.ResolveHitVfx())
				{
					PreloadedSystems.AddUnique(OverrideVfx);
				}
				CombatantOverrides.Add(EnemyDef->JuiceOverrides);
				++TotalCombatants;
			}
		}
	}
	else
	{
		ActiveTheme = nullptr;
	}

	Planner.Reset(TotalCombatants);
}

void UBattleVfxPlayer::Shutdown(TConstArrayView<TObjectPtr<ABattleCombatantActor>> InCombatantActors)
{
	for (const TObjectPtr<ABattleCombatantActor>& Actor : InCombatantActors)
	{
		if (IsValid(Actor))
		{
			Actor->ClearAllAuraEffects();
		}
	}
	ActiveTheme = nullptr;
	PreloadedSystems.Reset();
	CombatantOverrides.Reset();
	Planner.Reset();
}

bool UBattleVfxPlayer::CanSpawnNiagara() const
{
	return FApp::CanEverRender() && CachedWorld.IsValid();
}

UNiagaraSystem* UBattleVfxPlayer::ResolveSystemForBurst(const FBattleVfxSpawnRequest& InRequest) const
{
	if (InRequest.bAllowHitVfxOverride && CombatantOverrides.IsValidIndex(InRequest.TargetCombatant))
	{
		if (UNiagaraSystem* OverrideVfx = CombatantOverrides[InRequest.TargetCombatant].ResolveHitVfx())
		{
			return OverrideVfx;
		}
	}
	return ActiveTheme ? ActiveTheme->ResolveEffect(InRequest.Cue) : nullptr;
}

void UBattleVfxPlayer::ApplyTintIfSupported(UNiagaraComponent* InComponent, const FLinearColor& InTint)
{
	if (!InComponent)
	{
		return;
	}
	static const FName UserTintParam(TEXT("User.Tint"));
	const FNiagaraVariableBase TintVar(FNiagaraTypeDefinition::GetColorDef(), UserTintParam);
	if (InComponent->GetOverrideParameters().FindParameterOffset(TintVar) != nullptr)
	{
		InComponent->SetVariableLinearColor(UserTintParam, InTint);
	}
}

void UBattleVfxPlayer::HandleBattleEvent(
	const FBattleEvent& InEvent,
	const FBattleSimulation& InSim,
	TConstArrayView<TObjectPtr<ABattleCombatantActor>> InCombatantActors)
{
	ScratchAnchors.SetNum(InCombatantActors.Num());
	for (int32 Idx = 0; Idx < InCombatantActors.Num(); ++Idx)
	{
		if (const ABattleCombatantActor* Actor = InCombatantActors[Idx].Get())
		{
			ScratchAnchors[Idx].BaseLocation = Actor->GetActorLocation();
			ScratchAnchors[Idx].FocusLocation = Actor->GetFocusLocation();
			ScratchAnchors[Idx].BaseTint = Actor->GetBaseTint();
		}
		else
		{
			ScratchAnchors[Idx] = FBattleVfxCombatantAnchor();
		}
	}

	ScratchBursts.Reset();
	ScratchAuraChanges.Reset();
	Planner.PlanForEvent(InEvent, InSim, ScratchAnchors, ScratchBursts, ScratchAuraChanges);

	UWorld* World = CachedWorld.Get();
	const bool bCanSpawn = CanSpawnNiagara();

	for (const FBattleVfxSpawnRequest& Burst : ScratchBursts)
	{
		TriggeredBurstCounts.FindOrAdd(Burst.Cue) += 1;
		if (!bCanSpawn)
		{
			continue;
		}
		UNiagaraSystem* System = ResolveSystemForBurst(Burst);
		if (!System)
		{
			continue;
		}

		UNiagaraComponent* Comp = UNiagaraFunctionLibrary::SpawnSystemAtLocation(
			World,
			System,
			Burst.Location,
			Burst.Rotation,
			FVector(Burst.Scale),
			/*bAutoDestroy=*/true,
			/*bAutoActivate=*/true,
			ENCPoolMethod::AutoRelease,
			/*bPreCullCheck=*/true);
		ApplyTintIfSupported(Comp, Burst.Tint);
	}

	for (const FBattleAuraChange& Aura : ScratchAuraChanges)
	{
		if (!InCombatantActors.IsValidIndex(Aura.CombatantIndex))
		{
			continue;
		}
		ABattleCombatantActor* Actor = InCombatantActors[Aura.CombatantIndex].Get();
		if (!IsValid(Actor))
		{
			continue;
		}

		if (Aura.bActive)
		{
			UNiagaraSystem* AuraSystem = ActiveTheme ? ActiveTheme->ResolveEffect(Aura.AuraCue) : nullptr;
			Actor->SetAuraEffect(Aura.AuraCue, AuraSystem, Aura.Tint);
		}
		else
		{
			Actor->ClearAuraEffect(Aura.AuraCue);
		}
	}
}

int32 UBattleVfxPlayer::GetTriggeredBurstCount(EBattleVfxCue InCue) const
{
	const int32* Found = TriggeredBurstCounts.Find(InCue);
	return Found ? *Found : 0;
}

bool UBattleVfxPlayer::IsAuraActive(int32 InCombatantIndex, EBattleVfxCue InAuraCue) const
{
	return Planner.IsAuraActive(InCombatantIndex, InAuraCue);
}
