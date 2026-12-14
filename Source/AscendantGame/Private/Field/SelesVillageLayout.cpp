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

	struct FSteppingPathCm
	{
		double AxCm;
		double AyCm;
		double BxCm;
		double ByCm;
		int32 Count;
	};

	struct FObbFootprintCm
	{
		double HalfXCm;
		double HalfYCm;
	};

	struct FTreeSpecCm
	{
		double XCm;
		double YCm;
		double Scale;
	};

	struct FBoulderSpecCm
	{
		double XCm;
		double YCm;
		double Scale;
		double YawDeg;
		double ZOffsetCm;
	};

	struct FLanternSpecCm
	{
		double XCm;
		double YCm;
		double ZOffsetCm;
		double YawDeg;
	};

	struct FRoadSegmentM
	{
		double Ax;
		double Ay;
		double Bx;
		double By;
		double HalfWidthM;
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

	// Dirt roads & village lanes in UE meters, mirrored verbatim from build_seles_world.py
	constexpr FRoadSegmentM GRoadSegmentsUeM[] = {
		{ -46.0, 53.0, -36.0, 42.0, 2.5 },
		{ -36.0, 42.0, -29.5, 33.0, 2.4 },
		{ -29.5, 33.0, -23.5, 27.0, 2.3 },
		{ -23.5, 27.0, -17.5, 21.0, 2.2 },
		{ -17.5, 21.0, -9.0, 11.0, 2.3 },
		{ -9.0, 11.0, -4.0, 6.0, 2.6 },
		{ -10.5, -4.0, -5.0, -14.0, 2.2 },
		{ -5.0, -14.0, 7.0, -18.5, 2.1 },
		{ 0.0, 10.0, 18.0, 3.0, 2.3 },
		{ 18.0, 3.0, 30.0, -1.5, 2.5 },
		{ 30.0, -1.5, 38.5, 4.5, 2.4 },
		{ 38.5, 4.5, 60.0, 6.5, 2.6 },
		{ 11.5, 10.0, 20.0, 17.5, 2.0 },
		{ 10.0, 19.0, 11.5, 24.5, 1.9 },
	};

	constexpr FVec2DM GBurnedCottageCentersUeM[] = {
		{ -15.5, -4.5 },
		{ 12.5, 9.5 },
		{ -3.5, 17.5 },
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

	// Shared chain line tables used for both placement and clearance checks
	constexpr FChainLineCm GStoneWallLines[] = {
		{ 1420.0, -3280.0, 3050.0, -3280.0 },
		{ 3050.0, -3280.0, 3050.0, -1720.0 },
		{ 1420.0, -1720.0, 3050.0, -1720.0 },
		{ 1420.0, -3280.0, 1420.0, -2340.0 },
		{ 1420.0, -1920.0, 1420.0, -1720.0 },
	};

	constexpr FChainLineCm GPalisadeLines[] = {
		{ -2540.0, 2510.0, -3120.0, 1930.0 },
		{ -2160.0, 2890.0, -1580.0, 3470.0 },
		{ 2350.0, -780.0, 3600.0, -780.0 },
		{ 3600.0, -780.0, 3780.0, 150.0 },
		{ 2350.0, 580.0, 3550.0, 620.0 },
		{ 2350.0, -780.0, 2350.0, -250.0 },
		{ 2350.0, 300.0, 2350.0, 580.0 },
	};

	constexpr FChainLineCm GSplitRailLines[] = {
		{ -1200.0, -2800.0, -1200.0, -1700.0 },
		{ -1200.0, -2800.0, 100.0, -2800.0 },
		{ -2300.0, -1200.0, -2300.0, 200.0 },
		{ -2300.0, 200.0, -1900.0, 1200.0 },
		{ -2750.0, 3450.0, -3450.0, 4250.0 },
		{ -3150.0, 3050.0, -3850.0, 3850.0 },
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

	FTransform MakeGroundedTransform(
		double XCm,
		double YCm,
		double YawDeg,
		double UniformScale = 1.0,
		double ZOffsetCm = 0.0)
	{
		const double ZCm = FSelesVillageLayout::SampleTerrainHeightCm(XCm, YCm) + ZOffsetCm;
		return FTransform(FRotator(0.0, YawDeg, 0.0), FVector(XCm, YCm, ZCm), FVector(UniformScale));
	}

	double NextLcgUnit(uint64& InOutState)
	{
		// Knuth MMIX 64-bit LCG; take upper 32 bits to avoid low-bit periodicity.
		InOutState = InOutState * 6364136223846793005ULL + 1442695040888963407ULL;
		return static_cast<double>(InOutState >> 32) / 4294967296.0;
	}

	double NextLcgRange(uint64& InOutState, double MinVal, double MaxVal)
	{
		return MinVal + (MaxVal - MinVal) * NextLcgUnit(InOutState);
	}

	double MinRoadEdgeDistM(double XM, double YM)
	{
		double Best = 1e9;
		for (const FRoadSegmentM& Seg : GRoadSegmentsUeM)
		{
			double UnusedT = 0.0;
			const double Dist = DistPointSegment2D(XM, YM, Seg.Ax, Seg.Ay, Seg.Bx, Seg.By, UnusedT);
			Best = FMath::Min(Best, Dist - Seg.HalfWidthM);
		}
		return Best;
	}

	void ComputeAshAndCliffWeightsM(double XM, double YM, double& OutAshWeight, double& OutCliffWeight)
	{
		const double Wobble = 0.45 * std::sin(0.75 * XM - 0.6 * YM) + 0.25 * std::cos(1.3 * XM + 0.9 * YM);
		const double FineWob = 0.22 * std::sin(2.1 * XM + 1.7 * YM) + 0.16 * std::cos(2.9 * XM - 2.3 * YM);

		double AshRaw = 0.0;
		for (const FVec2DM& BurnM : GBurnedCottageCentersUeM)
		{
			const double Ang = std::atan2(YM - BurnM.Y, XM - BurnM.X);
			const double Rad = 5.2 + 0.60 * std::sin(4.0 * Ang + BurnM.X) + 0.40 * Wobble + 0.22 * FineWob;
			const double DistBurn = std::hypot(XM - BurnM.X, YM - BurnM.Y);
			AshRaw = FMath::Max(AshRaw, 1.0 - SmoothStep(Rad - 0.4, Rad + 1.8, DistBurn));
		}

		constexpr double SlopeEpsM = 0.25;
		const double GradX = (FSelesVillageLayout::SampleTerrainHeightCm((XM + SlopeEpsM) * 100.0, YM * 100.0)
			- FSelesVillageLayout::SampleTerrainHeightCm((XM - SlopeEpsM) * 100.0, YM * 100.0)) / (200.0 * SlopeEpsM);
		const double GradY = (FSelesVillageLayout::SampleTerrainHeightCm(XM * 100.0, (YM + SlopeEpsM) * 100.0)
			- FSelesVillageLayout::SampleTerrainHeightCm(XM * 100.0, (YM - SlopeEpsM) * 100.0)) / (200.0 * SlopeEpsM);
		const double WSlope = SmoothStep(0.35, 0.72, std::hypot(GradX, GradY));

		const double DCreek = DistPolyline2D(XM, YM, GCreekPointsUeM, UE_ARRAY_COUNT(GCreekPointsUeM));
		const double WCreekRock = 1.0 - SmoothStep(2.0, 3.6, DCreek);

		const double DRim = FMath::Max(0.0, BoxSdf2D(XM, YM, 0.0, 1.0, 38.0, 35.0));
		constexpr double Ux = -0.7071067811865475;
		constexpr double Uy = 0.7071067811865475;
		const double DxSe = XM - (-21.0);
		const double DySe = YM - 24.5;
		const double SSe = DxSe * Ux + DySe * Uy;
		const double PerpSe = FMath::Abs(DxSe * Uy - DySe * Ux);
		const double WNorthPass = (1.0 - SmoothStep(3.5, 8.5, FMath::Abs(YM - 4.5))) * SmoothStep(26.0, 34.0, XM);
		const double WSePass = (1.0 - SmoothStep(5.5, 13.5, PerpSe)) * SmoothStep(2.0, 8.0, SSe);
		const double WCreekCanyon = 1.0 - SmoothStep(2.8, 6.0, DCreek);
		const double PassOpen = (1.0 - WNorthPass) * (1.0 - WSePass) * (1.0 - WCreekCanyon);
		const double WRim = SmoothStep(2.0, 8.0, DRim) * PassOpen * (1.0 - 0.50 * SmoothStep(18.0, 26.0, DRim));

		const double CliffRaw = FMath::Max(WSlope, FMath::Max(WCreekRock, WRim));
		OutCliffWeight = FMath::Clamp(CliffRaw, 0.0, 1.0);
		OutAshWeight = FMath::Clamp(AshRaw, 0.0, 1.0) * (1.0 - OutCliffWeight);
	}

	bool IsTooCloseToAny2D(double XCm, double YCm, const TArray<FTransform>& Transforms, double MinRadiusCm)
	{
		const double MinDistSq = MinRadiusCm * MinRadiusCm;
		for (const FTransform& Xf : Transforms)
		{
			const FVector Loc = Xf.GetLocation();
			const double Dx = XCm - Loc.X;
			const double Dy = YCm - Loc.Y;
			if (Dx * Dx + Dy * Dy < MinDistSq)
			{
				return true;
			}
		}
		return false;
	}

	double DistChains2D(double XCm, double YCm, const FChainLineCm* Lines, int32 NumLines)
	{
		double Best = 1e9;
		for (int32 Idx = 0; Idx < NumLines; ++Idx)
		{
			double UnusedT = 0.0;
			Best = FMath::Min(Best, DistPointSegment2D(XCm, YCm, Lines[Idx].AxCm, Lines[Idx].AyCm, Lines[Idx].BxCm, Lines[Idx].ByCm, UnusedT));
		}
		return Best;
	}

	double DistObb2D(double XCm, double YCm, const FTransform& BoxXf, const FObbFootprintCm& HalfExtents)
	{
		const FVector Local = BoxXf.InverseTransformPosition(FVector(XCm, YCm, BoxXf.GetLocation().Z));
		return BoxSdf2D(Local.X, Local.Y, 0.0, 0.0, HalfExtents.HalfXCm, HalfExtents.HalfYCm);
	}

	bool IsClearOfBuildingWalls2D(double XCm, double YCm, const FSelesVillagePlacement& Placement, double MinClearanceCm)
	{
		static constexpr FObbFootprintCm ManorExtents{ 490.0, 371.0 };
		static constexpr FObbFootprintCm IntactExtents{ 317.0, 368.0 };
		static constexpr FObbFootprintCm ShingledExtents{ 325.0, 357.0 };
		static constexpr FObbFootprintCm BurnedExtents{ 414.0, 308.0 };

		if (DistObb2D(XCm, YCm, Placement.ManorHouseTransform, ManorExtents) < MinClearanceCm)
		{
			return false;
		}
		for (const FTransform& Xf : Placement.IntactCottages)
		{
			if (DistObb2D(XCm, YCm, Xf, IntactExtents) < MinClearanceCm)
			{
				return false;
			}
		}
		for (const FTransform& Xf : Placement.ShingledCottages)
		{
			if (DistObb2D(XCm, YCm, Xf, ShingledExtents) < MinClearanceCm)
			{
				return false;
			}
		}
		for (const FTransform& Xf : Placement.BurnedCottages)
		{
			if (DistObb2D(XCm, YCm, Xf, BurnedExtents) < MinClearanceCm)
			{
				return false;
			}
		}
		return true;
	}

	bool IsTooCloseToAnyBoulder2D(double XCm, double YCm, const TArray<FTransform>& Boulders, double RadiusScaleCm, double PaddingCm)
	{
		for (const FTransform& BoulderXf : Boulders)
		{
			const FVector BLoc = BoulderXf.GetLocation();
			const double MinClear = RadiusScaleCm * BoulderXf.GetScale3D().X + PaddingCm;
			if (std::hypot(XCm - BLoc.X, YCm - BLoc.Y) < MinClear)
			{
				return true;
			}
		}
		return false;
	}

	bool IsFoliageCandidateClear(
		double XCm,
		double YCm,
		const FSelesVillagePlacement& Placement,
		double& OutCreekDistM,
		double& OutCliffWeight)
	{
		// Central cobble plaza, footbridge deck, and manor cobble porch apron
		if (std::hypot(XCm, YCm) < 1240.0)
		{
			return false;
		}
		if (std::hypot(XCm + 1750.0, YCm - 2100.0) < 450.0)
		{
			return false;
		}
		if (std::hypot(XCm + 200.0, YCm + 1750.0) < 420.0)
		{
			return false;
		}

		// Building footprints (generous clearance so foliage never clips inside walls/porches)
		const FVector ManorLoc = Placement.ManorHouseTransform.GetLocation();
		if (std::hypot(XCm - ManorLoc.X, YCm - ManorLoc.Y) < 550.0)
		{
			return false;
		}
		if (IsTooCloseToAny2D(XCm, YCm, Placement.IntactCottages, 480.0)
			|| IsTooCloseToAny2D(XCm, YCm, Placement.ShingledCottages, 480.0)
			|| IsTooCloseToAny2D(XCm, YCm, Placement.BurnedCottages, 520.0))
		{
			return false;
		}

		// Hero landmarks, gravestones, stepping stones, clutter carts, and boulder cores
		const FVector SaveLoc = Placement.SavePointTransform.GetLocation();
		const FVector ChestLoc = Placement.TreasureChestTransform.GetLocation();
		const FVector OakLoc = Placement.AncientTreeTransform.GetLocation();
		if (std::hypot(XCm - SaveLoc.X, YCm - SaveLoc.Y) < 140.0
			|| std::hypot(XCm - ChestLoc.X, YCm - ChestLoc.Y) < 140.0
			|| std::hypot(XCm - OakLoc.X, YCm - OakLoc.Y) < 220.0)
		{
			return false;
		}
		if (IsTooCloseToAny2D(XCm, YCm, Placement.Gravestones, 60.0)
			|| IsTooCloseToAny2D(XCm, YCm, Placement.SteppingStones, 85.0)
			|| IsTooCloseToAny2D(XCm, YCm, Placement.ClutterProps, 210.0))
		{
			return false;
		}
		if (IsTooCloseToAnyBoulder2D(XCm, YCm, Placement.CliffBoulders, 90.0, 0.0))
		{
			return false;
		}

		// Roads, graveyard stone stair corridor, graveyard aisle, and north training clearing
		const double XM = XCm / 100.0;
		const double YM = YCm / 100.0;
		if (MinRoadEdgeDistM(XM, YM) < 0.25)
		{
			return false;
		}
		double UnusedT = 0.0;
		if (DistPointSegment2D(XCm, YCm, 700.0, -1850.0, 1350.0, -2100.0, UnusedT) < 260.0
			|| DistPointSegment2D(XCm, YCm, 1350.0, -2100.0, 2500.0, -2550.0, UnusedT) < 140.0)
		{
			return false;
		}
		if (std::hypot((XCm - 3000.0) / 780.0, (YCm + 150.0) / 680.0) < 1.0)
		{
			return false;
		}

		double AshWeight = 0.0;
		ComputeAshAndCliffWeightsM(XM, YM, AshWeight, OutCliffWeight);
		if (AshWeight > 0.25)
		{
			return false;
		}

		OutCreekDistM = DistPolyline2D(XM, YM, GCreekPointsUeM, UE_ARRAY_COUNT(GCreekPointsUeM));
		return OutCreekDistM >= 1.5;
	}

	bool IsWildflowerCandidateClear(double XCm, double YCm, const FSelesVillagePlacement& Placement)
	{
		double CreekDistM = 0.0;
		double CliffWeight = 0.0;
		if (!IsFoliageCandidateClear(XCm, YCm, Placement, CreekDistM, CliffWeight) || CliffWeight >= 0.25)
		{
			return false;
		}
		if (std::hypot(XCm + 2350.0, YCm - 2700.0) < 420.0 || std::hypot(XCm - 3850.0, YCm - 450.0) < 420.0)
		{
			return false;
		}
		if (DistChains2D(XCm, YCm, GStoneWallLines, UE_ARRAY_COUNT(GStoneWallLines)) < 135.0
			|| DistChains2D(XCm, YCm, GPalisadeLines, UE_ARRAY_COUNT(GPalisadeLines)) < 115.0
			|| DistChains2D(XCm, YCm, GSplitRailLines, UE_ARRAY_COUNT(GSplitRailLines)) < 115.0)
		{
			return false;
		}
		if (!IsClearOfBuildingWalls2D(XCm, YCm, Placement, 125.0))
		{
			return false;
		}
		if (IsTooCloseToAny2D(XCm, YCm, Placement.SteppingStones, 120.0)
			|| IsTooCloseToAny2D(XCm, YCm, Placement.ClutterProps, 240.0)
			|| IsTooCloseToAny2D(XCm, YCm, Placement.WildflowerBushes, 175.0)
			|| IsTooCloseToAny2D(XCm, YCm, Placement.PineTrees, 180.0)
			|| IsTooCloseToAny2D(XCm, YCm, Placement.SpruceTrees, 180.0)
			|| IsTooCloseToAny2D(XCm, YCm, Placement.AutumnTrees, 180.0))
		{
			return false;
		}
		return true;
	}

	bool IsCreekReedCandidateClear(double XCm, double YCm, const FSelesVillagePlacement& Placement)
	{
		if (std::hypot(XCm + 1750.0, YCm - 2100.0) < 430.0
			|| std::hypot(XCm - 3350.0, YCm - 4150.0) < 450.0
			|| std::hypot(XCm + 2350.0, YCm - 2700.0) < 420.0
			|| std::hypot(XCm - 3850.0, YCm - 450.0) < 420.0)
		{
			return false;
		}
		double UnusedT = 0.0;
		if (DistPointSegment2D(XCm, YCm, 700.0, -1850.0, 1350.0, -2100.0, UnusedT) < 260.0)
		{
			return false;
		}
		if (!IsClearOfBuildingWalls2D(XCm, YCm, Placement, 150.0))
		{
			return false;
		}
		const double XM = XCm / 100.0;
		const double YM = YCm / 100.0;
		if (MinRoadEdgeDistM(XM, YM) < 0.25)
		{
			return false;
		}
		if (IsTooCloseToAnyBoulder2D(XCm, YCm, Placement.CliffBoulders, 120.0, 60.0)
			|| IsTooCloseToAny2D(XCm, YCm, Placement.CreekReeds, 95.0))
		{
			return false;
		}
		const double CreekDistM = DistPolyline2D(XM, YM, GCreekPointsUeM, UE_ARRAY_COUNT(GCreekPointsUeM));
		return CreekDistM >= 1.55 && CreekDistM <= 3.15;
	}

	bool IsForestTreeCandidateClear(double XCm, double YCm, const FSelesVillagePlacement& Placement, bool bRequireOuterRim)
	{
		if (XCm < -6200.0 || XCm > 6200.0 || YCm < -6200.0 || YCm > 6200.0)
		{
			return false;
		}
		const double XM = XCm / 100.0;
		const double YM = YCm / 100.0;
		if (bRequireOuterRim)
		{
			const double DRimM = FMath::Max(0.0, BoxSdf2D(XM, YM, 0.0, 1.0, 38.0, 35.0));
			if (DRimM < 2.0)
			{
				return false;
			}
		}

		constexpr double Ux = -0.7071067811865475;
		constexpr double Uy = 0.7071067811865475;
		const double DxSe = XM - (-21.0);
		const double DySe = YM - 24.5;
		const double SSe = DxSe * Ux + DySe * Uy;
		const double PerpSe = FMath::Abs(DxSe * Uy - DySe * Ux);
		if (SSe > -2.0 && PerpSe < 7.5)
		{
			return false;
		}
		if (FMath::Abs(YCm - 450.0) < 650.0 && XCm > 3000.0)
		{
			return false;
		}
		if (DistPolyline2D(XM, YM, GCreekPointsUeM, UE_ARRAY_COUNT(GCreekPointsUeM)) < 3.4)
		{
			return false;
		}
		if (std::hypot(XCm - 3350.0, YCm - 4150.0) < 650.0)
		{
			return false;
		}
		if (MinRoadEdgeDistM(XM, YM) < 1.5)
		{
			return false;
		}
		if (std::hypot(XCm + 2350.0, YCm - 2700.0) < 450.0
			|| std::hypot(XCm - 3850.0, YCm - 450.0) < 450.0
			|| std::hypot(XCm + 1750.0, YCm - 2100.0) < 520.0
			|| std::hypot(XCm - 2850.0, YCm + 2950.0) < 520.0)
		{
			return false;
		}
		double UnusedT = 0.0;
		if (DistPointSegment2D(XCm, YCm, 700.0, -1850.0, 1350.0, -2100.0, UnusedT) < 340.0)
		{
			return false;
		}
		if (!IsClearOfBuildingWalls2D(XCm, YCm, Placement, 220.0))
		{
			return false;
		}
		if (IsTooCloseToAnyBoulder2D(XCm, YCm, Placement.CliffBoulders, 120.0, 110.0))
		{
			return false;
		}
		if (DistChains2D(XCm, YCm, GStoneWallLines, UE_ARRAY_COUNT(GStoneWallLines)) < 200.0
			|| DistChains2D(XCm, YCm, GPalisadeLines, UE_ARRAY_COUNT(GPalisadeLines)) < 200.0)
		{
			return false;
		}

		constexpr double MinTreeSpacingCm = 420.0;
		if (IsTooCloseToAny2D(XCm, YCm, Placement.PineTrees, MinTreeSpacingCm)
			|| IsTooCloseToAny2D(XCm, YCm, Placement.SpruceTrees, MinTreeSpacingCm)
			|| IsTooCloseToAny2D(XCm, YCm, Placement.AutumnTrees, MinTreeSpacingCm))
		{
			return false;
		}
		return true;
	}

	bool IsFallenLeavesCandidateClear(double XCm, double YCm, const FSelesVillagePlacement& Placement)
	{
		if (std::hypot(XCm + 2350.0, YCm - 2700.0) < 420.0
			|| std::hypot(XCm - 3850.0, YCm - 450.0) < 420.0
			|| std::hypot(XCm + 1750.0, YCm - 2100.0) < 450.0
			|| std::hypot(XCm - 2850.0, YCm + 2950.0) < 160.0
			|| std::hypot(XCm - 2410.0, YCm + 2420.0) < 120.0)
		{
			return false;
		}
		double UnusedT = 0.0;
		if (DistPointSegment2D(XCm, YCm, 700.0, -1850.0, 1350.0, -2100.0, UnusedT) < 260.0
			|| DistPointSegment2D(XCm, YCm, 1350.0, -2100.0, 2500.0, -2550.0, UnusedT) < 130.0)
		{
			return false;
		}
		if (!IsClearOfBuildingWalls2D(XCm, YCm, Placement, 120.0))
		{
			return false;
		}
		const double XM = XCm / 100.0;
		const double YM = YCm / 100.0;
		if (DistPolyline2D(XM, YM, GCreekPointsUeM, UE_ARRAY_COUNT(GCreekPointsUeM)) < 2.0
			|| MinRoadEdgeDistM(XM, YM) < 0.25)
		{
			return false;
		}
		if (DistChains2D(XCm, YCm, GStoneWallLines, UE_ARRAY_COUNT(GStoneWallLines)) < 110.0
			|| IsTooCloseToAny2D(XCm, YCm, Placement.Gravestones, 95.0)
			|| IsTooCloseToAnyBoulder2D(XCm, YCm, Placement.CliffBoulders, 120.0, 50.0)
			|| IsTooCloseToAny2D(XCm, YCm, Placement.FallenLeaves, 155.0))
		{
			return false;
		}
		return true;
	}

	void AppendTrunkBlockersForTrees(TArray<FSelesTrunkColliderSpec>& OutBlockers, const TArray<FTransform>& TreeTransforms)
	{
		constexpr double MinWalkableXCm = -4200.0;
		constexpr double MaxWalkableXCm = 4400.0;
		constexpr double MinWalkableYCm = -4000.0;
		constexpr double MaxWalkableYCm = 4200.0;
		constexpr float TrunkRadiusCm = 42.0f;
		constexpr float TrunkHalfHeightCm = 220.0f;

		for (const FTransform& TreeXf : TreeTransforms)
		{
			const FVector Loc = TreeXf.GetLocation();
			if (Loc.X >= MinWalkableXCm && Loc.X <= MaxWalkableXCm
				&& Loc.Y >= MinWalkableYCm && Loc.Y <= MaxWalkableYCm)
			{
				FSelesTrunkColliderSpec Spec;
				Spec.Location = Loc + FVector(0.0, 0.0, static_cast<double>(TrunkHalfHeightCm));
				Spec.Radius = TrunkRadiusCm;
				Spec.HalfHeight = TrunkHalfHeightCm;
				OutBlockers.Add(Spec);
			}
		}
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

	// 1. Terrain, Alpine Vista Ring, Creek Water & North Waterfall
	Out.TerrainTransform = FTransform::Identity;
	Out.VistaRingTransform = FTransform::Identity;
	Out.CreekWaterTransform = FTransform::Identity;
	// Place plunge pool foam apron at Z = -44 cm (kissing -42 cm creek water surface) while crest pours over north cliff
	Out.WaterfallTransform = MakeGroundedTransform(3350.0, 4150.0, -148.0, 1.0, 46.0);

	// 2. Hero Landmarks (aligned with verified render_seles_overview.py transforms)
	Out.WellTransform = MakeGroundedTransform(0.0, 0.0, 15.0);
	Out.ManorHouseTransform = MakeGroundedTransform(-550.0, -2350.0, 18.0);
	Out.AncientTreeTransform = MakeGroundedTransform(2850.0, -2950.0, 25.0);
	// Footbridge deck sits ~15 cm above origin and spans creek banks at Z ~ -4 cm over -42 cm water / -90 cm bed
	Out.FootbridgeTransform = FTransform(FRotator(0.0, -45.0, 0.0), FVector(-1750.0, 2100.0, -4.0), FVector::OneVector);

	// Iconic Legend of Dragoon Seles Landmarks
	Out.SavePointTransform = MakeGroundedTransform(-1050.0, 1350.0, -135.0);
	Out.TreasureChestTransform = MakeGroundedTransform(-1080.0, -780.0, 30.0);
	Out.StardustTransform = MakeGroundedTransform(2410.0, -2420.0, 20.0, 1.0, 42.0);

	// Split intact cottages: 1 thatched NW-center cottage + 2 shingled creekside cottages (total = 3)
	static constexpr FPoseSpecCm IntactCottageSpecs[] = {
		{ 1150.0, -650.0, 68.0, 1.0 },
	};
	AppendGroundedPoses(Out.IntactCottages, IntactCottageSpecs, UE_ARRAY_COUNT(IntactCottageSpecs));

	static constexpr FPoseSpecCm ShingledCottageSpecs[] = {
		{ 2300.0, 2050.0, 122.0, 1.0 },
		{ 1150.0, 2750.0, 168.0, 1.0 },
	};
	AppendGroundedPoses(Out.ShingledCottages, ShingledCottageSpecs, UE_ARRAY_COUNT(ShingledCottageSpecs));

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
		Site.FlickerPhaseOffset = BurnPhaseOffsets[BurnIdx % UE_ARRAY_COUNT(BurnPhaseOffsets)];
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

	AppendChainSegments(Out.StoneWalls, GStoneWallLines, UE_ARRAY_COUNT(GStoneWallLines), 300.0);

	// 5. Palisade fences flanking SE Gate perpendicular to road and enclosing North Training Yard
	AppendChainSegments(Out.PalisadeFences, GPalisadeLines, UE_ARRAY_COUNT(GPalisadeLines), 315.0);

	// 6. Split-rail fences along manor & arrival meadow
	AppendChainSegments(Out.SplitRailFences, GSplitRailLines, UE_ARRAY_COUNT(GSplitRailLines), 315.0);

	// 7. North Training Yard kit, village clutter, and post-mounted porch lanterns
	static constexpr FPoseSpecCm TrainingSpecs[] = {
		{ 2950.0, -450.0, 160.0, 1.0 },
		{ 3250.0, -250.0, 175.0, 1.0 },
		{ 3100.0, 150.0, -165.0, 1.0 },
	};
	AppendGroundedPoses(Out.TrainingProps, TrainingSpecs, UE_ARRAY_COUNT(TrainingSpecs));

	static constexpr FPoseSpecCm ArcheryTargetSpecs[] = {
		{ 3450.0, -350.0, 90.0, 1.0 },
		{ 3500.0, -80.0, 95.0, 1.0 },
	};
	AppendGroundedPoses(Out.ArcheryTargets, ArcheryTargetSpecs, UE_ARRAY_COUNT(ArcheryTargetSpecs));
	Out.WeaponRackTransform = MakeGroundedTransform(3350.0, -520.0, 180.0);
	Out.LogPileTransform = MakeGroundedTransform(3420.0, 180.0, 80.0);

	static constexpr FPoseSpecCm ClutterSpecs[] = {
		{ -1250.0, -1450.0, 35.0, 1.0 },
		{ -950.0, 320.0, -45.0, 1.0 },
		{ 480.0, -950.0, 20.0, 1.0 },
		{ 1950.0, 1200.0, -45.0, 1.0 },
	};
	AppendGroundedPoses(Out.ClutterProps, ClutterSpecs, UE_ARRAY_COUNT(ClutterSpecs));

	static constexpr FLanternSpecCm PorchLanternSpecs[] = {
		{ -537.0, -1986.0, 185.0, 18.0 },
		{ 8.0, 108.0, 165.0, 105.0 },
		{ -2242.0, 2808.0, 225.0, -225.0 },
	};
	Out.PorchLanterns.Reserve(UE_ARRAY_COUNT(PorchLanternSpecs));
	Out.LanternLightLocations.Reserve(UE_ARRAY_COUNT(PorchLanternSpecs));
	for (const FLanternSpecCm& Lantern : PorchLanternSpecs)
	{
		const FTransform LanternXf = MakeGroundedTransform(Lantern.XCm, Lantern.YCm, Lantern.YawDeg, 1.0, Lantern.ZOffsetCm);
		Out.PorchLanterns.Add(LanternXf);
		Out.LanternLightLocations.Add(LanternXf.GetLocation() + FVector(0.0, 0.0, 25.0));
	}

	// 8. Stratified granite cliff outcrops & rocky creek boulders (keeping footbridge & paths clear)
	static constexpr FBoulderSpecCm CliffBoulderSpecs[] = {
		// NW Graveyard cliff backdrop & flanking steps
		{ 3600.0, -3400.0, 1.35, 15.0, -45.0 }, { 3850.0, -2800.0, 1.45, 72.0, -45.0 }, { 3750.0, -2000.0, 1.25, 130.0, -40.0 },
		{ 2600.0, -3750.0, 1.30, 40.0, -40.0 }, { 1800.0, -3700.0, 1.15, 195.0, -35.0 }, { 1050.0, -3550.0, 1.25, 260.0, -35.0 },
		{ 3250.0, -1450.0, 1.05, 88.0, -30.0 }, { 1050.0, -2280.0, 0.65, 25.0, -20.0 }, { 980.0, -1620.0, 0.68, 145.0, -20.0 },
		{ 520.0, -2100.0, 0.60, 210.0, -18.0 }, { 600.0, -1550.0, 0.58, 305.0, -18.0 },
		// West, North, & East cliff rim
		{ -1000.0, -3850.0, 1.40, 55.0, -45.0 }, { -2400.0, -3800.0, 1.35, 115.0, -45.0 }, { -3500.0, -3400.0, 1.40, 230.0, -45.0 },
		{ -4000.0, -1400.0, 1.45, 18.0, -45.0 }, { -4050.0, 200.0, 1.35, 145.0, -45.0 }, { -4150.0, 1600.0, 1.40, 285.0, -45.0 },
		{ 4300.0, -1400.0, 1.35, 95.0, -45.0 }, { 4400.0, 1600.0, 1.40, 210.0, -45.0 }, { 3600.0, 3200.0, 1.30, 320.0, -40.0 },
		{ 2200.0, 3950.0, 1.35, 42.0, -40.0 }, { 800.0, 3850.0, 1.30, 175.0, -40.0 }, { -600.0, 3750.0, 1.35, 255.0, -40.0 },
		// Rocky mountain creek banks & channel outcrops (clear of footbridge at (-1750, +2100) and waterfall sightline)
		{ 2220.0, 3960.0, 0.76, 35.0, -25.0 }, { 2050.0, 3320.0, 0.72, 120.0, -25.0 }, { 1600.0, 3880.0, 0.85, 210.0, -28.0 },
		{ 850.0, 3400.0, 0.68, 75.0, -22.0 }, { 450.0, 2980.0, 0.74, 160.0, -25.0 }, { -150.0, 2280.0, 0.62, 240.0, -20.0 },
		{ -550.0, 2680.0, 0.78, 12.0, -25.0 }, { -1050.0, 2050.0, 0.65, 98.0, -20.0 }, { -1250.0, 2480.0, 0.70, 188.0, -22.0 },
		{ -2250.0, 1800.0, 0.72, 275.0, -25.0 }, { -2500.0, 1350.0, 0.76, 48.0, -25.0 }, { -2850.0, 1520.0, 0.65, 140.0, -22.0 },
		{ -3350.0, 900.0, 0.82, 225.0, -28.0 }, { -3700.0, 650.0, 0.75, 315.0, -25.0 }, { -4050.0, 150.0, 0.85, 82.0, -28.0 },
		// Village ridge accents
		{ -2100.0, -1650.0, 0.75, 65.0, -22.0 }, { -1500.0, -2750.0, 0.80, 155.0, -25.0 }, { 1650.0, 2900.0, 0.72, 245.0, -22.0 },
		{ 2700.0, 2650.0, 0.78, 10.0, -25.0 }, { 3050.0, 1400.0, 0.70, 118.0, -22.0 }, { -3300.0, 2600.0, 0.68, 200.0, -22.0 },
		{ -2600.0, 3750.0, 0.75, 290.0, -24.0 },
		// Waterfall cliff frame boulders flanking (3350, 4150)
		{ 3150.0, 4480.0, 0.92, 24.0, -30.0 }, { 3500.0, 4620.0, 1.05, 110.0, -35.0 }, { 3850.0, 4450.0, 1.15, 215.0, -35.0 },
		{ 3820.0, 3980.0, 0.98, 68.0, -30.0 }, { 3520.0, 3760.0, 0.88, 152.0, -26.0 }, { 3440.0, 3660.0, 0.72, 285.0, -24.0 },
		{ 2820.0, 4220.0, 0.86, 40.0, -26.0 },
		// Mossy riverbank rocks along creek bends (clear of footbridge at (-1750, +2100) and waterfall pool)
		{ 2580.0, 3460.0, 0.56, 95.0, -22.0 }, { 2420.0, 3960.0, 0.74, 185.0, -24.0 }, { 1750.0, 3260.0, 0.62, 310.0, -20.0 },
		{ 1220.0, 3920.0, 0.72, 52.0, -24.0 }, { 320.0, 2460.0, 0.58, 134.0, -18.0 }, { -280.0, 2920.0, 0.66, 228.0, -22.0 },
		{ -820.0, 2580.0, 0.60, 16.0, -20.0 }, { -1400.0, 2600.0, 0.56, 108.0, -18.0 }, { -2120.0, 1540.0, 0.64, 202.0, -22.0 },
		{ -2680.0, 1080.0, 0.70, 294.0, -22.0 }, { -3200.0, 1340.0, 0.62, 74.0, -20.0 }, { -3850.0, 220.0, 0.74, 164.0, -24.0 },
		{ -4520.0, -150.0, 0.78, 250.0, -25.0 }, { -4900.0, -450.0, 0.82, 338.0, -26.0 },
		// Cottage foundation & graveyard ridge accent rocks
		{ -1020.0, -2780.0, 0.52, 42.0, -16.0 }, { -80.0, -2680.0, 0.48, 136.0, -16.0 }, { 1560.0, -960.0, 0.50, 226.0, -16.0 },
		{ 2680.0, 1850.0, 0.52, 314.0, -16.0 }, { 1460.0, 3080.0, 0.48, 84.0, -16.0 }, { 1150.0, -3050.0, 0.55, 192.0, -18.0 },
	};
	Out.CliffBoulders.Reserve(UE_ARRAY_COUNT(CliffBoulderSpecs));
	for (const FBoulderSpecCm& Boulder : CliffBoulderSpecs)
	{
		Out.CliffBoulders.Add(MakeGroundedTransform(Boulder.XCm, Boulder.YCm, Boulder.YawDeg, Boulder.Scale, Boulder.ZOffsetCm));
	}

	// 9. Deterministic stepping stone walkway chains connecting cobble square, cottages, save point, footbridge & gates
	static constexpr FSteppingPathCm SteppingPaths[] = {
		{ -380.0, -1120.0, -450.0, -1860.0, 7 },   // Cobble Square -> Manor House porch
		{ 500.0, -260.0, 770.0, -430.0, 4 },       // Cobble Square -> Intact Cottage 1
		{ 1540.0, 1360.0, 1900.0, 1680.0, 4 },     // Village Lane -> Shingled Cottage 1
		{ 1000.0, 1850.0, 1120.0, 2320.0, 5 },     // Village Lane -> Shingled Cottage 2
		{ -700.0, 880.0, -930.0, 1210.0, 4 },      // Cobble Square -> Save Point
		{ -1180.0, 1480.0, -1510.0, 1850.0, 5 },   // Save Point -> Footbridge NW ramp
		{ -1990.0, 2350.0, -2260.0, 2610.0, 4 },   // Footbridge SE ramp -> SE Timber Gate
		{ -2440.0, 2790.0, -2840.0, 3210.0, 5 },   // SE Timber Gate -> Arrival Spawn Trail
		{ 340.0, -1580.0, 650.0, -1810.0, 4 },     // Cobble Square -> Graveyard Stone Stair base
		{ 1580.0, 340.0, 2250.0, 100.0, 6 },       // Main Road -> North Training Yard entry
	};
	Out.SteppingStones.Reserve(48);
	int32 StoneStepIdx = 0;
	for (const FSteppingPathCm& Path : SteppingPaths)
	{
		const double Dx = Path.BxCm - Path.AxCm;
		const double Dy = Path.ByCm - Path.AyCm;
		const double Len = FMath::Max(1.0, std::hypot(Dx, Dy));
		const double PerpX = -Dy / Len;
		const double PerpY = Dx / Len;
		const double BaseYaw = FMath::RadiansToDegrees(FMath::Atan2(Dy, Dx));
		for (int32 K = 0; K < Path.Count; ++K)
		{
			const double T = (static_cast<double>(K) + 0.5) / static_cast<double>(Path.Count);
			const double LateralCm = static_cast<double>((StoneStepIdx % 3) - 1) * 7.0;
			const double Sx = LerpDouble(Path.AxCm, Path.BxCm, T) + PerpX * LateralCm;
			const double Sy = LerpDouble(Path.AyCm, Path.ByCm, T) + PerpY * LateralCm;
			const double StoneYaw = BaseYaw + ((StoneStepIdx % 2 == 0) ? -10.0 : 14.0);
			Out.SteppingStones.Add(MakeGroundedTransform(Sx, Sy, StoneYaw, 1.0, 0.0));
			++StoneStepIdx;
		}
	}

	// 10. Deterministic charred debris rings + expanded meadow grass tufts, ferns, wildflowers & creek reeds (fixed LCG seed)
	uint64 LcgState = 20261213ULL;
	constexpr int32 DebrisPerBurnSite = 12;
	Out.CharredDebris.Reserve(Out.BurnedCottages.Num() * DebrisPerBurnSite);
	for (const FTransform& BurnXf : Out.BurnedCottages)
	{
		const FVector Center = BurnXf.GetLocation();
		for (int32 DebrisIdx = 0; DebrisIdx < DebrisPerBurnSite; ++DebrisIdx)
		{
			const double Ang = (2.0 * UE_DOUBLE_PI * static_cast<double>(DebrisIdx) / static_cast<double>(DebrisPerBurnSite))
				+ NextLcgRange(LcgState, -0.18, 0.18);
			const double RadCm = NextLcgRange(LcgState, 340.0, 520.0);
			const double Dx = Center.X + RadCm * std::cos(Ang);
			const double Dy = Center.Y + RadCm * std::sin(Ang);
			const double DebrisScale = NextLcgRange(LcgState, 0.65, 1.05);
			const double DebrisYaw = NextLcgRange(LcgState, 0.0, 360.0);
			Out.CharredDebris.Add(MakeGroundedTransform(Dx, Dy, DebrisYaw, DebrisScale, -4.0));
		}
	}

	constexpr int32 TargetGrassCount = 420;
	constexpr int32 TargetFernCount = 135;
	constexpr int32 MaxFoliageAttempts = 22000;
	Out.GrassTufts.Reserve(TargetGrassCount);
	Out.FernBushes.Reserve(TargetFernCount);
	for (int32 Attempt = 0;
		Attempt < MaxFoliageAttempts && (Out.GrassTufts.Num() < TargetGrassCount || Out.FernBushes.Num() < TargetFernCount);
		++Attempt)
	{
		const double Gx = NextLcgRange(LcgState, -3600.0, 3900.0);
		const double Gy = NextLcgRange(LcgState, -3500.0, 3800.0);
		double CreekDistM = 0.0;
		double CliffWeight = 0.0;
		if (!IsFoliageCandidateClear(Gx, Gy, Out, CreekDistM, CliffWeight))
		{
			continue;
		}

		const bool bPreferFern = (CreekDistM >= 1.6 && CreekDistM <= 4.8)
			|| (CliffWeight > 0.35)
			|| (Gx > 1400.0 && Gy < -1500.0);

		if (Out.FernBushes.Num() < TargetFernCount && (bPreferFern || Out.GrassTufts.Num() >= TargetGrassCount))
		{
			const double FernScale = NextLcgRange(LcgState, 0.75, 1.25);
			const double FernYaw = NextLcgRange(LcgState, 0.0, 360.0);
			Out.FernBushes.Add(MakeGroundedTransform(Gx, Gy, FernYaw, FernScale, -3.0));
		}
		else if (Out.GrassTufts.Num() < TargetGrassCount)
		{
			const double GrassScale = NextLcgRange(LcgState, 0.85, 1.35);
			const double GrassZScale = GrassScale * NextLcgRange(LcgState, 0.85, 1.15);
			const double GrassYaw = NextLcgRange(LcgState, 0.0, 360.0);
			const double GroundZ = FSelesVillageLayout::SampleTerrainHeightCm(Gx, Gy) - 3.0;
			Out.GrassTufts.Add(FTransform(
				FRotator(0.0, GrassYaw, 0.0),
				FVector(Gx, Gy, GroundZ),
				FVector(GrassScale, GrassScale, GrassZScale)));
		}
	}

	// Curated sunny cottage flowerbeds + well outer apron accents (random meadow wildflowers scatter after Step 11 with trunk clearance)
	static constexpr FTreeSpecCm WildflowerCuratedSpecs[] = {
		{ -1040.0, -1820.0, 0.94 }, { 220.0, -2450.0, 0.90 }, { -150.0, -2950.0, 0.96 }, { -950.0, -3020.0, 0.92 },
		{ 150.0, -2050.0, 0.88 }, { 1120.0, -1200.0, 0.92 }, { 1680.0, -780.0, 0.95 }, { 1460.0, -180.0, 0.90 },
		{ 2050.0, 2560.0, 0.94 }, { 2680.0, 1700.0, 0.92 }, { 2820.0, 2220.0, 0.96 }, { 1700.0, 2600.0, 0.90 },
		{ 520.0, 1280.0, 0.88 }, { 720.0, -1200.0, 0.86 }, { -1240.0, 420.0, 0.90 }, { 220.0, -1280.0, 0.88 },
		{ 1240.0, -2950.0, 0.92 }, { 1240.0, -1620.0, 0.88 }, { 3220.0, -2950.0, 0.94 }, { 3220.0, -2100.0, 0.90 },
		{ -1750.0, 3580.0, 0.92 }, { -2780.0, 2020.0, 0.95 },
	};
	constexpr int32 TargetWildflowerCount = 65;
	Out.WildflowerBushes.Reserve(TargetWildflowerCount);
	for (int32 Idx = 0; Idx < UE_ARRAY_COUNT(WildflowerCuratedSpecs); ++Idx)
	{
		const FTreeSpecCm& Spec = WildflowerCuratedSpecs[Idx];
		const bool bClear = IsWildflowerCandidateClear(Spec.XCm, Spec.YCm, Out);
		ensureMsgf(bClear, TEXT("Curated wildflower[%d] rejected at (%.0f, %.0f)"), Idx, Spec.XCm, Spec.YCm);
		if (bClear)
		{
			const double YawDeg = std::fmod(static_cast<double>(Idx) * 67.0, 360.0);
			Out.WildflowerBushes.Add(MakeGroundedTransform(Spec.XCm, Spec.YCm, YawDeg, Spec.Scale));
		}
	}

	// Creek Reeds along both creek banks (~85)
	constexpr int32 TargetCreekReedCount = 85;
	constexpr int32 MaxReedAttempts = 8000;
	Out.CreekReeds.Reserve(TargetCreekReedCount);
	for (int32 Attempt = 0; Attempt < MaxReedAttempts && Out.CreekReeds.Num() < TargetCreekReedCount; ++Attempt)
	{
		const double Rx = NextLcgRange(LcgState, -4600.0, 3250.0);
		const double Ry = NextLcgRange(LcgState, -600.0, 4250.0);
		if (!IsCreekReedCandidateClear(Rx, Ry, Out))
		{
			continue;
		}
		const double ReedScale = NextLcgRange(LcgState, 0.82, 1.18);
		const double ReedYaw = NextLcgRange(LcgState, 0.0, 360.0);
		Out.CreekReeds.Add(MakeGroundedTransform(Rx, Ry, ReedYaw, ReedScale, -4.0));
	}

	// 11. Dense Valley Forest (~215 trees total: 75 Pine, 95 Spruce, 45 Autumn) + inner walkable trunk colliders
	static constexpr FTreeSpecCm PineSpecs[] = {
		{ -3800.0, -3200.0, 1.10 }, { -3400.0, -2000.0, 1.00 }, { -3600.0, -600.0, 1.15 }, { -3550.0, 1550.0, 1.00 }, { -3800.0, 2200.0, 1.10 },
		{ -2800.0, -3600.0, 1.05 }, { -1600.0, -3800.0, 1.20 }, { -200.0, -3700.0, 1.05 }, { 1050.0, -3900.0, 1.15 }, { 3650.0, -3750.0, 1.10 },
		{ 3850.0, -2300.0, 1.00 }, { 4000.0, -1000.0, 1.15 }, { 4200.0, 1400.0, 1.10 }, { 3600.0, 2600.0, 1.05 }, { 3200.0, 3400.0, 1.10 },
		{ 1550.0, 4150.0, 1.00 }, { 400.0, 3400.0, 1.15 }, { -1000.0, 3300.0, 1.05 }, { -2200.0, 3700.0, 1.00 }, { -4500.0, 3550.0, 1.10 },
		{ 4500.0, -200.0, 1.15 }, { 4650.0, 1450.0, 1.05 }, { 5350.0, -280.0, 1.10 }, { 2600.0, 3200.0, 1.00 }, { -2600.0, -2400.0, 0.95 }, { 200.0, 3800.0, 1.00 },
	};
	static constexpr FTreeSpecCm SpruceSpecs[] = {
		{ -4200.0, -2600.0, 1.08 }, { -4350.0, -1300.0, 1.02 }, { -4450.0, 1550.0, 1.12 }, { -3200.0, -3200.0, 0.96 }, { -2100.0, -3950.0, 1.10 },
		{ -750.0, -4150.0, 1.04 }, { 600.0, -3900.0, 1.12 }, { 2000.0, -3900.0, 1.06 }, { 3250.0, -4050.0, 1.14 }, { 4200.0, -3000.0, 1.08 },
		{ 4400.0, -1800.0, 1.00 }, { 4400.0, 2200.0, 1.12 }, { 3800.0, 3600.0, 1.04 }, { 2550.0, 4250.0, 1.10 }, { 1000.0, 4100.0, 1.02 },
		{ -400.0, 4000.0, 1.08 }, { -1600.0, 4100.0, 1.00 }, { -2800.0, 4450.0, 1.12 }, { -4400.0, 2800.0, 1.06 }, { -2800.0, -1400.0, 0.92 },
		{ 2150.0, 3000.0, 0.94 }, { -1400.0, 2800.0, 0.90 }, { 3350.0, -2350.0, 0.95 }, { -4650.0, -680.0, 1.15 }, { 4800.0, 2800.0, 1.12 },
		{ 5450.0, 1280.0, 1.08 },
	};
	static constexpr FTreeSpecCm AutumnSpecs[] = {
		{ -1800.0, -2900.0, 0.95 }, { 600.0, -3000.0, 0.90 }, { 1850.0, 2550.0, 0.95 }, { -800.0, 2850.0, 0.90 },
		{ -2900.0, 1850.0, 0.95 }, { 3550.0, -1400.0, 0.90 }, { 1800.0, -1100.0, 0.85 }, { -2500.0, -1000.0, 0.90 },
	};

	constexpr int32 TargetPineCount = 75;
	constexpr int32 TargetSpruceCount = 95;
	constexpr int32 TargetAutumnCount = 45;
	Out.PineTrees.Reserve(TargetPineCount);
	Out.SpruceTrees.Reserve(TargetSpruceCount);
	Out.AutumnTrees.Reserve(TargetAutumnCount);

	auto AppendCheckedCuratedTrees = [&](const TCHAR* SpeciesLabel, TArray<FTransform>& Dest, const FTreeSpecCm* Specs, int32 Count, double YawStepDeg)
	{
		for (int32 Idx = 0; Idx < Count; ++Idx)
		{
			const FTreeSpecCm& Spec = Specs[Idx];
			const bool bClear = IsForestTreeCandidateClear(Spec.XCm, Spec.YCm, Out, false);
			ensureMsgf(bClear, TEXT("Curated %s[%d] rejected at (%.0f, %.0f)"), SpeciesLabel, Idx, Spec.XCm, Spec.YCm);
			if (bClear)
			{
				const double YawDeg = std::fmod(static_cast<double>(Idx) * YawStepDeg, 360.0);
				Dest.Add(MakeGroundedTransform(Spec.XCm, Spec.YCm, YawDeg, Spec.Scale));
			}
		}
	};
	AppendCheckedCuratedTrees(TEXT("Pine"), Out.PineTrees, PineSpecs, UE_ARRAY_COUNT(PineSpecs), 47.0);
	AppendCheckedCuratedTrees(TEXT("Spruce"), Out.SpruceTrees, SpruceSpecs, UE_ARRAY_COUNT(SpruceSpecs), 53.0);
	AppendCheckedCuratedTrees(TEXT("Autumn"), Out.AutumnTrees, AutumnSpecs, UE_ARRAY_COUNT(AutumnSpecs), 63.0);

	constexpr int32 MaxForestAttempts = 40000;
	for (int32 Attempt = 0;
		Attempt < MaxForestAttempts
		&& (Out.PineTrees.Num() < TargetPineCount || Out.SpruceTrees.Num() < TargetSpruceCount || Out.AutumnTrees.Num() < TargetAutumnCount);
		++Attempt)
	{
		const double Tx = NextLcgRange(LcgState, -6200.0, 6200.0);
		const double Ty = NextLcgRange(LcgState, -6200.0, 6200.0);
		const double SpeciesRoll = NextLcgUnit(LcgState);
		const double TreeYaw = NextLcgRange(LcgState, 0.0, 360.0);
		const double TreeScale = NextLcgRange(LcgState, 0.88, 1.24);
		if (!IsForestTreeCandidateClear(Tx, Ty, Out, true))
		{
			continue;
		}

		if (Out.SpruceTrees.Num() < TargetSpruceCount
			&& (SpeciesRoll < 0.45 || (Out.PineTrees.Num() >= TargetPineCount && Out.AutumnTrees.Num() >= TargetAutumnCount)))
		{
			Out.SpruceTrees.Add(MakeGroundedTransform(Tx, Ty, TreeYaw, TreeScale));
		}
		else if (Out.PineTrees.Num() < TargetPineCount
			&& (SpeciesRoll < 0.80 || Out.AutumnTrees.Num() >= TargetAutumnCount))
		{
			Out.PineTrees.Add(MakeGroundedTransform(Tx, Ty, TreeYaw, TreeScale));
		}
		else if (Out.AutumnTrees.Num() < TargetAutumnCount)
		{
			const double AutumnScale = FMath::Clamp(TreeScale * 0.90, 0.80, 1.10);
			Out.AutumnTrees.Add(MakeGroundedTransform(Tx, Ty, TreeYaw, AutumnScale));
		}
	}

	AppendTrunkBlockersForTrees(Out.TreeTrunkBlockers, Out.PineTrees);
	AppendTrunkBlockersForTrees(Out.TreeTrunkBlockers, Out.SpruceTrees);
	AppendTrunkBlockersForTrees(Out.TreeTrunkBlockers, Out.AutumnTrees);

	// Scatter remaining meadow WildflowerBushes after forest trees so none overlap tree trunks
	constexpr int32 MaxWildflowerAttempts = 15000;
	for (int32 Attempt = 0; Attempt < MaxWildflowerAttempts && Out.WildflowerBushes.Num() < TargetWildflowerCount; ++Attempt)
	{
		const double Wx = NextLcgRange(LcgState, -3400.0, 3500.0);
		const double Wy = NextLcgRange(LcgState, -3300.0, 3400.0);
		if (!IsWildflowerCandidateClear(Wx, Wy, Out))
		{
			continue;
		}
		const double WScale = NextLcgRange(LcgState, 0.84, 1.14);
		const double WYaw = NextLcgRange(LcgState, 0.0, 360.0);
		Out.WildflowerBushes.Add(MakeGroundedTransform(Wx, Wy, WYaw, WScale));
	}

	// 12. Golden-amber Fallen Leaves beneath Ancient Oak, across graveyard meadow, and under inner AutumnTrees (~55)
	constexpr int32 TargetFallenLeafCount = 55;
	Out.FallenLeaves.Reserve(TargetFallenLeafCount);

	const FVector OakLoc = Out.AncientTreeTransform.GetLocation();
	for (int32 Attempt = 0; Attempt < 800 && Out.FallenLeaves.Num() < 12; ++Attempt)
	{
		const double Ang = NextLcgRange(LcgState, 0.0, 2.0 * UE_DOUBLE_PI);
		const double RadCm = NextLcgRange(LcgState, 180.0, 560.0);
		const double Lx = OakLoc.X + RadCm * std::cos(Ang);
		const double Ly = OakLoc.Y + RadCm * std::sin(Ang);
		if (IsFallenLeavesCandidateClear(Lx, Ly, Out))
		{
			Out.FallenLeaves.Add(MakeGroundedTransform(Lx, Ly, NextLcgRange(LcgState, 0.0, 360.0), NextLcgRange(LcgState, 0.84, 1.16)));
		}
	}

	for (int32 Attempt = 0; Attempt < 1400 && Out.FallenLeaves.Num() < 27; ++Attempt)
	{
		const double Lx = NextLcgRange(LcgState, 1500.0, 2960.0);
		const double Ly = NextLcgRange(LcgState, -3180.0, -1820.0);
		if (IsFallenLeavesCandidateClear(Lx, Ly, Out))
		{
			Out.FallenLeaves.Add(MakeGroundedTransform(Lx, Ly, NextLcgRange(LcgState, 0.0, 360.0), NextLcgRange(LcgState, 0.82, 1.12)));
		}
	}

	TArray<FVector> InnerAutumnLocs;
	for (const FTransform& AutumnXf : Out.AutumnTrees)
	{
		const FVector Loc = AutumnXf.GetLocation();
		if (Loc.X >= -4000.0 && Loc.X <= 4000.0 && Loc.Y >= -4000.0 && Loc.Y <= 4000.0)
		{
			InnerAutumnLocs.Add(Loc);
		}
	}
	for (const FVector& TreeLoc : InnerAutumnLocs)
	{
		int32 PlacedUnderTree = 0;
		for (int32 Attempt = 0; Attempt < 150 && PlacedUnderTree < 3 && Out.FallenLeaves.Num() < TargetFallenLeafCount; ++Attempt)
		{
			const double Ang = NextLcgRange(LcgState, 0.0, 2.0 * UE_DOUBLE_PI);
			const double RadCm = NextLcgRange(LcgState, 110.0, 360.0);
			const double Lx = TreeLoc.X + RadCm * std::cos(Ang);
			const double Ly = TreeLoc.Y + RadCm * std::sin(Ang);
			if (IsFallenLeavesCandidateClear(Lx, Ly, Out))
			{
				Out.FallenLeaves.Add(MakeGroundedTransform(Lx, Ly, NextLcgRange(LcgState, 0.0, 360.0), NextLcgRange(LcgState, 0.84, 1.14)));
				++PlacedUnderTree;
			}
		}
	}
	for (int32 Attempt = 0; Attempt < 1500 && Out.FallenLeaves.Num() < TargetFallenLeafCount && !InnerAutumnLocs.IsEmpty(); ++Attempt)
	{
		const int32 TreeIdx = FMath::Clamp(static_cast<int32>(NextLcgUnit(LcgState) * static_cast<double>(InnerAutumnLocs.Num())), 0, InnerAutumnLocs.Num() - 1);
		const FVector& TreeLoc = InnerAutumnLocs[TreeIdx];
		const double Ang = NextLcgRange(LcgState, 0.0, 2.0 * UE_DOUBLE_PI);
		const double RadCm = NextLcgRange(LcgState, 120.0, 440.0);
		const double Lx = TreeLoc.X + RadCm * std::cos(Ang);
		const double Ly = TreeLoc.Y + RadCm * std::sin(Ang);
		if (IsFallenLeavesCandidateClear(Lx, Ly, Out))
		{
			Out.FallenLeaves.Add(MakeGroundedTransform(Lx, Ly, NextLcgRange(LcgState, 0.0, 360.0), NextLcgRange(LcgState, 0.84, 1.14)));
		}
	}

	return Out;
}
