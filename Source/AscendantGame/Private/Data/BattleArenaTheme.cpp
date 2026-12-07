#include "Data/BattleArenaTheme.h"
#include "Data/CombatantAnimSet.h"

void UBattleArenaTheme::SetMeshes(
	UStaticMesh* InDais,
	UStaticMesh* InRuneRing,
	UStaticMesh* InColumn,
	UStaticMesh* InBrokenArch,
	UStaticMesh* InBalustrade,
	UStaticMesh* InBrazier,
	UStaticMesh* InMonolith)
{
	DaisMesh = TSoftObjectPtr<UStaticMesh>(InDais);
	RuneRingMesh = TSoftObjectPtr<UStaticMesh>(InRuneRing);
	ColumnMesh = TSoftObjectPtr<UStaticMesh>(InColumn);
	BrokenArchMesh = TSoftObjectPtr<UStaticMesh>(InBrokenArch);
	BalustradeMesh = TSoftObjectPtr<UStaticMesh>(InBalustrade);
	BrazierMesh = TSoftObjectPtr<UStaticMesh>(InBrazier);
	MonolithMesh = TSoftObjectPtr<UStaticMesh>(InMonolith);
}

void UBattleArenaTheme::SetMaterials(
	UMaterialInterface* InStone,
	UMaterialInterface* InTrim,
	UMaterialInterface* InRuneEmissive)
{
	StoneMaterial = TSoftObjectPtr<UMaterialInterface>(InStone);
	TrimMaterial = TSoftObjectPtr<UMaterialInterface>(InTrim);
	RuneEmissiveMaterial = TSoftObjectPtr<UMaterialInterface>(InRuneEmissive);
}

UStaticMesh* UBattleArenaTheme::ResolveDaisMesh() const { return AscendantAnimData::ResolveSoftAssetQuietly(DaisMesh); }
UStaticMesh* UBattleArenaTheme::ResolveRuneRingMesh() const { return AscendantAnimData::ResolveSoftAssetQuietly(RuneRingMesh); }
UStaticMesh* UBattleArenaTheme::ResolveColumnMesh() const { return AscendantAnimData::ResolveSoftAssetQuietly(ColumnMesh); }
UStaticMesh* UBattleArenaTheme::ResolveBrokenArchMesh() const { return AscendantAnimData::ResolveSoftAssetQuietly(BrokenArchMesh); }
UStaticMesh* UBattleArenaTheme::ResolveBalustradeMesh() const { return AscendantAnimData::ResolveSoftAssetQuietly(BalustradeMesh); }
UStaticMesh* UBattleArenaTheme::ResolveBrazierMesh() const { return AscendantAnimData::ResolveSoftAssetQuietly(BrazierMesh); }
UStaticMesh* UBattleArenaTheme::ResolveMonolithMesh() const { return AscendantAnimData::ResolveSoftAssetQuietly(MonolithMesh); }

UMaterialInterface* UBattleArenaTheme::ResolveStoneMaterial() const { return AscendantAnimData::ResolveSoftAssetQuietly(StoneMaterial); }
UMaterialInterface* UBattleArenaTheme::ResolveTrimMaterial() const { return AscendantAnimData::ResolveSoftAssetQuietly(TrimMaterial); }
UMaterialInterface* UBattleArenaTheme::ResolveRuneEmissiveMaterial() const { return AscendantAnimData::ResolveSoftAssetQuietly(RuneEmissiveMaterial); }

void UBattleArenaTheme::CollectPreloadedAssets(TArray<TObjectPtr<UObject>>& OutAssets) const
{
	auto AddIfValid = [&OutAssets](UObject* Obj)
	{
		if (Obj)
		{
			OutAssets.AddUnique(Obj);
		}
	};
	AddIfValid(ResolveDaisMesh());
	AddIfValid(ResolveRuneRingMesh());
	AddIfValid(ResolveColumnMesh());
	AddIfValid(ResolveBrokenArchMesh());
	AddIfValid(ResolveBalustradeMesh());
	AddIfValid(ResolveBrazierMesh());
	AddIfValid(ResolveMonolithMesh());
	AddIfValid(ResolveStoneMaterial());
	AddIfValid(ResolveTrimMaterial());
	AddIfValid(ResolveRuneEmissiveMaterial());
}
