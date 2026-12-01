// Port of runevision's "Advanced Terrain Erosion Filter": https://www.shadertoy.com/view/wXcfWn
// Phacelle Noise and ErosionFilter copyright (c) 2025 Rune Skovbo Johansen.
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.
// Noised: gradient noise with analytical derivatives by Inigo Quilez, https://www.shadertoy.com/view/XdXBRH

#pragma once

#include "CoreMinimal.h"
#include "ErosionFilter.generated.h"

// Erosion parameters, defaults from the original shader.
// Scale-related values are in the same normalized units as the height function.
USTRUCT(BlueprintType)
struct PROGRAMMING_API FErosionSettings
{
	GENERATED_BODY()

	// Size of the effect, horizontally and vertically. Try the width of a mountain divided by 5 to 10.
	UPROPERTY(EditAnywhere, Category = "Erosion", meta = (ClampMin = "0.001"))
	double Scale = 0.15;
	// Magnitude of all octaves. Higher values also bend gullies more, giving more branching.
	UPROPERTY(EditAnywhere, Category = "Erosion", meta = (ClampMin = "0.0"))
	double Strength = 0.22;
	// 0: sharp peaks and valleys with almost no gullies, 1: full gullies but rounder peaks
	UPROPERTY(EditAnywhere, Category = "Erosion", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	double GullyWeight = 0.5;
	// Lower values restrict smaller gullies to steeper slopes
	UPROPERTY(EditAnywhere, Category = "Erosion", meta = (ClampMin = "0.0"))
	double Detail = 1.5;

	UPROPERTY(EditAnywhere, Category = "Erosion|Rounding", meta = (ClampMin = "0.0"))
	double RidgeRounding = 0.1;
	UPROPERTY(EditAnywhere, Category = "Erosion|Rounding", meta = (ClampMin = "0.0"))
	double CreaseRounding = 0.0;
	// Rounding multiplier for the input height function (lower if its noise is much larger than the gullies)
	UPROPERTY(EditAnywhere, Category = "Erosion|Rounding", meta = (ClampMin = "0.0"))
	double InputRoundingMultiplier = 0.1;
	// Rounding multiplier per octave after the first. Equal to Lacunarity gives consistent rounding.
	UPROPERTY(EditAnywhere, Category = "Erosion|Rounding", meta = (ClampMin = "0.0"))
	double OctaveRoundingMultiplier = 2.0;

	// How far from ridges and creases the erosion takes effect
	UPROPERTY(EditAnywhere, Category = "Erosion|Onset", meta = (ClampMin = "0.0"))
	double InputOnset = 1.25;
	UPROPERTY(EditAnywhere, Category = "Erosion|Onset", meta = (ClampMin = "0.0"))
	double OctaveOnset = 1.25;
	UPROPERTY(EditAnywhere, Category = "Erosion|Onset", meta = (ClampMin = "0.0"))
	double RidgeMapInputOnset = 2.8;
	UPROPERTY(EditAnywhere, Category = "Erosion|Onset", meta = (ClampMin = "0.0"))
	double RidgeMapOctaveOnset = 1.5;

	// Slope used for gully directions instead of the real one, the final terrain often differs a lot from the input
	UPROPERTY(EditAnywhere, Category = "Erosion|Slope", meta = (ClampMin = "0.0"))
	double AssumedSlope = 0.7;
	// 0: use the real input slope, 1: fully use AssumedSlope
	UPROPERTY(EditAnywhere, Category = "Erosion|Slope", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	double AssumedSlopeAmount = 1.0;

	// Cell size relative to Scale. Small: grainy gullies, large: long but chaotic gullies
	UPROPERTY(EditAnywhere, Category = "Erosion|Advanced", meta = (ClampMin = "0.01"))
	double CellScale = 0.7;
	// Phacelle normalization. High values can create loops where ridges and creases meet
	UPROPERTY(EditAnywhere, Category = "Erosion|Advanced", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	double Normalization = 0.5;
	UPROPERTY(EditAnywhere, Category = "Erosion|Advanced", meta = (ClampMin = "0", ClampMax = "10"))
	int32 Octaves = 5;
	UPROPERTY(EditAnywhere, Category = "Erosion|Advanced", meta = (ClampMin = "1.0"))
	double Lacunarity = 2.0;
	UPROPERTY(EditAnywhere, Category = "Erosion|Advanced", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	double Gain = 0.5;
};

// Result of the 3D Phacelle noise
struct FPhacelleSample3D
{
	// Normalized cosine and sine waves
	double Cos = 1.0;
	double Sin = 0.0;
	// Perpendicular to the stripes, in the tangent plane. Multiply onto Sin to get the derivative of Cos.
	FVector3d SideDir = FVector3d::ZeroVector;
};

// Stateless math functions. Horizontal coordinates and heights must use the same units.
// Height-and-slope vectors: X = height, Y = dh/dx, Z = dh/dy
class PROGRAMMING_API FErosionFilter
{
public:
	// Gradient noise, height in about [-1, 1], with exact derivatives
	static FVector3d Noised(const FVector2d& P);

	// Several octaves of Noised, derivatives included
	static FVector3d FractalNoise(const FVector2d& P, double Frequency, int32 Octaves, double Lacunarity, double Gain);

	// Stripes aligned with NormDir (must be normalized), blended from 4x4 jittered cells.
	// Returns X = cosine wave, Y = sine wave (both normalized),
	// ZW = side direction, multiply it onto Y to get the derivative of X
	static FVector4d PhacelleNoise(const FVector2d& P, const FVector2d& NormDir, double Frequency, double Offset, double Normalization);

	// Applies erosion to a height function.
	// FadeTarget: about -1 at valleys and 1 at peaks of the input terrain.
	// Returns XYZ = change in height and slope, W = total magnitude of all octaves.
	// OutRidgeMap: -1 on creases, 1 on ridges.
	static FVector4d Erode(
		const FVector2d& P, const FVector3d& InputHeightAndSlope, double FadeTarget, const FErosionSettings& Settings, double& OutRidgeMap);

	// 3D gradient noise, value in about [-1, 1].
	// Returns X = value, YZW = 3D gradient
	static FVector4d Noised3D(const FVector3d& P);

	// 3D version: jittered cells in 3D space, stripes along NormDir in the tangent plane of SurfaceNormal.
	// NormDir and SurfaceNormal must be normalized and perpendicular to each other.
	static FPhacelleSample3D PhacelleNoise3D(
		const FVector3d& P, const FVector3d& NormDir, const FVector3d& SurfaceNormal, double Frequency, double Offset, double Normalization);

private:
	// Pseudo-random vector in [-1, 1] for a grid point
	static FVector2d Hash(const FVector2d& X);

	static double Clamp01(double T) { return FMath::Clamp(T, 0.0, 1.0); }
	// Flip, raise to a power, flip back: pushes values towards 1
	static double PowInv(double T, double Power) { return 1.0 - FMath::Pow(1.0 - Clamp01(T), Power); }
	// Rises quickly, then flattens out at 1
	static double EaseOut(double T)
	{
		const double V = 1.0 - Clamp01(T);
		return 1.0 - V * V;
	}

	// Linear, but with a smooth quadratic start of the given width
	static double SmoothStart(double T, double Smoothing)
	{
		return T >= Smoothing ? T - 0.5 * Smoothing : 0.5 * T * T / Smoothing;
	}

	// Normalize, but leave near-zero vectors unchanged instead of dividing by zero
	static FVector2d SafeNormalize(const FVector2d& N)
	{
		const double Length = N.Size();
		return Length > 1e-10 ? N / Length : N;
	}

	// Quintic fade curve, smooth at 0 and 1, and its derivative
	static double Fade(double T) { return T * T * T * (T * (T * 6.0 - 15.0) + 10.0); }
	static double FadeDerivative(double T) { return 30.0 * T * T * (T * (T - 2.0) + 1.0); }
	// Pseudo-random vector in [-1, 1] for a 3D grid point
	static FVector3d Hash3D(const FVector3d& P);
};
