#include "Field/SelesVillageLayout.h"

#include <cmath>

namespace
{
	struct FVec2DM
	{
		double X;
		double Y;
	};

	struct FBuildingPadM
	{
		double X;
		double Y;
		double Z;
		double RFlat;
		double RBlend;
	};

	struct FPoseSpecCm
	{
		double XCm;
		double YCm;
		double YawDeg;
		double Scale;
	};

	struct FChainLineCm
	{
		double AxCm;
		double AyCm;
		double BxCm;
		double ByCm;
	};

	struct FTreeSpecCm
	{
		double XCm;
		double YCm;
		double Scale;
	};

	// Creek polyline in UE meters (+X North, +Y East), mirrored verbatim from build_seles_world.py
	constexpr FVec2DM GCreekPointsUeM[] = {
		{ 34.0, 42.0 },
		{ 22.0, 36.0 },
		{ 12.0, 36.2 },
		{ 0.0, 25.0 },
		{ -17.5, 21.0 },
		{ -30.0, 12.0 },
		{ -42.0, 4.0 },
		{ -56.0, -4.0 },
	};

	// Building / landmark pads in UE meters: (X, Y, Z, RFlat, RBlend), mirrored verbatim from build_seles_world.py
	constexpr FBuildingPadM GBuildingPadsUeM[] = {
		{ 0.0, 0.0, 0.00, 2.8, 5.2 },        // Central Stone Well
		{ -5.5, -23.5, 0.00, 7.2, 10.2 },    // Mayor Plos & Shana's Manor House
		{ 11.5, -6.5, 0.15, 5.0, 7.6 },      // Intact Cottage 1 (NW-Center)
		{ 23.0, 20.5, 0.10, 5.0, 7.6 },      // Intact Cottage 2 (NE Creek)
		{ 11.5, 27.5, 0.05, 5.0, 6.5 },      // Intact Cottage 3 (East Creek)
		{ -15.5, -4.5, 0.00, 5.0, 7.6 },     // Burned Cottage 1 (SW Square)
		{ 12.5, 9.5, 0.05, 5.0, 7.6 },       // Burned Cottage 2 (NE Square)
		{ -3.5, 17.5, 0.00, 5.0, 7.6 },      // Burned Cottage 3 (East Creek)
		{ 28.5, -29.5, 2.20, 3.6, 5.8 },     // Ancient Gnarled Oak Tree
		{ -23.5, 27.0, 0.15, 3.2, 5.5 },     // SE Splintered Palisade Gate
		{ 38.5, 4.5, 0.60, 3.4, 5.8 },       // North Forest Exit Gate
	};

	double SmoothStep(double Edge0, double Edge1, double Value)
	{
		const double T = FMath::Clamp((Value - Edge0) / (Edge1 - Edge0), 0.0, 1.0);
		return T * T * (3.0 - 2.0 * T);
	}

	double LerpDouble(double A, double B, double T)
	{
		return A + (B - A) * T;
	}

	double DistPointSegment2D(double Px, double Py, double Ax, double Ay, double Bx, double By, double& OutT)
	{
		const double AbX = Bx - Ax;
		const double AbY = By - Ay;
		const double AbLen2 = AbX * AbX + AbY * AbY;
		if (AbLen2 < 1e-12)
		{
			OutT = 0.0;
			return std::hypot(Px - Ax, Py - Ay);
		}
		OutT = FMath::Clamp(((Px - Ax) * AbX + (Py - Ay) * AbY) / AbLen2, 0.0, 1.0);
		const double Dx = Px - (Ax + OutT * AbX);
		const double Dy = Py - (Ay + OutT * AbY);
		return std::hypot(Dx, Dy);
	}

	double DistPolyline2D(double Px, double Py, const FVec2DM* Points, int32 NumPoints)
	{
		double Best = 1e9;
		for (int32 SegIdx = 0; SegIdx < NumPoints - 1; ++SegIdx)
		{
			double UnusedT = 0.0;
			const double Dist = DistPointSegment2D(
				Px, Py,
				Points[SegIdx].X, Points[SegIdx].Y,
				Points[SegIdx + 1].X, Points[SegIdx + 1].Y,
				UnusedT);
			if (Dist < Best)
			{
				Best = Dist;
			}
		}
		return Best;
	}

	double BoxSdf2D(double Px, double Py, double Cx, double Cy, double Hx, double Hy)
	{
		const double Dx = FMath::Abs(Px - Cx) - Hx;
		const double Dy = FMath::Abs(Py - Cy) - Hy;
		const double Ox = FMath::Max(Dx, 0.0);
		const double Oy = FMath::Max(Dy, 0.0);
		return std::hypot(Ox, Oy) + FMath::Min(FMath::Max(Dx, Dy), 0.0);
	}

	FTransform MakeGroundedTransform(double XCm, double YCm, double YawDeg, double UniformScale = 1.0)
	{
		const double ZCm = FSelesVillageLayout::SampleTerrainHeightCm(XCm, YCm);
		return FTransform(FRotator(0.0, YawDeg, 0.0), FVector(XCm, YCm, ZCm), FVector(UniformScale));
	}

	void AppendGroundedPoses(TArray<FTransform>& OutTransforms, const FPoseSpecCm* Specs, int32 Count)
	{
		OutTransforms.Reserve(OutTransforms.Num() + Count);
		for (int32 PoseIdx = 0; PoseIdx < Count; ++PoseIdx)
		{
			const FPoseSpecCm& Spec = Specs[PoseIdx];
			OutTransforms.Add(MakeGroundedTransform(Spec.XCm, Spec.YCm, Spec.YawDeg, Spec.Scale));
		}
	}

	void AppendTreePoses(TArray<FTransform>& OutTransforms, const FTreeSpecCm* Specs, int32 Count, double YawStepDeg)
	{
		OutTransforms.Reserve(OutTransforms.Num() + Count);
		for (int32 TreeIdx = 0; TreeIdx < Count; ++TreeIdx)
		{
			const double YawDeg = std::fmod(static_cast<double>(TreeIdx) * YawStepDeg, 360.0);
			OutTransforms.Add(MakeGroundedTransform(Specs[TreeIdx].XCm, Specs[TreeIdx].YCm, YawDeg, Specs[TreeIdx].Scale));
		}
	}

	void AppendChainSegments(
		TArray<FTransform>& OutTransforms,
		const FChainLineCm* Lines,
		int32 NumLines,
		double SegmentSpacingCm)
	{
		for (int32 LineIdx = 0; LineIdx < NumLines; ++LineIdx)
		{
			const FChainLineCm& Line = Lines[LineIdx];
			const double Dx = Line.BxCm - Line.AxCm;
			const double Dy = Line.ByCm - Line.AyCm;
			const double Dist = std::hypot(Dx, Dy);
			const int32 NumSegments = FMath::Max(1, FMath::RoundToInt32(Dist / SegmentSpacingCm));
			const double YawDeg = FMath::RadiansToDegrees(FMath::Atan2(Dy, Dx));
			for (int32 SegIdx = 0; SegIdx < NumSegments; ++SegIdx)
			{
				const double T = (static_cast<double>(SegIdx) + 0.5) / static_cast<double>(NumSegments);
				OutTransforms.Add(MakeGroundedTransform(LerpDouble(Line.AxCm, Line.BxCm, T), LerpDouble(Line.AyCm, Line.ByCm, T), YawDeg));
			}
		}
	}

	void AddTimberGateWithBlockers(FSelesVillagePlacement& OutPlacement, double XCm, double YCm, double YawDeg)
	{
		const FTransform GateXf = MakeGroundedTransform(XCm, YCm, YawDeg);
		OutPlacement.TimberGates.Add(GateXf);

		// SM_Seles_TimberGate inner post edges sit at +/-170 cm (total span +/-282 cm);
		// +/-220 cm centers with 50 cm half-extent leave a clean 340 cm (>= 320 cm) walkable center arch.
		constexpr double GatePostLateralOffsetCm = 220.0;
		constexpr double GatePostHalfHeightCm = 220.0;
		const FVector PostExtent(50.0, 50.0, GatePostHalfHeightCm);

		for (const double Side : { -1.0, 1.0 })
		{
			FSelesGatePostBoxSpec PostBox;
			const FVector WorldCenter = GateXf.TransformPosition(FVector(Side * GatePostLateralOffsetCm, 0.0, GatePostHalfHeightCm));
			PostBox.BoxTransform = FTransform(GateXf.GetRotation(), WorldCenter, FVector::OneVector);
			PostBox.BoxExtent = PostExtent;
			OutPlacement.GatePostBlockers.Add(PostBox);
		}
	}
}

double FSelesVillageLayout::SampleTerrainHeightCm(double InX, double InY)
{
	if (!FMath::IsFinite(InX) || !FMath::IsFinite(InY))
	{
		return 0.0;
	}

	const double X = InX / 100.0;
	const double Y = InY / 100.0;

	// 1. Base meadow floor with gentle organic micro-roll away from central cobble square
	const double RSq = std::hypot(X, Y);
	const double WRoll = SmoothStep(10.0, 22.0, RSq);
	double Z = WRoll * 0.04 * (std::sin(0.11 * X + 0.07 * Y) + std::cos(0.09 * X - 0.13 * Y));

	// 2. Elevated NW Graveyard plateau (+2.20 m) and smooth stone stair ramp (+7,-18.5)->(+13.5,-21)
	const double DGrav = BoxSdf2D(X, Y, 22.8, -25.5, 9.8, 9.5);
	const double WGrav = 1.0 - SmoothStep(0.0, 4.5, DGrav);
	double TStair = 0.0;
	const double DStair = DistPointSegment2D(X, Y, 7.0, -18.5, 13.5, -21.0, TStair);
	const double WStair = 1.0 - SmoothStep(1.6, 3.2, DStair);
	const double ZGrav = LerpDouble(2.20 * WGrav, 2.20 * TStair, WStair);
	Z = FMath::Max(Z, ZGrav);

	// 3. Gentle North Training Yard terrace (+0.55 m) + North forest exit road (+0.60 .. +0.95 m)
	const double DNYard = BoxSdf2D(X, Y, 31.5, 0.0, 9.0, 8.0);
	const double WNYard = 1.0 - SmoothStep(0.0, 6.0, DNYard);
	const double WNRoadPass = 1.0 - SmoothStep(3.5, 9.0, FMath::Abs(Y - 4.5));
	const double ZNRoad = 0.14 * SmoothStep(32.0, 48.0, X) * WNRoadPass + 0.70 * SmoothStep(44.0, 64.0, X) * WNRoadPass;
	Z = FMath::Max(Z, 0.55 * WNYard + ZNRoad);

	// 4. SE Arrival trail slope: Gate (-23.5, +27, +0.15) -> Spawn (-29.5, +33, +0.70) -> Behind (-36, +42, +1.80)
	constexpr double Ux = -0.7071067811865475;
	constexpr double Uy = 0.7071067811865475;
	const double DxSe = X - (-21.0);
	const double DySe = Y - 24.5;
	const double SSe = DxSe * Ux + DySe * Uy;
	const double PerpSe = FMath::Abs(DxSe * Uy - DySe * Ux);
	const double WSeCorridor = 1.0 - SmoothStep(11.0, 24.0, PerpSe);
	const double RSe =
		0.15 * SmoothStep(0.0, 3.5355339, SSe)
		+ 0.55 * SmoothStep(3.5355339, 12.020815, SSe)
		+ 1.10 * SmoothStep(12.020815, 22.98097, SSe)
		+ 1.40 * SmoothStep(22.98097, 38.0, SSe);
	Z = FMath::Max(Z, RSe * WSeCorridor);

	// 5. Dramatic mountain cliff perimeter outside playable bowl (leaving North road, SE trail, and creek canyon passes)
	const double DRim = FMath::Max(0.0, BoxSdf2D(X, Y, 0.0, 1.0, 38.0, 35.0));
	const double DCreek = DistPolyline2D(X, Y, GCreekPointsUeM, UE_ARRAY_COUNT(GCreekPointsUeM));
	const double WNorthPass = (1.0 - SmoothStep(3.5, 8.5, FMath::Abs(Y - 4.5))) * SmoothStep(26.0, 34.0, X);
	const double WSePass = (1.0 - SmoothStep(5.5, 13.5, PerpSe)) * SmoothStep(2.0, 8.0, SSe);
	const double WCreekCanyon = 1.0 - SmoothStep(2.8, 6.0, DCreek);
	const double PassOpen = (1.0 - WNorthPass) * (1.0 - WSePass) * (1.0 - WCreekCanyon);

	const double CliffRaw = 13.5 * SmoothStep(0.0, 20.0, DRim) * PassOpen;
	if (CliffRaw > 0.05)
	{
		const double Strata = 1.0 + 0.14 * std::sin(0.28 * X + 0.19 * Y) + 0.11 * std::cos(0.45 * X - 0.34 * Y);
		const double Terrace = 0.32 * std::sin(CliffRaw * 1.35);
		Z += CliffRaw * Strata + Terrace * SmoothStep(0.5, 3.0, CliffRaw);
	}

	// 6. Mountain creek channel carved to Z = -0.90 m with smooth banks
	const double WCreek = 1.0 - SmoothStep(1.1, 2.75, DCreek);
	Z = LerpDouble(Z, -0.90, WCreek);

	// 7. Building & landmark pad flatteners so every structure grounds cleanly with zero floating corners
	for (const FBuildingPadM& Pad : GBuildingPadsUeM)
	{
		const double DPad = std::hypot(X - Pad.X, Y - Pad.Y);
		if (DPad < Pad.RBlend)
		{
			const double WPad = 1.0 - SmoothStep(Pad.RFlat, Pad.RBlend, DPad);
			Z = LerpDouble(Z, Pad.Z, WPad);
		}
	}

	return Z * 100.0;
}

FVector FSelesVillageLayout::GetVillageSpawnLocation()
{
	return FVector(-2950.0, 3300.0, SampleTerrainHeightCm(-2950.0, 3300.0) + 92.0);
}

bool FSelesVillageLayout::IsLocationWithinPlayableBounds(const FVector& InLocation)
{
	if (InLocation.ContainsNaN())
	{
		return false;
	}
	return InLocation.X >= -4900.0 && InLocation.X <= 5200.0
		&& InLocation.Y >= -4700.0 && InLocation.Y <= 4900.0
		&& InLocation.Z > -250.0;
}

FSelesVillagePlacement FSelesVillageLayout::BuildSelesAftermath()
{
	FSelesVillagePlacement Out;

	// 1. Terrain & Creek Water (world origin matching SM_Seles_Terrain / SM_Seles_CreekWater)
	Out.TerrainTransform = FTransform::Identity;
	Out.CreekWaterTransform = FTransform::Identity;

	// 2. Hero Landmarks (aligned with verified render_seles_overview.py transforms)
	Out.WellTransform = MakeGroundedTransform(0.0, 0.0, 15.0);
	Out.ManorHouseTransform = MakeGroundedTransform(-550.0, -2350.0, 18.0);
	Out.AncientTreeTransform = MakeGroundedTransform(2850.0, -2950.0, 25.0);
	// Footbridge deck sits ~15 cm above origin and spans creek banks at Z ~ -4 cm over -42 cm water / -90 cm bed
	Out.FootbridgeTransform = FTransform(FRotator(0.0, -45.0, 0.0), FVector(-1750.0, 2100.0, -4.0), FVector::OneVector);

	static constexpr FPoseSpecCm IntactCottageSpecs[] = {
		{ 1150.0, -650.0, 68.0, 1.0 },
		{ 2300.0, 2050.0, 122.0, 1.0 },
		{ 1150.0, 2750.0, 168.0, 1.0 },
	};
	AppendGroundedPoses(Out.IntactCottages, IntactCottageSpecs, UE_ARRAY_COUNT(IntactCottageSpecs));

	static constexpr FPoseSpecCm BurnedCottageSpecs[] = {
		{ -1550.0, -450.0, -65.0, 1.0 },
		{ 1250.0, 950.0, 128.0, 1.0 },
		{ -350.0, 1750.0, -148.0, 1.0 },
	};
	static constexpr float BurnPhaseOffsets[] = { 0.0f, 2.1f, 4.2f };
	AppendGroundedPoses(Out.BurnedCottages, BurnedCottageSpecs, UE_ARRAY_COUNT(BurnedCottageSpecs));
	Out.BurnSites.Reserve(Out.BurnedCottages.Num());
	for (int32 BurnIdx = 0; BurnIdx < Out.BurnedCottages.Num(); ++BurnIdx)
	{
		const FVector Loc = Out.BurnedCottages[BurnIdx].GetLocation();
		FSelesBurnSiteSpec Site;
		Site.FireLightLocation = Loc + FVector(0.0, 0.0, 170.0);
		Site.SmokeLocation = Loc + FVector(0.0, 0.0, 320.0);
		Site.FlickerPhaseOffset = BurnPhaseOffsets[BurnIdx];
		Out.BurnSites.Add(Site);
	}

	// 3. Two Timber Gates with paired side-post blockers preserving >= 320 cm center passage
	AddTimberGateWithBlockers(Out, -2350.0, 2700.0, -135.0);
	AddTimberGateWithBlockers(Out, 3850.0, 450.0, -74.0);

	// 4. NW Graveyard: 12 weathered headstones in two rows + perimeter low stone wall
	Out.Gravestones.Reserve(12);
	for (int32 RowIdx = 0; RowIdx < 2; ++RowIdx)
	{
		for (int32 ColIdx = 0; ColIdx < 6; ++ColIdx)
		{
			const double Gx = 1720.0 + static_cast<double>(RowIdx) * 480.0;
			const double Gy = -2950.0 + static_cast<double>(ColIdx) * 200.0 + ((ColIdx >= 3) ? 40.0 : -40.0);
			Out.Gravestones.Add(MakeGroundedTransform(Gx, Gy, -90.0));
		}
	}

	static constexpr FChainLineCm StoneWallLines[] = {
		{ 1420.0, -3280.0, 3050.0, -3280.0 },
		{ 3050.0, -3280.0, 3050.0, -1720.0 },
		{ 1420.0, -1720.0, 3050.0, -1720.0 },
		{ 1420.0, -3280.0, 1420.0, -2340.0 },
		{ 1420.0, -1920.0, 1420.0, -1720.0 },
	};
	AppendChainSegments(Out.StoneWalls, StoneWallLines, UE_ARRAY_COUNT(StoneWallLines), 300.0);

	// 5. Palisade fences flanking SE Gate perpendicular to road and enclosing North Training Yard
	static constexpr FChainLineCm PalisadeLines[] = {
		{ -2540.0, 2510.0, -3120.0, 1930.0 },
		{ -2160.0, 2890.0, -1580.0, 3470.0 },
		{ 2350.0, -780.0, 3600.0, -780.0 },
		{ 3600.0, -780.0, 3780.0, 150.0 },
		{ 2350.0, 580.0, 3550.0, 620.0 },
		{ 2350.0, -780.0, 2350.0, -250.0 },
		{ 2350.0, 300.0, 2350.0, 580.0 },
	};
	AppendChainSegments(Out.PalisadeFences, PalisadeLines, UE_ARRAY_COUNT(PalisadeLines), 315.0);

	// 6. Split-rail fences along manor & arrival meadow
	static constexpr FChainLineCm SplitRailLines[] = {
		{ -1200.0, -2800.0, -1200.0, -1700.0 },
		{ -1200.0, -2800.0, 100.0, -2800.0 },
		{ -2300.0, -1200.0, -2300.0, 200.0 },
		{ -2300.0, 200.0, -1900.0, 1200.0 },
		{ -2750.0, 3450.0, -3450.0, 4250.0 },
		{ -3150.0, 3050.0, -3850.0, 3850.0 },
	};
	AppendChainSegments(Out.SplitRailFences, SplitRailLines, UE_ARRAY_COUNT(SplitRailLines), 315.0);

	// 7. Training dummies + village clutter
	static constexpr FPoseSpecCm TrainingSpecs[] = {
		{ 2950.0, -450.0, 160.0, 1.0 },
		{ 3250.0, -250.0, 175.0, 1.0 },
		{ 3100.0, 150.0, -165.0, 1.0 },
	};
	AppendGroundedPoses(Out.TrainingProps, TrainingSpecs, UE_ARRAY_COUNT(TrainingSpecs));

	static constexpr FPoseSpecCm ClutterSpecs[] = {
		{ -1250.0, -1450.0, 35.0, 1.0 },
		{ -900.0, 550.0, -55.0, 1.0 },
		{ 650.0, -750.0, 110.0, 1.0 },
		{ 1750.0, 1500.0, -125.0, 1.0 },
	};
	AppendGroundedPoses(Out.ClutterProps, ClutterSpecs, UE_ARRAY_COUNT(ClutterSpecs));

	// 8. Perimeter Mountain Pines & Golden-Amber Autumn Trees
	static constexpr FTreeSpecCm PineSpecs[] = {
		{ -3800.0, -3200.0, 1.10 }, { -3400.0, -2000.0, 1.00 }, { -3600.0, -600.0, 1.15 }, { -3400.0, 800.0, 1.00 }, { -3800.0, 2200.0, 1.10 },
		{ -2800.0, -3600.0, 1.05 }, { -1600.0, -3800.0, 1.20 }, { -200.0, -3700.0, 1.05 }, { 1000.0, -3700.0, 1.15 }, { 3600.0, -3600.0, 1.10 },
		{ 3800.0, -2200.0, 1.00 }, { 4000.0, -1000.0, 1.15 }, { 4200.0, 1400.0, 1.10 }, { 3600.0, 2600.0, 1.05 }, { 3200.0, 3400.0, 1.10 },
		{ 1800.0, 3600.0, 1.00 }, { 400.0, 3400.0, 1.15 }, { -1000.0, 3300.0, 1.05 }, { -2200.0, 3700.0, 1.00 }, { -3800.0, 4600.0, 1.10 },
		{ 4500.0, -200.0, 1.15 }, { 4600.0, 1000.0, 1.05 }, { 2600.0, 3200.0, 1.00 }, { -2600.0, -2400.0, 0.95 }, { 200.0, 3800.0, 1.00 },
	};
	AppendTreePoses(Out.PineTrees, PineSpecs, UE_ARRAY_COUNT(PineSpecs), 47.0);

	static constexpr FTreeSpecCm AutumnSpecs[] = {
		{ -1800.0, -2900.0, 0.95 }, { 600.0, -3000.0, 0.90 }, { 1900.0, 3100.0, 0.95 }, { -900.0, 2500.0, 0.90 },
		{ -2900.0, 1400.0, 0.95 }, { 3400.0, -1500.0, 0.90 }, { 1800.0, -1100.0, 0.85 }, { -2500.0, -1000.0, 0.90 },
	};
	AppendTreePoses(Out.AutumnTrees, AutumnSpecs, UE_ARRAY_COUNT(AutumnSpecs), 63.0);

	return Out;
}
