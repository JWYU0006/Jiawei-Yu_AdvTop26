// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "Components/DynamicMeshComponent.h"

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CubePlanetActor.generated.h"

// This enum needs to be before 'class PROGRAMMING_API ACubePlanetActor : public AActor'
enum class ECubePlanetFace // ECubeFace conflicts with an existing UE enumeration
{
	CubePlanetFacePositiveX, CubePlanetFaceNegativeX,
	CubePlanetFacePositiveY, CubePlanetFaceNegativeY,
	CubePlanetFacePositiveZ, CubePlanetFaceNegativeZ
};

UCLASS()
class PROGRAMMING_API ACubePlanetActor : public AActor
{
	GENERATED_BODY()

	// -- Initialization --
	// Add a DynamicMeshComponent to this Actor
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UDynamicMeshComponent> DynamicMeshComponent;

	// -- Customizable settings --
	UPROPERTY(EditAnywhere, category = "CubePlanet", meta = (ClampMin = "2", ClampMax = "256"))
	int32 CubeFaceResolution = 128;
	UPROPERTY(EditAnywhere, category = "CubePlanet", meta = (ClampMin = "1.0"))
	float PlanetRadiusSize = 5000.0f;
	UPROPERTY(EditAnywhere, category = "CubePlanet")
	TObjectPtr<UMaterialInterface> PlanetMaterial;
	// -- Terrain
	UPROPERTY(EditAnywhere, Category = "CubePlanet|Terrain", meta = (ClampMin = "0.0"))
	float DetailFrequency = 2.0f;
	UPROPERTY(EditAnywhere, Category = "CubePlanet|Terrain", meta = (ClampMin = "0.0"))
	float DetailAmplitude = 300.0f;
	UPROPERTY(EditAnywhere, Category = "CubePlanet|Terrain")
	int32 NoiseSeed = 0;
	UPROPERTY(EditAnywhere, Category = "CubePlanet|Terrain", meta = (ClampMin = "0.0"))
	float ContinentFrequency = 1.0f;
	UPROPERTY(EditAnywhere, Category = "CubePlanet|Terrain", meta = (ClampMin = "0.0"))
	float ContinentAmplitude = 600.0f;
	UPROPERTY(EditAnywhere, Category = "CubePlanet|Terrain")
	float SeaLevel = 0.0f;
	// Show raw 3D Phacelle stripes instead of terrain color
	UPROPERTY(EditAnywhere, Category = "CubePlanet|Debug")
	bool bDebugPhacelle = false;
	// Number of Phacelle cells per unit of the unit sphere
	UPROPERTY(EditAnywhere, Category = "CubePlanet|Debug", meta = (ClampMin = "0.1"))
	float DebugCellFrequency = 10.0f;

	FVector DetailOffset = FVector::ZeroVector;
	FVector ContinentOffset = FVector::ZeroVector;

public:
	// Sets default values for this actor's properties
	ACubePlanetActor();

	// Only for collision test
	// virtual void Tick(float DeltaTime) override;

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

	// Declare a global PlayerController variable
	UPROPERTY()
	APlayerController* PlayerController = nullptr;

	// Function that generate a cube face based on CubeFaceResolution
	void GenerateCubeFace(ECubePlanetFace Face, FDynamicMesh3& FaceMesh) const;

	// Terrain before ocean flattening. X = height (cm), YZW = 3D gradient with respect to the direction
	FVector4d GetRawTerrain(const FVector& Direction) const;
	// Surface normal from the gradient, flat at the ocean surface
	FVector GetTerrainNormal(const FVector& Direction, const FVector4d& Terrain) const;

	FLinearColor GetTerrainColor(float RawHeight) const;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

	UFUNCTION(CallInEditor, Category = "CubePlanet")
	void GeneratePlanet();
	
	FLinearColor GetPhacelleDebugColor(const FVector& Direction, const FVector4d& Terrain) const;
};
