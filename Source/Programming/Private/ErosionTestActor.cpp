#include "ErosionTestActor.h"
#include "ErosionFilter.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"

AErosionTestActor::AErosionTestActor()
{
	// Nothing to update per frame
	PrimaryActorTick.bCanEverTick = false;

	DynamicMeshComponent = CreateDefaultSubobject<UDynamicMeshComponent>(TEXT("DynamicMeshComponent"));
	RootComponent = DynamicMeshComponent;
	// Visual test only, skip collision cooking
	DynamicMeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AErosionTestActor::BeginPlay()
{
	Super::BeginPlay();
	GenerateTerrain();
}

#if WITH_EDITOR
void AErosionTestActor::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	// Every editable property affects the terrain, so regenerate on any committed change
	if (PropertyChangedEvent.ChangeType != EPropertyChangeType::Interactive)
	{
		GenerateTerrain();
	}
}
#endif

FVector3d AErosionTestActor::GetHeightAndSlope(const FVector2D& Position, double& OutRidgeMap) const
{
	// Work in normalized space where the patch is 1 unit wide, as in the original shader
	const FVector2d P = Position / Size + NoiseOffset;
	FVector3d HeightAndSlope = FErosionFilter::FractalNoise(P, NoiseFrequency, HeightOctaves, 2.0, HeightGain) * HeightAmplitude;
	OutRidgeMap = 0.0;

	if (bEnableErosion && HeightAmplitude > 0.0f)
	{
		// About -1 at valleys and 1 at peaks: the noise rarely goes beyond 60% of its amplitude
		const double FadeTarget = HeightAndSlope.X / (HeightAmplitude * 0.6);
		const FVector4d Erosion = FErosionFilter::Erode(P, HeightAndSlope, FadeTarget, ErosionSettings, OutRidgeMap);
		// Shift the whole surface proportionally to the erosion magnitude
		const double Offset = ErosionHeightOffset * Erosion.W;
		HeightAndSlope += FVector3d(Erosion.X + Offset, Erosion.Y, Erosion.Z);
	}

	// Back to cm: height scales with Size, slope (height / distance) stays the same
	return FVector3d(HeightAndSlope.X * Size, HeightAndSlope.Y, HeightAndSlope.Z);
}

FVector AErosionTestActor::GetNormal(const FVector3d& HeightAndSlope) const
{
	// Up minus slope: perpendicular to the surface
	return FVector(-HeightAndSlope.Y, -HeightAndSlope.Z, 1.0).GetSafeNormal();
}

void AErosionTestActor::GenerateTerrain()
{
	FRandomStream RandomStream(NoiseSeed);
	NoiseOffset = FVector2D(RandomStream.FRandRange(-1000.0f, 1000.0f), RandomStream.FRandRange(-1000.0f, 1000.0f));

	FDynamicMesh3 Mesh;
	BuildMesh(Mesh);

	DynamicMeshComponent->SetMesh(MoveTemp(Mesh));
	DynamicMeshComponent->SetMaterial(0, Material);
}

void AErosionTestActor::BuildMesh(UE::Geometry::FDynamicMesh3& Mesh) const
{
	// EnableAttributes() only adds UV and normal layers, color must be enabled separately
	Mesh.EnableAttributes();
	Mesh.Attributes()->EnablePrimaryColors();
	UE::Geometry::FDynamicMeshUVOverlay* UVOverlay = Mesh.Attributes()->PrimaryUV();
	UE::Geometry::FDynamicMeshNormalOverlay* NormalOverlay = Mesh.Attributes()->PrimaryNormals();
	UE::Geometry::FDynamicMeshColorOverlay* ColorOverlay = Mesh.Attributes()->PrimaryColors();

	const double StepSize = Size / Resolution;
	const double HalfSize = Size * 0.5;

	// Vertex and all overlay elements are appended in lockstep, so they share index y * (Resolution + 1) + x
	for (int32 y = 0; y <= Resolution; ++y)
	{
		for (int32 x = 0; x <= Resolution; ++x)
		{
			// Vertex position on the flat patch (cm), centered on the actor
			const FVector2D Position(-HalfSize + x * StepSize, -HalfSize + y * StepSize);

			double RidgeMap = 0.0;
			const FVector3d HeightAndSlope = GetHeightAndSlope(Position, RidgeMap);

			Mesh.AppendVertex(FVector3d(Position.X, Position.Y, HeightAndSlope.X));
			UVOverlay->AppendElement(FVector2f(x, y));
			NormalOverlay->AppendElement(FVector3f(GetNormal(HeightAndSlope)));

			const float RidgeGray = FMath::Clamp(RidgeMap * 0.5 + 0.5, 0.0, 1.0);
			const FLinearColor Color = bShowRidgeMap ? FLinearColor(RidgeGray, RidgeGray, RidgeGray) : GetHeightColor(HeightAndSlope.X);
			ColorOverlay->AppendElement(FVector4f(Color));
		}
	}

	for (int32 y = 0; y < Resolution; ++y)
	{
		for (int32 x = 0; x < Resolution; ++x)
		{
			const int32 BottomLeft = y * (Resolution + 1) + x;
			const int32 BottomRight = BottomLeft + 1;
			const int32 TopLeft = BottomLeft + Resolution + 1;
			const int32 TopRight = TopLeft + 1;

			// Winding order makes the front side face +Z
			const UE::Geometry::FIndex3i Triangles[2] = {
				UE::Geometry::FIndex3i(BottomLeft, TopLeft, BottomRight),
				UE::Geometry::FIndex3i(BottomRight, TopLeft, TopRight)
			};
			for (const UE::Geometry::FIndex3i& Triangle : Triangles)
			{
				const int32 TriangleID = Mesh.AppendTriangle(Triangle);
				UVOverlay->SetTriangle(TriangleID, Triangle);
				NormalOverlay->SetTriangle(TriangleID, Triangle);
				ColorOverlay->SetTriangle(TriangleID, Triangle);
			}
		}
	}
}

FLinearColor AErosionTestActor::GetHeightColor(float Height) const
{
	const float MaxHeight = HeightAmplitude * Size;
	if (MaxHeight <= 0.0f)
	{
		return FLinearColor(0.5f, 0.5f, 0.5f);
	}
	const float Alpha = FMath::Clamp(Height / MaxHeight * 0.5f + 0.5f, 0.0f, 1.0f);
	return FMath::Lerp(FLinearColor(0.15f, 0.15f, 0.15f), FLinearColor::White, Alpha);
}
