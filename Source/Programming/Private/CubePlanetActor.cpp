// Fill out your copyright notice in the Description page of Project Settings.

#include "CubePlanetActor.h"
#include "ErosionFilter.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DrawDebugHelpers.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"

// Sets default values
ACubePlanetActor::ACubePlanetActor()
{
	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = false;

	DynamicMeshComponent = CreateDefaultSubobject<UDynamicMeshComponent>(
		TEXT("DynamicMeshComponent")
	);
	RootComponent = DynamicMeshComponent;

	// Set collision, accept mouse click
	DynamicMeshComponent->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	DynamicMeshComponent->SetCollisionResponseToAllChannels(ECR_Block);
	DynamicMeshComponent->EnableComplexAsSimpleCollision();
}

// Update in Engine Editor
#if WITH_EDITOR
void ACubePlanetActor::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	// Skip while dragging the slider, only regenerate when the value is committed
	if (PropertyChangedEvent.ChangeType == EPropertyChangeType::Interactive)
	{
		return;
	}

	const FName PropertyName = PropertyChangedEvent.GetPropertyName();
	if (PropertyName == GET_MEMBER_NAME_CHECKED(ACubePlanetActor, CubeFaceResolution) ||
		PropertyName == GET_MEMBER_NAME_CHECKED(ACubePlanetActor, PlanetRadiusSize) ||
		PropertyName == GET_MEMBER_NAME_CHECKED(ACubePlanetActor, DetailFrequency) ||
		PropertyName == GET_MEMBER_NAME_CHECKED(ACubePlanetActor, DetailAmplitude) ||
		PropertyName == GET_MEMBER_NAME_CHECKED(ACubePlanetActor, NoiseSeed) ||
		PropertyName == GET_MEMBER_NAME_CHECKED(ACubePlanetActor, ContinentFrequency) ||
		PropertyName == GET_MEMBER_NAME_CHECKED(ACubePlanetActor, ContinentAmplitude) ||
		PropertyName == GET_MEMBER_NAME_CHECKED(ACubePlanetActor, SeaLevel) ||
		PropertyName == GET_MEMBER_NAME_CHECKED(ACubePlanetActor, bDebugPhacelle) ||
		PropertyName == GET_MEMBER_NAME_CHECKED(ACubePlanetActor, DebugCellFrequency))
	{
		GeneratePlanet();
	}
}
#endif

// Called when the game starts or when spawned
void ACubePlanetActor::BeginPlay()
{
	Super::BeginPlay();
	GeneratePlanet();
}

void ACubePlanetActor::GeneratePlanet()
{
	// Same seed always gives the same offset, so the same planet by using RandomStream
	FRandomStream RandomStream(NoiseSeed);
	DetailOffset = FVector(RandomStream.FRandRange(-1000.0f, 1000.0f),
	                       RandomStream.FRandRange(-1000.0f, 1000.0f),
	                       RandomStream.FRandRange(-1000.0f, 1000.0f));
	ContinentOffset = FVector(RandomStream.FRandRange(-1000.0f, 1000.0f),
	                          RandomStream.FRandRange(-1000.0f, 1000.0f),
	                          RandomStream.FRandRange(-1000.0f, 1000.0f));
	// Declare FaceMesh and generate all 6 cube faces
	FDynamicMesh3 FaceMesh;
	// Enable UV and normal overlays
	FaceMesh.EnableAttributes();
	FaceMesh.Attributes()->EnablePrimaryColors();
	GenerateCubeFace(ECubePlanetFace::CubePlanetFacePositiveX, FaceMesh);
	GenerateCubeFace(ECubePlanetFace::CubePlanetFaceNegativeX, FaceMesh);
	GenerateCubeFace(ECubePlanetFace::CubePlanetFacePositiveY, FaceMesh);
	GenerateCubeFace(ECubePlanetFace::CubePlanetFaceNegativeY, FaceMesh);
	GenerateCubeFace(ECubePlanetFace::CubePlanetFacePositiveZ, FaceMesh);
	GenerateCubeFace(ECubePlanetFace::CubePlanetFaceNegativeZ, FaceMesh);
	// void SetMesh ( UE::Geometry::FDynamicMesh3&& MoveMesh) -- UE Document -- UDynamicMesh
	DynamicMeshComponent->SetMesh(MoveTemp(FaceMesh));
	DynamicMeshComponent->SetMaterial(0, PlanetMaterial);
	// Optimization test: remove repetitive collision generation
	// DynamicMeshComponent->UpdateCollision(false);
}

void ACubePlanetActor::GenerateCubeFace(ECubePlanetFace Face, FDynamicMesh3& FaceMesh) const
{
	FVector FaceNormal, AxisA, AxisB;
	switch (Face)
	{
	case ECubePlanetFace::CubePlanetFacePositiveX:
		FaceNormal = FVector(1, 0, 0);
		AxisA = FVector(0, 1, 0);
		AxisB = FVector(0, 0, 1);
		break;
	case ECubePlanetFace::CubePlanetFaceNegativeX:
		FaceNormal = FVector(-1, 0, 0);
		AxisA = FVector(0, -1, 0);
		AxisB = FVector(0, 0, 1);
		break;
	case ECubePlanetFace::CubePlanetFacePositiveY:
		FaceNormal = FVector(0, 1, 0);
		AxisA = FVector(-1, 0, 0);
		AxisB = FVector(0, 0, 1);
		break;
	case ECubePlanetFace::CubePlanetFaceNegativeY:
		FaceNormal = FVector(0, -1, 0);
		AxisA = FVector(1, 0, 0);
		AxisB = FVector(0, 0, 1);
		break;
	case ECubePlanetFace::CubePlanetFacePositiveZ:
		FaceNormal = FVector(0, 0, 1);
		AxisA = FVector(0, 1, 0);
		AxisB = FVector(-1, 0, 0);
		break;
	case ECubePlanetFace::CubePlanetFaceNegativeZ:
		FaceNormal = FVector(0, 0, -1);
		AxisA = FVector(0, 1, 0);
		AxisB = FVector(1, 0, 0);
		break;
	}

	TArray<FVector> Vertices;
	TArray<FVector2f> UVs;
	TArray<FVector> Normals;
	TArray<FLinearColor> Colors;
	for (int32 y = 0; y <= CubeFaceResolution; ++y)
	{
		for (int32 x = 0; x <= CubeFaceResolution; ++x)
		{
			float u = static_cast<float>(x) / CubeFaceResolution * 2.0f - 1.0f;
			float v = static_cast<float>(y) / CubeFaceResolution * 2.0f - 1.0f;
			// Tangent warp: make the angle (not the position on the cube) evenly spaced, so the sphere is more uniform
			u = FMath::Tan(u * UE_PI / 4.0f);
			v = FMath::Tan(v * UE_PI / 4.0f);
			// When axis points toward the camera, the vertices are always arranged from bottom-right to top-left.
			const FVector Direction = (FaceNormal + AxisA * u + AxisB * v).GetSafeNormal();
			const FVector4d Terrain = GetRawTerrain(Direction);
			const float RawHeight = Terrain.X;
			const FVector Vertex = Direction * (PlanetRadiusSize + FMath::Max(RawHeight, SeaLevel));
			Vertices.Add(Vertex);
			UVs.Add(FVector2f(x, y));
			Normals.Add(GetTerrainNormal(Direction, Terrain));
			// Colors.Add(GetTerrainColor(RawHeight));
			Colors.Add(bDebugPhacelle ? GetPhacelleDebugColor(Direction, Terrain) : GetTerrainColor(RawHeight));
		}
	}

	TArray<int32> TrianglesVerticesIndex;
	for (int32 y = 0; y < CubeFaceResolution; ++y)
	{
		for (int32 x = 0; x < CubeFaceResolution; ++x)
		{
			int32 i = y * (CubeFaceResolution + 1) + x;
			TrianglesVerticesIndex.Add(i);
			TrianglesVerticesIndex.Add(i + CubeFaceResolution + 1);
			TrianglesVerticesIndex.Add(i + 1);
			TrianglesVerticesIndex.Add(i + 1);
			TrianglesVerticesIndex.Add(i + CubeFaceResolution + 1);
			TrianglesVerticesIndex.Add(i + CubeFaceResolution + 2);
		}
	}

	// Without vertex indexing, 'AppendTriangle' starts from zero each time it runs, resulting in the same face being generated six times.
	TArray<int32> MeshVerticesIndexes;
	UE::Geometry::FDynamicMeshUVOverlay* UVOverlay = FaceMesh.Attributes()->PrimaryUV();
	UE::Geometry::FDynamicMeshNormalOverlay* NormalOverlay = FaceMesh.Attributes()->PrimaryNormals();
	TArray<int32> UVElementIndexes;
	TArray<int32> NormalElementIndexes;
	UE::Geometry::FDynamicMeshColorOverlay* ColorOverlay = FaceMesh.Attributes()->PrimaryColors();
	TArray<int32> ColorElementIndexes;
	// change to this type of for loop to add uv and normal
	for (int32 i = 0; i < Vertices.Num(); ++i)
	{
		MeshVerticesIndexes.Add(FaceMesh.AppendVertex(Vertices[i]));
		UVElementIndexes.Add(UVOverlay->AppendElement(UVs[i]));
		// NormalElementIndexes.Add(NormalOverlay->AppendElement(FVector3f(Vertices[i].GetSafeNormal())));
		NormalElementIndexes.Add(NormalOverlay->AppendElement(FVector3f(Normals[i])));
		ColorElementIndexes.Add(ColorOverlay->AppendElement(FVector4f(Colors[i])));
	}

	// Three indexes are retrieved from the `TrianglesVerticesIndex` array to serve as the vertices of a triangle
	// Using a `for` loop with an increment of 3 allows to reach the indexes for the next triangle
	for (int32 i = 0; i < TrianglesVerticesIndex.Num(); i += 3)
	{
		const int32 A = TrianglesVerticesIndex[i];
		const int32 B = TrianglesVerticesIndex[i + 1];
		const int32 C = TrianglesVerticesIndex[i + 2];
		const int32 TriangleID = FaceMesh.AppendTriangle(MeshVerticesIndexes[A], MeshVerticesIndexes[B], MeshVerticesIndexes[C]);

		UVOverlay->SetTriangle(TriangleID, UE::Geometry::FIndex3i(UVElementIndexes[A], UVElementIndexes[B], UVElementIndexes[C]));
		NormalOverlay->SetTriangle(TriangleID, UE::Geometry::FIndex3i(NormalElementIndexes[A], NormalElementIndexes[B], NormalElementIndexes[C]));
		ColorOverlay->SetTriangle(TriangleID, UE::Geometry::FIndex3i(ColorElementIndexes[A], ColorElementIndexes[B], ColorElementIndexes[C]));
	}
}

FVector4d ACubePlanetActor::GetRawTerrain(const FVector& Direction) const
{
	// Chain rule: sampling at Direction * Frequency scales the gradient by Frequency
	auto Layer = [&Direction](double Frequency, double Amplitude, const FVector& Offset)
	{
		const FVector4d N = FErosionFilter::Noised3D(Direction * Frequency + Offset);
		return FVector4d(N.X * Amplitude, N.Y * Frequency * Amplitude, N.Z * Frequency * Amplitude, N.W * Frequency * Amplitude);
	};
	// Low frequency, large amplitude: continents and ocean basins
	const FVector4d Continent = Layer(ContinentFrequency, ContinentAmplitude, ContinentOffset);
	// Higher frequency, smaller amplitude: hills on the continents
	const FVector4d Detail = Layer(DetailFrequency, DetailAmplitude, DetailOffset);
	return Continent + Detail;
}

FVector ACubePlanetActor::GetTerrainNormal(const FVector& Direction, const FVector4d& Terrain) const
{
	// Below sea level the surface is the flat ocean
	if (Terrain.X < SeaLevel)
	{
		return Direction;
	}
	const FVector Gradient(Terrain.Y, Terrain.Z, Terrain.W);
	// Keep only the slope along the surface
	const FVector SurfaceGradient = Gradient - FVector::DotProduct(Gradient, Direction) * Direction;
	// Gradient is height change per unit of direction, divide by radius for height change per cm
	const double Radius = PlanetRadiusSize + Terrain.X;
	return (Direction - SurfaceGradient / Radius).GetSafeNormal();
}

FLinearColor ACubePlanetActor::GetTerrainColor(const float RawHeight) const
{
	if (RawHeight < SeaLevel)
	{
		// Ocean: shallow to deep blue by depth
		const float Depth = FMath::Clamp((SeaLevel - RawHeight) / ContinentAmplitude, 0.0f, 1.0f);
		return FMath::Lerp(FLinearColor(0.1f, 0.4f, 0.8f), FLinearColor(0.02f, 0.08f, 0.3f), Depth);
	}

	// Land: 0 at the coast, 1 at roughly the highest mountains
	const float Altitude = FMath::Clamp((RawHeight - SeaLevel) / ContinentAmplitude, 0.0f, 1.0f);
	if (Altitude < 0.03f)
	{
		return FLinearColor(0.76f, 0.7f, 0.5f); // Beach
	}
	if (Altitude < 0.6f)
	{
		// Grass to rock as it gets higher
		return FMath::Lerp(FLinearColor(0.2f, 0.5f, 0.15f), FLinearColor(0.4f, 0.3f, 0.2f), Altitude / 0.6f);
	}
	return FLinearColor(0.95f, 0.95f, 0.95f); // Snow
}

FLinearColor ACubePlanetActor::GetPhacelleDebugColor(const FVector& Direction, const FVector4d& Terrain) const
{
	const FVector3d Gradient(Terrain.Y, Terrain.Z, Terrain.W);
	// Downhill along the surface: the tangent part of the gradient, negated
	const FVector3d Downhill = -(Gradient - FVector3d::DotProduct(Gradient, Direction) * Direction);

	const double CellScale = 0.7;
	const FPhacelleSample3D Phacelle = FErosionFilter::PhacelleNoise3D(
		Direction * DebugCellFrequency, Downhill.GetSafeNormal(), Direction, CellScale, 0.25, 0.5);

	const float Gray = Phacelle.Cos * 0.5 + 0.5;
	return FLinearColor(Gray, Gray, Gray);
}
