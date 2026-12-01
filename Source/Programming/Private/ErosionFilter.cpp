#include "ErosionFilter.h"

FVector2d FErosionFilter::Hash(const FVector2d& X)
{
	const FVector2d K(0.3183099, 0.3678794);
	const FVector2d Y = X * K + FVector2d(K.Y, K.X);
	// Shared inner term of both components
	const double Inner = FMath::Frac(Y.X * Y.Y * (Y.X + Y.Y));
	return FVector2d(
		-1.0 + 2.0 * FMath::Frac(16.0 * K.X * Inner),
		-1.0 + 2.0 * FMath::Frac(16.0 * K.Y * Inner));
}

FVector3d FErosionFilter::Noised(const FVector2d& P)
{
	// Integer cell and position inside the cell
	const FVector2d I(FMath::FloorToDouble(P.X), FMath::FloorToDouble(P.Y));
	const FVector2d F = P - I;


	// Quintic fade curve and its derivative
	auto FadeDerivative = [](double T) { return 30.0 * T * T * (T * (T - 2.0) + 1.0); };

	// Quintic fade curve and its derivative
	const FVector2d U(Fade(F.X), Fade(F.Y));
	const FVector2d DU(FadeDerivative(F.X), FadeDerivative(F.Y));

	// Random gradients at the four cell corners
	const FVector2d GA = Hash(I + FVector2d(0.0, 0.0));
	const FVector2d GB = Hash(I + FVector2d(1.0, 0.0));
	const FVector2d GC = Hash(I + FVector2d(0.0, 1.0));
	const FVector2d GD = Hash(I + FVector2d(1.0, 1.0));

	// Each corner's contribution: its gradient dotted with the offset from that corner
	const double VA = FVector2d::DotProduct(GA, F - FVector2d(0.0, 0.0));
	const double VB = FVector2d::DotProduct(GB, F - FVector2d(1.0, 0.0));
	const double VC = FVector2d::DotProduct(GC, F - FVector2d(0.0, 1.0));
	const double VD = FVector2d::DotProduct(GD, F - FVector2d(1.0, 1.0));

	// Bilinear blend of the four corners, weighted by the fade curve
	const double Cross = VA - VB - VC + VD;
	const double Value = VA + U.X * (VB - VA) + U.Y * (VC - VA) + U.X * U.Y * Cross;

	// Derivative of the blend above (product rule)
	const FVector2d Gradient =
		GA + (GB - GA) * U.X + (GC - GA) * U.Y + (GA - GB - GC + GD) * (U.X * U.Y)
		+ DU * (FVector2d(U.Y, U.X) * Cross + FVector2d(VB - VA, VC - VA));

	return FVector3d(Value, Gradient.X, Gradient.Y);
}

FVector3d FErosionFilter::FractalNoise(const FVector2d& P, double Frequency, int32 Octaves, double Lacunarity, double Gain)
{
	FVector3d Sum = FVector3d::ZeroVector;
	double Amplitude = 1.0;
	for (int32 i = 0; i < Octaves; ++i)
	{
		const FVector3d N = Noised(P * Frequency);
		// Sampling at P * Frequency makes the slope Frequency times steeper (chain rule)
		Sum += FVector3d(N.X, N.Y * Frequency, N.Z * Frequency) * Amplitude;
		Amplitude *= Gain;
		Frequency *= Lacunarity;
	}
	return Sum;
}

FVector4d FErosionFilter::PhacelleNoise(const FVector2d& P, const FVector2d& NormDir, double Frequency, double Offset, double Normalization)
{
	// Perpendicular to the stripes, length = angular frequency of the waves
	const FVector2d SideDir = FVector2d(-NormDir.Y, NormDir.X) * Frequency * UE_DOUBLE_TWO_PI;
	const double PhaseOffset = Offset * UE_DOUBLE_TWO_PI;

	const FVector2d PInt(FMath::FloorToDouble(P.X), FMath::FloorToDouble(P.Y));
	const FVector2d PFrac = P - PInt;

	FVector2d PhaseDir = FVector2d::ZeroVector;
	double WeightSum = 0.0;
	// 4x4 cells around P: any cell further away is at least 1.5 units from P and has zero weight
	for (int32 i = -1; i <= 2; ++i)
	{
		for (int32 j = -1; j <= 2; ++j)
		{
			const FVector2d GridOffset(i, j);
			// Cell point = grid point + random offset in [-0.5, 0.5]
			const FVector2d RandomOffset = Hash(PInt + GridOffset) * 0.5;
			// Same as P - CellPoint, but computed from the small fractional part for precision
			const FVector2d VectorFromCellPoint = PFrac - GridOffset - RandomOffset;

			// Bell-shaped weight: 1 at the cell point, 0 at distance 1.5
			const double SqrDist = VectorFromCellPoint.SizeSquared();
			const double Weight = FMath::Max(0.0, FMath::Exp(-SqrDist * 2.0) - 0.01111);
			WeightSum += Weight;

			// Phase measured from this cell's point, so each cell has its own stripe positions
			const double WaveInput = FVector2d::DotProduct(VectorFromCellPoint, SideDir) + PhaseOffset;
			PhaseDir += FVector2d(FMath::Cos(WaveInput), FMath::Sin(WaveInput)) * Weight;
		}
	}

	const FVector2d Interpolated = PhaseDir / WeightSum;
	// Blending shortens the (cos, sin) vector, scale it back towards length 1
	const double Magnitude = FMath::Max(1.0 - Normalization, Interpolated.Size());
	const FVector2d Normalized = Interpolated / Magnitude;
	return FVector4d(Normalized.X, Normalized.Y, SideDir.X, SideDir.Y);
}

FPhacelleSample3D FErosionFilter::PhacelleNoise3D(
	const FVector3d& P, const FVector3d& NormDir, const FVector3d& SurfaceNormal, double Frequency, double Offset, double Normalization)
{
	FPhacelleSample3D Result;
	// In the tangent plane, perpendicular to the stripes. On a flat plane with normal +Z this equals the 2D (-y, x)
	Result.SideDir = FVector3d::CrossProduct(SurfaceNormal, NormDir) * Frequency * UE_DOUBLE_TWO_PI;
	const double PhaseOffset = Offset * UE_DOUBLE_TWO_PI;

	const FVector3d PInt(FMath::FloorToDouble(P.X), FMath::FloorToDouble(P.Y), FMath::FloorToDouble(P.Z));
	const FVector3d PFrac = P - PInt;

	FVector2d PhaseDir = FVector2d::ZeroVector;
	double WeightSum = 0.0;
	// 4x4x4 cells around P: any cell further away is at least 1.5 units from P
	for (int32 i = -1; i <= 2; ++i)
	{
		for (int32 j = -1; j <= 2; ++j)
		{
			for (int32 k = -1; k <= 2; ++k)
			{
				const FVector3d GridOffset(i, j, k);
				const FVector3d RandomOffset = Hash3D(PInt + GridOffset) * 0.5;
				const FVector3d VectorFromCellPoint = PFrac - GridOffset - RandomOffset;

				// Weight is zero beyond distance 1.5: skip the exp and trig for those cells
				const double SqrDist = VectorFromCellPoint.SizeSquared();
				if (SqrDist >= 2.25)
				{
					continue;
				}
				const double Weight = FMath::Max(0.0, FMath::Exp(-SqrDist * 2.0) - 0.01111);
				WeightSum += Weight;

				const double WaveInput = FVector3d::DotProduct(VectorFromCellPoint, Result.SideDir) + PhaseOffset;
				PhaseDir += FVector2d(FMath::Cos(WaveInput), FMath::Sin(WaveInput)) * Weight;
			}
		}
	}

	// In 3D the nearest cell point can be up to sqrt(3) away, so in rare cases every weight is zero
	if (WeightSum <= 0.0)
	{
		return Result;
	}

	const FVector2d Interpolated = PhaseDir / WeightSum;
	const double Magnitude = FMath::Max(1.0 - Normalization, Interpolated.Size());
	Result.Cos = Interpolated.X / Magnitude;
	Result.Sin = Interpolated.Y / Magnitude;
	return Result;
}

FVector4d FErosionFilter::Erode(
	const FVector2d& P, const FVector3d& InputHeightAndSlope, double FadeTarget, const FErosionSettings& Settings, double& OutRidgeMap)
{
	double Strength = Settings.Strength * Settings.Scale;
	FadeTarget = FMath::Clamp(FadeTarget, -1.0, 1.0);

	FVector3d HeightAndSlope = InputHeightAndSlope;
	double Frequency = 1.0 / (Settings.Scale * Settings.CellScale);
	const FVector2d InputSlope(InputHeightAndSlope.Y, InputHeightAndSlope.Z);
	const double SlopeLength = FMath::Max(InputSlope.Size(), 1e-10);
	double Magnitude = 0.0;
	double RoundingMultiplier = 1.0;

	// Mask from 0 (flat: fade to FadeTarget) to 1 (sloped: full gullies), accumulated over all octaves
	const double RoundingForInput = FMath::Lerp(Settings.CreaseRounding, Settings.RidgeRounding, Clamp01(FadeTarget + 0.5))
		* Settings.InputRoundingMultiplier;
	double CombiMask = EaseOut(SmoothStart(SlopeLength * Settings.InputOnset, RoundingForInput * Settings.InputOnset));

	double RidgeMapCombiMask = EaseOut(SlopeLength * Settings.RidgeMapInputOnset);
	double RidgeMapFadeTarget = FadeTarget;

	// Slope used to orient the gullies: mix of the real slope and the assumed slope length
	const FVector2d AssumedSlope = InputSlope / SlopeLength * Settings.AssumedSlope;
	FVector2d GullySlope = InputSlope + (AssumedSlope - InputSlope) * Settings.AssumedSlopeAmount;

	for (int32 i = 0; i < Settings.Octaves; ++i)
	{
		const FVector4d Phacelle = PhacelleNoise(P * Frequency, SafeNormalize(GullySlope), Settings.CellScale, 0.25, Settings.Normalization);
		// Times Frequency since P was scaled by it (chain rule), negated since slopes point downhill
		const FVector2d SideDir = FVector2d(Phacelle.Z, Phacelle.W) * -Frequency;
		// How steep this octave's gullies are at P, from 0 to 1
		const double Sloping = FMath::Abs(Phacelle.Y);

		// Let this octave bend the next octaves' directions: this is what creates branching
		GullySlope += SideDir * (FMath::Sign(Phacelle.Y) * Strength * Settings.GullyWeight);

		// Height in X (-1 to 1), derivative in YZ
		const FVector3d Gullies(Phacelle.X, Phacelle.Y * SideDir.X, Phacelle.Y * SideDir.Y);
		// Flat areas fade towards FadeTarget instead of getting gullies
		const FVector3d FadeTo(FadeTarget, 0.0, 0.0);
		const FVector3d FadedGullies = FadeTo + (Gullies * Settings.GullyWeight - FadeTo) * CombiMask;
		HeightAndSlope += FadedGullies * Strength;
		Magnitude += Strength;

		// This octave's ridges and creases become the targets for the next octave
		FadeTarget = FadedGullies.X;

		// Flat spots of this octave (its ridges and creases) also mask the next octaves
		const double RoundingForOctave = FMath::Lerp(Settings.CreaseRounding, Settings.RidgeRounding, Clamp01(Phacelle.X + 0.5))
			* RoundingMultiplier;
		const double NewMask = EaseOut(SmoothStart(Sloping * Settings.OctaveOnset, RoundingForOctave * Settings.OctaveOnset));
		CombiMask = PowInv(CombiMask, Settings.Detail) * NewMask;

		RidgeMapFadeTarget = FMath::Lerp(RidgeMapFadeTarget, Gullies.X, RidgeMapCombiMask);
		RidgeMapCombiMask *= EaseOut(Sloping * Settings.RidgeMapOctaveOnset);

		Strength *= Settings.Gain;
		Frequency *= Settings.Lacunarity;
		RoundingMultiplier *= Settings.OctaveRoundingMultiplier;
	}

	OutRidgeMap = RidgeMapFadeTarget * (1.0 - RidgeMapCombiMask);
	const FVector3d Delta = HeightAndSlope - InputHeightAndSlope;
	return FVector4d(Delta.X, Delta.Y, Delta.Z, Magnitude);
}

FVector3d FErosionFilter::Hash3D(const FVector3d& P)
{
	// Common sine-based hash used in many Shadertoy shaders
	const FVector3d Q(
		FVector3d::DotProduct(P, FVector3d(127.1, 311.7, 74.7)),
		FVector3d::DotProduct(P, FVector3d(269.5, 183.3, 246.1)),
		FVector3d::DotProduct(P, FVector3d(113.5, 271.9, 124.6)));
	return FVector3d(
		-1.0 + 2.0 * FMath::Frac(FMath::Sin(Q.X) * 43758.5453123),
		-1.0 + 2.0 * FMath::Frac(FMath::Sin(Q.Y) * 43758.5453123),
		-1.0 + 2.0 * FMath::Frac(FMath::Sin(Q.Z) * 43758.5453123));
}

FVector4d FErosionFilter::Noised3D(const FVector3d& P)
{
	const FVector3d I(FMath::FloorToDouble(P.X), FMath::FloorToDouble(P.Y), FMath::FloorToDouble(P.Z));
	const FVector3d F = P - I;
	const FVector3d U(Fade(F.X), Fade(F.Y), Fade(F.Z));
	const FVector3d DU(FadeDerivative(F.X), FadeDerivative(F.Y), FadeDerivative(F.Z));

	// 8 cube corners, named by offset: A=000 B=100 C=010 D=110 E=001 F=101 G=011 H=111
	const FVector3d GA = Hash3D(I + FVector3d(0, 0, 0));
	const FVector3d GB = Hash3D(I + FVector3d(1, 0, 0));
	const FVector3d GC = Hash3D(I + FVector3d(0, 1, 0));
	const FVector3d GD = Hash3D(I + FVector3d(1, 1, 0));
	const FVector3d GE = Hash3D(I + FVector3d(0, 0, 1));
	const FVector3d GF = Hash3D(I + FVector3d(1, 0, 1));
	const FVector3d GG = Hash3D(I + FVector3d(0, 1, 1));
	const FVector3d GH = Hash3D(I + FVector3d(1, 1, 1));

	const double VA = FVector3d::DotProduct(GA, F - FVector3d(0, 0, 0));
	const double VB = FVector3d::DotProduct(GB, F - FVector3d(1, 0, 0));
	const double VC = FVector3d::DotProduct(GC, F - FVector3d(0, 1, 0));
	const double VD = FVector3d::DotProduct(GD, F - FVector3d(1, 1, 0));
	const double VE = FVector3d::DotProduct(GE, F - FVector3d(0, 0, 1));
	const double VF = FVector3d::DotProduct(GF, F - FVector3d(1, 0, 1));
	const double VG = FVector3d::DotProduct(GG, F - FVector3d(0, 1, 1));
	const double VH = FVector3d::DotProduct(GH, F - FVector3d(1, 1, 1));

	// Trilinear blend coefficients: K1-K3 single axis, K4-K6 axis pairs, K7 all three
	const double K1 = VB - VA;
	const double K2 = VC - VA;
	const double K3 = VE - VA;
	const double K4 = VA - VB - VC + VD; // XY
	const double K5 = VA - VC - VE + VG; // YZ
	const double K6 = VA - VB - VE + VF; // ZX
	const double K7 = -VA + VB + VC - VD + VE - VF - VG + VH; // XYZ

	const double Value = VA + U.X * K1 + U.Y * K2 + U.Z * K3 + U.X * U.Y * K4 + U.Y * U.Z * K5 + U.Z * U.X * K6 + U.X * U.Y * U.Z * K7;

	// Product rule, part 1: the same blend applied to the corner gradients
	const FVector3d GradientBlend = GA + (GB - GA) * U.X + (GC - GA) * U.Y + (GE - GA) * U.Z
		+ (GA - GB - GC + GD) * (U.X * U.Y) + (GA - GC - GE + GG) * (U.Y * U.Z) + (GA - GB - GE + GF) * (U.Z * U.X)
		+ (-GA + GB + GC - GD + GE - GF - GG + GH) * (U.X * U.Y * U.Z);
	// Product rule, part 2: derivative of the blend weights along each axis
	const FVector3d WeightDerivative(
		DU.X * (K1 + U.Y * K4 + U.Z * K6 + U.Y * U.Z * K7),
		DU.Y * (K2 + U.Z * K5 + U.X * K4 + U.Z * U.X * K7),
		DU.Z * (K3 + U.X * K6 + U.Y * K5 + U.X * U.Y * K7));

	const FVector3d Gradient = GradientBlend + WeightDerivative;
	return FVector4d(Value, Gradient.X, Gradient.Y, Gradient.Z);
}
