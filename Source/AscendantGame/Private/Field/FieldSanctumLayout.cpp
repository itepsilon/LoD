#include "Field/FieldSanctumLayout.h"

FFieldSanctumPlacement FFieldSanctumLayout::BuildSanctumApproach()
{
	FFieldSanctumPlacement Out;

	// 1. Zones along +X promenade
	Out.Zones = {
		{ TEXT("SanctuaryForecourt"), TEXT("Field_Zone_Forecourt"), -1000.0, 2200.0, 0.0, false, INDEX_NONE, 0.0f },
		{ TEXT("OuterSteps"), TEXT("Field_Zone_OuterSteps"), 2200.0, 6800.0, 240.0, true, 0, 2800.0f },
		{ TEXT("ShatteredColonnade"), TEXT("Field_Zone_Colonnade"), 6800.0, 10800.0, 480.0, true, 1, 2400.0f },
		{ TEXT("InnerSanctumDais"), TEXT("Field_Zone_InnerDais"), 10800.0, 15000.0, 480.0, true, 2, 2400.0f }
	};

	// 2. Modular Walkways (base SM_Field_Walkway is 1200x1200x80 with Z=0 top surface)
	// Forecourt (X = -600 .. 2200, width 2200)
	Out.Walkways.Add(FTransform(FRotator::ZeroRotator, FVector(100.0, 0.0, 0.0), FVector(1.17f, 1.85f, 1.0f)));
	Out.Walkways.Add(FTransform(FRotator::ZeroRotator, FVector(1500.0, 0.0, 0.0), FVector(1.17f, 1.85f, 1.0f)));

	// Staircase 1 (SM_Field_Staircase is 960x1200x240, origin at bottom-start X=0..960, Z=0..240)
	Out.Staircases.Add(FTransform(FRotator::ZeroRotator, FVector(2200.0, 0.0, 0.0), FVector(1.0f, 1.15f, 1.0f)));

	// Outer Steps terrace (X = 3160 .. 6800, Z = 240)
	Out.Walkways.Add(FTransform(FRotator::ZeroRotator, FVector(3760.0, 0.0, 240.0), FVector(1.02f, 1.68f, 1.0f)));
	Out.Walkways.Add(FTransform(FRotator::ZeroRotator, FVector(4980.0, 0.0, 240.0), FVector(1.02f, 1.68f, 1.0f)));
	Out.Walkways.Add(FTransform(FRotator::ZeroRotator, FVector(6200.0, 0.0, 240.0), FVector(1.02f, 1.68f, 1.0f)));
	// Reliquary 2 side alcove (+Y wing at X=4900)
	Out.Walkways.Add(FTransform(FRotator::ZeroRotator, FVector(4900.0, 1100.0, 240.0), FVector(0.70f, 0.60f, 1.0f)));

	// Staircase 2 (X = 6800 .. 7760, Z = 240 -> 480)
	Out.Staircases.Add(FTransform(FRotator::ZeroRotator, FVector(6800.0, 0.0, 240.0), FVector(1.0f, 1.15f, 1.0f)));

	// Shattered Colonnade bridge (X = 7760 .. 10960, Z = 480)
	Out.Walkways.Add(FTransform(FRotator::ZeroRotator, FVector(8360.0, 0.0, 480.0), FVector(1.02f, 1.35f, 1.0f)));
	Out.Walkways.Add(FTransform(FRotator::ZeroRotator, FVector(9560.0, 0.0, 480.0), FVector(1.02f, 1.35f, 1.0f)));
	Out.Walkways.Add(FTransform(FRotator::ZeroRotator, FVector(10560.0, 0.0, 480.0), FVector(0.75f, 1.35f, 1.0f)));
	// Reliquary 3 side overlook (-Y wing at X=9300)
	Out.Walkways.Add(FTransform(FRotator::ZeroRotator, FVector(9300.0, -1040.0, 480.0), FVector(0.70f, 0.60f, 1.0f)));

	// Inner Sanctum Dais (reuses SM_Arena_Dais + SM_Arena_RuneRing centered at X=12200, Z=480)
	Out.InnerDaisTransform = FTransform(FRotator::ZeroRotator, FVector(12200.0, 0.0, 480.0), FVector(1.0f, 1.0f, 1.0f));
	Out.InnerRuneRingTransform = FTransform(FRotator::ZeroRotator, FVector(12200.0, 0.0, 480.0), FVector(1.0f, 1.0f, 1.0f));

	// 3. Architectural colonnade framing (columns, broken arches, balustrades, braziers, monoliths)
	auto AddFlankingPair = [](TArray<FTransform>& Target, double X, double HalfY, double Z, double Scale = 1.0)
	{
		Target.Add(FTransform(FRotator(0.0, 0.0, 0.0), FVector(X, -HalfY, Z), FVector(Scale)));
		Target.Add(FTransform(FRotator(0.0, 180.0, 0.0), FVector(X, HalfY, Z), FVector(Scale)));
	};

	// Forecourt columns, braziers & entry broken arch
	AddFlankingPair(Out.Columns, 200.0, 960.0, 0.0, 1.0);
	AddFlankingPair(Out.Columns, 1100.0, 960.0, 0.0, 1.0);
	AddFlankingPair(Out.Columns, 1950.0, 960.0, 0.0, 1.0);
	AddFlankingPair(Out.Braziers, 620.0, 620.0, 0.0, 1.0);
	AddFlankingPair(Out.Braziers, 1820.0, 620.0, 0.0, 1.0);
	Out.BrokenArches.Add(FTransform(FRotator(0.0, 90.0, 0.0), FVector(2150.0, 0.0, 420.0), FVector(1.25f)));

	// Outer Steps colonnade columns, balustrades & braziers
	for (double X = 3450.0; X <= 6550.0; X += 1000.0)
	{
		AddFlankingPair(Out.Columns, X, 880.0, 240.0, 1.0);
	}
	AddFlankingPair(Out.Braziers, 3600.0, 660.0, 240.0, 1.0);
	AddFlankingPair(Out.Braziers, 6350.0, 660.0, 240.0, 1.0);
	Out.BrokenArches.Add(FTransform(FRotator(0.0, 90.0, 0.0), FVector(6750.0, 0.0, 660.0), FVector(1.20f)));

	// Balustrades along terrace edges (respecting alcove openings)
	for (double X = 200.0; X <= 1850.0; X += 360.0)
	{
		Out.Balustrades.Add(FTransform(FRotator::ZeroRotator, FVector(X, 1040.0, 0.0), FVector(1.0f)));
		if (X < 1050.0 || X > 1650.0)
		{
			Out.Balustrades.Add(FTransform(FRotator::ZeroRotator, FVector(X, -1040.0, 0.0), FVector(1.0f)));
		}
	}
	for (double X = 3450.0; X <= 6450.0; X += 360.0)
	{
		Out.Balustrades.Add(FTransform(FRotator::ZeroRotator, FVector(X, -950.0, 240.0), FVector(1.0f)));
		if (X < 4550.0 || X > 5250.0)
		{
			Out.Balustrades.Add(FTransform(FRotator::ZeroRotator, FVector(X, 950.0, 240.0), FVector(1.0f)));
		}
	}

	// Shattered Colonnade columns, balustrades & braziers
	for (double X = 8050.0; X <= 10450.0; X += 800.0)
	{
		AddFlankingPair(Out.Columns, X, 720.0, 480.0, 1.0);
	}
	AddFlankingPair(Out.Braziers, 8150.0, 540.0, 480.0, 1.0);
	AddFlankingPair(Out.Braziers, 10250.0, 540.0, 480.0, 1.0);
	for (double X = 8050.0; X <= 10350.0; X += 360.0)
	{
		Out.Balustrades.Add(FTransform(FRotator::ZeroRotator, FVector(X, 760.0, 480.0), FVector(1.0f)));
		if (X < 8950.0 || X > 9650.0)
		{
			Out.Balustrades.Add(FTransform(FRotator::ZeroRotator, FVector(X, -760.0, 480.0), FVector(1.0f)));
		}
	}

	// Inner Sanctum Dais perimeter monoliths & braziers (6 floating monoliths around X=12200)
	for (int32 Idx = 0; Idx < 6; ++Idx)
	{
		const double AngleRad = FMath::DegreesToRadians(-135.0 + static_cast<double>(Idx) * 54.0);
		const double Radius = 1480.0;
		const FVector Pos(
			12200.0 + FMath::Cos(AngleRad) * Radius,
			FMath::Sin(AngleRad) * Radius,
			480.0 + 360.0 + ((Idx % 2 == 0) ? 70.0 : -35.0));
		const double YawDeg = FMath::RadiansToDegrees(AngleRad) + 180.0;
		Out.Monoliths.Add(FTransform(FRotator(0.0, YawDeg, 0.0), Pos, FVector(1.15f)));
	}
	AddFlankingPair(Out.Braziers, 11400.0, 760.0, 480.0, 1.0);
	AddFlankingPair(Out.Braziers, 13000.0, 760.0, 480.0, 1.0);

	// 4. Three Supply Reliquaries
	Out.Reliquaries = {
		{
			TEXT("Reliquary_Forecourt"),
			FVector(1350.0, -780.0, 0.0),
			90.0f,
			{ { TEXT("SunleafTonic"), 2 } },
			{}
		},
		{
			TEXT("Reliquary_Colonnade"),
			FVector(4900.0, 880.0, 240.0),
			-90.0f,
			{ { TEXT("CinderDraught"), 2 }, { TEXT("MoondewPhial"), 1 } },
			{ TEXT("StonewardHauberk") }
		},
		{
			TEXT("Reliquary_Overlook"),
			FVector(9300.0, -840.0, 480.0),
			90.0f,
			{ { TEXT("StarwellElixir"), 1 }, { TEXT("DawnsparkBalm"), 1 } },
			{ TEXT("StarweaverCharm") }
		}
	};

	// 5. Four Visible Milestone Guardians (3 patrolling + 1 stationary Inner Dais Apex Boss)
	Out.Guardians = {
		{
			TEXT("Guardian_OuterSteps"),
			TEXT("OuterSteps"),
			0,
			TEXT("/Game/Battle/Enemies/DA_Enemy_HuskSentry.DA_Enemy_HuskSentry"),
			FVector(5100.0, -340.0, 240.0),
			FVector(5100.0, 340.0, 240.0),
			155.0f,
			750.0f,
			190.0f
		},
		{
			TEXT("Guardian_ColonnadeWardens"),
			TEXT("ColonnadeWardens"),
			1,
			TEXT("/Game/Battle/Enemies/DA_Enemy_ObsidianJuggernaut.DA_Enemy_ObsidianJuggernaut"),
			FVector(9150.0, -280.0, 480.0),
			FVector(9150.0, 280.0, 480.0),
			140.0f,
			780.0f,
			200.0f
		},
		{
			TEXT("Guardian_AstralVanguard"),
			TEXT("ShatteredDaisVanguard"),
			2,
			TEXT("/Game/Battle/Enemies/DA_Enemy_AstralArchon.DA_Enemy_AstralArchon"),
			FVector(12200.0, -320.0, 480.0),
			FVector(12200.0, 320.0, 480.0),
			165.0f,
			820.0f,
			210.0f
		},
		{
			TEXT("Guardian_SanctumSovereign"),
			TEXT("SanctumSovereign"),
			3,
			TEXT("/Game/Battle/Enemies/DA_Enemy_SanctumSovereign.DA_Enemy_SanctumSovereign"),
			FVector(13150.0, 0.0, 480.0),
			FVector(13150.0, 0.0, 480.0),
			0.0f,
			0.0f,
			0.0f,
			180.0f
		}
	};

	return Out;
}

int32 FFieldSanctumLayout::FindZoneAtLocation(const FFieldSanctumPlacement& InPlacement, const FVector& InLocation)
{
	for (int32 Idx = 0; Idx < InPlacement.Zones.Num(); ++Idx)
	{
		const FFieldZoneSpec& Zone = InPlacement.Zones[Idx];
		if (InLocation.X >= Zone.MinX && InLocation.X < Zone.MaxX)
		{
			return Idx;
		}
	}
	if (!InPlacement.Zones.IsEmpty())
	{
		return (InLocation.X < InPlacement.Zones[0].MinX) ? 0 : (InPlacement.Zones.Num() - 1);
	}
	return INDEX_NONE;
}

int32 FFieldSanctumLayout::ResolveRoamingEncounterIndex(
	const FCampaignState& InState,
	const TArray<FEncounterCampaignSpec>& InEncounters,
	int32 InDesiredEncounterIndex)
{
	if (InEncounters.IsEmpty())
	{
		return 0;
	}
	const int32 ClampedDesired = FMath::Clamp(InDesiredEncounterIndex, 0, InEncounters.Num() - 1);
	for (int32 Candidate = ClampedDesired; Candidate >= 0; --Candidate)
	{
		if (FBattleProgression::IsEncounterUnlocked(InState, InEncounters, Candidate))
		{
			return Candidate;
		}
	}
	return 0;
}

FName FFieldSanctumLayout::FindGuardianIdForEncounterId(FName InEncounterId)
{
	if (InEncounterId == TEXT("OuterSteps"))
	{
		return TEXT("Guardian_OuterSteps");
	}
	if (InEncounterId == TEXT("ColonnadeWardens"))
	{
		return TEXT("Guardian_ColonnadeWardens");
	}
	if (InEncounterId == TEXT("ShatteredDaisVanguard"))
	{
		return TEXT("Guardian_AstralVanguard");
	}
	if (InEncounterId == TEXT("SanctumSovereign"))
	{
		return TEXT("Guardian_SanctumSovereign");
	}
	return NAME_None;
}

bool FFieldSanctumLayout::IsLocationWithinPlayableBounds(const FVector& InLocation)
{
	if (InLocation.ContainsNaN())
	{
		return false;
	}
	return InLocation.X >= -1000.0 && InLocation.X <= 15000.0
		&& InLocation.Y >= -3000.0 && InLocation.Y <= 3000.0
		&& InLocation.Z >= -200.0 && InLocation.Z <= 1500.0;
}
