#pragma once

#include "CoreMinimal.h"

/** Una plataforma (base) de la arena de pruebas donde se colocara un Pokemon. */
struct FTestArenaPlatform
{
	FName Name;
	FVector Location = FVector::ZeroVector; // cm
	FVector Scale = FVector::OneVector;
};

/** Descripcion completa de la arena de pruebas de combate (valores en cm). */
struct FTestArenaSpec
{
	FString GroundMeshPath;
	FString GroundMaterialPath;
	FVector GroundLocation = FVector::ZeroVector;
	FVector GroundScale = FVector::OneVector;

	FString PlatformMeshPath;
	FString PlatformMaterialPath;
	TArray<FTestArenaPlatform> Platforms;

	FVector CameraLocation = FVector::ZeroVector;
	FVector CameraTarget = FVector::ZeroVector;
	float CameraFOV = 58.0f;

	FRotator SunRotation = FRotator::ZeroRotator;
	float SunIntensity = 8.0f;
	float SkyLightIntensity = 1.0f;
};

/** Unidades (cm) de la malla /Engine/BasicShapes/Plane. */
inline constexpr float TestArenaPlaneUnitCm = 100.0f;

/** Arena de pruebas por defecto: suelo de rejilla de 90 m, dos plataformas y camara fija de combate. */
FTestArenaSpec MakeDefaultTestArenaSpec();
