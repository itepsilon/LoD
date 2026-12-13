#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimSequence.h"
#include "Animation/BattleAnimInstance.h"
#include "Components/MeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/BattleDefinitions.h"
#include "Data/CombatantAnimSet.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"

namespace FieldActorHelpers
{
	inline FString NormalizeAssetPath(const FString& InPath)
	{
		if (InPath.IsEmpty())
		{
			return FString();
		}
		int32 LastSlash = INDEX_NONE;
		int32 LastDot = INDEX_NONE;
		InPath.FindLastChar(TEXT('/'), LastSlash);
		InPath.FindLastChar(TEXT('.'), LastDot);
		if (LastDot == INDEX_NONE || (LastSlash != INDEX_NONE && LastDot < LastSlash))
		{
			const FString ShortName = FPackageName::GetShortName(InPath);
			return FString::Printf(TEXT("%s.%s"), *InPath, *ShortName);
		}
		return InPath;
	}

	template <typename TAsset>
	inline TAsset* ResolveAssetQuietly(const FString& InObjectPath)
	{
		const FString Normalized = NormalizeAssetPath(InObjectPath);
		if (Normalized.IsEmpty())
		{
			return nullptr;
		}
		return AscendantAnimData::ResolveSoftAssetQuietly(TSoftObjectPtr<TAsset>(FSoftObjectPath(Normalized)));
	}

	template <typename TAsset>
	inline TAsset* ResolveAssetQuietly(const TCHAR* InObjectPath)
	{
		return InObjectPath ? ResolveAssetQuietly<TAsset>(FString(InObjectPath)) : nullptr;
	}

	inline UMaterialInterface* ResolveGreyboxMaterial(UMaterialInterface* FallbackMaterial)
	{
		if (UMaterialInterface* Loaded = ResolveAssetQuietly<UMaterialInterface>(TEXT("/Game/Greybox/M_Greybox.M_Greybox")))
		{
			return Loaded;
		}
		return FallbackMaterial;
	}

	inline UMaterialInterface* ResolveRuneEmissiveMaterial(UMaterialInterface* FallbackMaterial)
	{
		if (UMaterialInterface* RuneMat = ResolveAssetQuietly<UMaterialInterface>(TEXT("/Game/Environment/AstralSanctum/M_Arena_RuneEmissive.M_Arena_RuneEmissive")))
		{
			return RuneMat;
		}
		return ResolveGreyboxMaterial(FallbackMaterial);
	}

	inline void SetDynamicMaterialParams(
		UMaterialInstanceDynamic* InMid,
		const FLinearColor& InBaseColor,
		const FLinearColor& InEmissiveColor,
		float InEmissiveStrength)
	{
		if (!InMid)
		{
			return;
		}
		InMid->SetVectorParameterValue(TEXT("BaseColor"), InBaseColor);
		InMid->SetVectorParameterValue(TEXT("Color"), InBaseColor);
		InMid->SetVectorParameterValue(TEXT("EmissiveColor"), InEmissiveColor);
		InMid->SetScalarParameterValue(TEXT("EmissiveStrength"), InEmissiveStrength);
	}

	inline UMaterialInstanceDynamic* CreateAndAssignMid(
		UObject* InOuter,
		UMeshComponent* InMeshComp,
		int32 InSlotIndex,
		UMaterialInterface* InBaseMaterial)
	{
		if (!InOuter || !InMeshComp || !InBaseMaterial)
		{
			return nullptr;
		}
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(InBaseMaterial, InOuter);
		if (Mid)
		{
			InMeshComp->SetMaterial(InSlotIndex, Mid);
		}
		return Mid;
	}

	inline void PopulateMeshMaterialSlots(
		UObject* InOuter,
		UMeshComponent* InMeshComp,
		UMaterialInterface* InBaseMaterial,
		const FLinearColor& InTint,
		TArray<TObjectPtr<UMaterialInstanceDynamic>>& OutMids)
	{
		if (!InMeshComp || !InBaseMaterial)
		{
			return;
		}
		const int32 NumSlots = FMath::Max(1, InMeshComp->GetNumMaterials());
		for (int32 SlotIdx = 0; SlotIdx < NumSlots; ++SlotIdx)
		{
			if (UMaterialInstanceDynamic* Mid = CreateAndAssignMid(InOuter, InMeshComp, SlotIdx, InBaseMaterial))
			{
				SetDynamicMaterialParams(Mid, InTint, FLinearColor::Black, 0.0f);
				OutMids.Add(Mid);
			}
		}
	}

	inline void PopulateAuthoredMeshMaterialSlots(
		UObject* InOuter,
		UMeshComponent* InMeshComp,
		UMaterialInterface* InFallbackMaterial,
		TArray<TObjectPtr<UMaterialInstanceDynamic>>& OutMids)
	{
		if (!InMeshComp)
		{
			return;
		}
		InMeshComp->EmptyOverrideMaterials();
		const int32 NumSlots = FMath::Max(1, InMeshComp->GetNumMaterials());
		for (int32 SlotIdx = 0; SlotIdx < NumSlots; ++SlotIdx)
		{
			UMaterialInterface* SourceMat = InMeshComp->GetMaterial(SlotIdx);
			if (!SourceMat)
			{
				SourceMat = InFallbackMaterial;
			}
			if (UMaterialInstanceDynamic* Mid = CreateAndAssignMid(InOuter, InMeshComp, SlotIdx, SourceMat))
			{
				Mid->SetScalarParameterValue(TEXT("HitFlashAlpha"), 0.0f);
				Mid->SetVectorParameterValue(TEXT("EmissiveColor"), FLinearColor::Black);
				Mid->SetScalarParameterValue(TEXT("EmissiveStrength"), 0.0f);
				OutMids.Add(Mid);
			}
		}
	}

	inline FName FindBestWeaponSocket(const USkeletalMeshComponent* InSkelComp, FName InPreferredSocket)
	{
		if (!InSkelComp)
		{
			return NAME_None;
		}
		const FName Candidates[] = {
			InPreferredSocket,
			FName(TEXT("WeaponSocket")),
			FName(TEXT("weapon_r")),
			FName(TEXT("hand_r"))
		};
		for (const FName& Candidate : Candidates)
		{
			if (!Candidate.IsNone() && InSkelComp->DoesSocketExist(Candidate))
			{
				return Candidate;
			}
		}
		return NAME_None;
	}

	inline void AttachWeaponMesh(
		UObject* InOuter,
		USkeletalMeshComponent* InSkelComp,
		USceneComponent* InFallbackParent,
		UStaticMeshComponent* InWeaponComp,
		UStaticMesh* InWeaponMesh,
		FName InPreferredSocket,
		const FTransform& InRelativeTransform,
		UMaterialInterface* InBaseMaterial,
		const FLinearColor& InWeaponTint,
		TArray<TObjectPtr<UMaterialInstanceDynamic>>& OutWeaponMids)
	{
		if (!InWeaponComp)
		{
			return;
		}
		OutWeaponMids.Reset();
		if (!InWeaponMesh)
		{
			InWeaponComp->SetStaticMesh(nullptr);
			InWeaponComp->SetVisibility(false);
			return;
		}

		InWeaponComp->SetStaticMesh(InWeaponMesh);
		const FName SocketName = FindBestWeaponSocket(InSkelComp, InPreferredSocket);
		USceneComponent* TargetParent = (!SocketName.IsNone() && InSkelComp) ? static_cast<USceneComponent*>(InSkelComp) : InFallbackParent;
		if (TargetParent)
		{
			InWeaponComp->AttachToComponent(
				TargetParent,
				FAttachmentTransformRules::SnapToTargetNotIncludingScale,
				SocketName);
		}
		InWeaponComp->SetRelativeTransform(InRelativeTransform);
		InWeaponComp->EmptyOverrideMaterials();
		const int32 NumWeaponSlots = FMath::Max(1, InWeaponComp->GetNumMaterials());
		for (int32 SlotIdx = 0; SlotIdx < NumWeaponSlots; ++SlotIdx)
		{
			UMaterialInterface* SourceMat = InWeaponComp->GetMaterial(SlotIdx);
			if (!SourceMat)
			{
				SourceMat = InBaseMaterial;
			}
			if (UMaterialInstanceDynamic* Mid = CreateAndAssignMid(InOuter, InWeaponComp, SlotIdx, SourceMat))
			{
				SetDynamicMaterialParams(Mid, InWeaponTint, FLinearColor::Black, 0.0f);
				OutWeaponMids.Add(Mid);
			}
		}
		InWeaponComp->SetVisibility(true);
	}

	inline UBattleAnimInstance* SetupSkeletalLocomotionRig(
		USkeletalMeshComponent* InSkelComp,
		USkeletalMesh* InSkeletalMesh,
		UCombatantAnimSet* InAnimSet,
		TArray<TObjectPtr<UAnimSequence>>& OutPreloadedClips)
	{
		if (!InSkelComp || !InSkeletalMesh)
		{
			return nullptr;
		}

		InSkelComp->SetSkeletalMeshAsset(InSkeletalMesh);
		InSkelComp->SetVisibility(true);

		if (!InAnimSet)
		{
			return nullptr;
		}

		InAnimSet->CollectPreloadedClips(OutPreloadedClips);
		if (UAnimSequence* IdleSeq = InAnimSet->ResolveClip(EBattleAnimCue::Idle))
		{
			OutPreloadedClips.AddUnique(IdleSeq);
		}
		if (UAnimSequence* RunSeq = InAnimSet->ResolveClip(EBattleAnimCue::RunForward))
		{
			OutPreloadedClips.AddUnique(RunSeq);
		}

		InSkelComp->SetAnimationMode(EAnimationMode::AnimationBlueprint);
		InSkelComp->SetAnimInstanceClass(UBattleAnimInstance::StaticClass());
		InSkelComp->InitAnim(true);
		return Cast<UBattleAnimInstance>(InSkelComp->GetAnimInstance());
	}

	inline void PushLocomotionSequencePose(
		UBattleAnimInstance* InAnimInstance,
		UAnimSequence* InActiveSeq,
		float InActiveTimeSeconds,
		UAnimSequence* InPrevSeq,
		float InPrevTimeSeconds,
		float InBlendAlpha)
	{
		if (!InAnimInstance)
		{
			return;
		}
		UAnimSequence* PrevSeq = (InBlendAlpha < 0.999f) ? InPrevSeq : nullptr;

		FBattleAnimPoseRequest Req;
		Req.ActiveSequence = InActiveSeq;
		Req.ActiveTimeSeconds = InActiveSeq ? FMath::Fmod(FMath::Max(0.0f, InActiveTimeSeconds), FMath::Max(0.01f, InActiveSeq->GetPlayLength())) : 0.0f;
		Req.bActiveLooping = true;
		Req.PreviousSequence = PrevSeq;
		Req.PreviousTimeSeconds = PrevSeq ? FMath::Fmod(FMath::Max(0.0f, InPrevTimeSeconds), FMath::Max(0.01f, PrevSeq->GetPlayLength())) : 0.0f;
		Req.bPreviousLooping = true;
		Req.BlendAlpha = FMath::Clamp(InBlendAlpha, 0.0f, 1.0f);
		InAnimInstance->SetPoseRequest(Req);
	}

	inline void PushLocomotionPose(
		UBattleAnimInstance* InAnimInstance,
		const UCombatantAnimSet* InAnimSet,
		EBattleAnimCue InActiveCue,
		float InActiveTimeSeconds,
		EBattleAnimCue InPrevCue,
		float InPrevTimeSeconds,
		float InBlendAlpha)
	{
		if (!InAnimInstance || !InAnimSet)
		{
			return;
		}
		UAnimSequence* ActiveSeq = InAnimSet->ResolveClip(InActiveCue);
		UAnimSequence* PrevSeq = (InBlendAlpha < 0.999f) ? InAnimSet->ResolveClip(InPrevCue) : nullptr;
		PushLocomotionSequencePose(
			InAnimInstance,
			ActiveSeq,
			InActiveTimeSeconds,
			PrevSeq,
			InPrevTimeSeconds,
			InBlendAlpha);
	}
}
