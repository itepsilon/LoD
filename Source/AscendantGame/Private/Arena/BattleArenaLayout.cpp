#include "Arena/BattleArenaLayout.h"

namespace
{
	double NormalizeDegrees360(double InDegrees)
	{
		double Norm = FMath::Fmod(InDegrees, 360.0);
		if (Norm < 0.0)
		{
			Norm += 360.0;
		}
		return Norm;
	}

	FTransform MakeRingTransform(const FVector& Center, double Radius, double AngleDeg, double ZOffset, double ExtraYawDeg = 0.0, double UniformScale = 1.0)
	{
		const double Rad = FMath::DegreesToRadians(AngleDeg);
		const FVector Pos = Center + FVector(FMath::Cos(Rad) * Radius, FMath::Sin(Rad) * Radius, ZOffset);
		// Face inward toward ArenaCenter (+180 deg from radial outward angle)
		const FRotator Rot(0.0, AngleDeg + 180.0 + ExtraYawDeg, 0.0);
		return FTransform(Rot, Pos, FVector(UniformScale));
	}
}

bool FBattleArenaLayout::IsAngleInCameraCorridor(double InAngleDegrees)
{
	const double Norm = NormalizeDegrees360(InAngleDegrees);
	return Norm >= CameraCorridorMinDeg && Norm <= CameraCorridorMaxDeg;
}

FBattleArenaPlacement FBattleArenaLayout::Build(const FVector& InArenaCenter)
{
	FBattleArenaPlacement Out;
	Out.DaisTransform = FTransform(FRotator::ZeroRotator, InArenaCenter, FVector::OneVector);
	Out.RuneRingTransform = FTransform(FRotator::ZeroRotator, InArenaCenter + FVector(0.0, 0.0, 0.5), FVector::OneVector);

	// Symmetric 10-column horseshoe: 5 around -Y/flanks and symmetric pairs at +/-X
	const double SymmetricColumnAngles[10] = { 15.0, 42.0, 138.0, 165.0, 195.0, 225.0, 255.0, 285.0, 315.0, 345.0 };
	Out.ColumnTransforms.Reserve(10);
	for (double Deg : SymmetricColumnAngles)
	{
		Out.ColumnTransforms.Add(MakeRingTransform(InArenaCenter, ColumnRadius, Deg, 0.0));
	}

	// 4 broken arch lintels spanning rear (-Y) and far flank bays at Z = 430 cm
	const double ArchAngles[4] = { 151.5, 210.0, 270.0, 328.5 };
	Out.BrokenArchTransforms.Reserve(4);
	for (double Deg : ArchAngles)
	{
		// Tangent alignment (+90 deg) so lintel spans along the colonnade arc
		Out.BrokenArchTransforms.Add(MakeRingTransform(InArenaCenter, ColumnRadius, Deg, 430.0, 90.0));
	}

	// 10 low carved balustrade curbs spanning perimeter bays
	const double BalustradeAngles[10] = { 0.0, 28.5, 151.5, 180.0, 210.0, 240.0, 270.0, 300.0, 330.0, 90.0 };
	Out.BalustradeTransforms.Reserve(10);
	for (double Deg : BalustradeAngles)
	{
		Out.BalustradeTransforms.Add(MakeRingTransform(InArenaCenter, BalustradeRadius, Deg, 0.0, 90.0));
	}

	// 6 warm flame braziers framing the combat stage outside the +Y camera corridor
	const double BrazierAngles[6] = { 28.0, 152.0, 204.0, 248.0, 292.0, 336.0 };
	Out.BrazierTransforms.Reserve(6);
	Out.BrazierLightLocations.Reserve(6);
	for (double Deg : BrazierAngles)
	{
		const FTransform BrazierXf = MakeRingTransform(InArenaCenter, BrazierRadius, Deg, 0.0);
		Out.BrazierTransforms.Add(BrazierXf);
		Out.BrazierLightLocations.Add(BrazierXf.GetLocation() + FVector(0.0, 0.0, 162.0));
	}

	// 8 levitating outer monolith shards encircling the horizon backdrop
	const double MonolithAngles[8] = { 18.0, 162.0, 196.0, 228.0, 256.0, 284.0, 312.0, 342.0 };
	const double MonolithRadii[8] = { 1740.0, 1740.0, 1860.0, 1700.0, 1920.0, 1920.0, 1700.0, 1860.0 };
	const double MonolithHeights[8] = { 210.0, 225.0, 320.0, 260.0, 390.0, 375.0, 255.0, 315.0 };
	Out.MonolithTransforms.Reserve(8);
	Out.MonolithBobPhases.Reserve(8);
	for (int32 Idx = 0; Idx < 8; ++Idx)
	{
		FTransform MonoXf = MakeRingTransform(
			InArenaCenter,
			MonolithRadii[Idx],
			MonolithAngles[Idx],
			MonolithHeights[Idx],
			0.0,
			(Idx % 2 == 0) ? 1.0 : 0.86);
		const FRotator Tilted(
			(Idx % 2 == 0) ? 7.0 : -6.0,
			MonoXf.Rotator().Yaw,
			(Idx % 3 == 0) ? 5.0 : -4.0);
		MonoXf.SetRotation(Tilted.Quaternion());
		Out.MonolithTransforms.Add(MonoXf);
		Out.MonolithBobPhases.Add(static_cast<float>(Idx) * 0.785398f);
	}

	return Out;
}

float FBattleArenaLayout::EvaluateMonolithZOffset(double InTimeSeconds, float InPhaseRadians)
{
	return static_cast<float>(FMath::Sin(InTimeSeconds * 1.15 + static_cast<double>(InPhaseRadians))) * 22.0f;
}

float FBattleArenaLayout::EvaluateBrazierFlickerMultiplier(double InTimeSeconds, int32 InBrazierIndex)
{
	const double Phase = static_cast<double>(InBrazierIndex) * 1.37;
	const double WaveA = FMath::Sin(InTimeSeconds * 7.3 + Phase) * 0.07;
	const double WaveB = FMath::Sin(InTimeSeconds * 13.1 + Phase * 1.9) * 0.05;
	return FMath::Clamp(static_cast<float>(1.0 + WaveA + WaveB), 0.85f, 1.15f);
}
