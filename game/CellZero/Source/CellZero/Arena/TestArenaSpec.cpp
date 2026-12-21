#include "Arena/TestArenaSpec.h"

FTestArenaSpec MakeDefaultTestArenaSpec()
{
	FTestArenaSpec Spec;

	Spec.GroundMeshPath = TEXT("/Engine/BasicShapes/Plane.Plane");
	Spec.GroundMaterialPath = TEXT("/Engine/EngineMaterials/WorldGridMaterial.WorldGridMaterial");
	Spec.GroundLocation = FVector(0.0, 0.0, 0.0);
	Spec.GroundScale = FVector(90.0, 90.0, 1.0); // 90 m x 90 m

	Spec.PlatformMeshPath = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
	Spec.PlatformMaterialPath = TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial");

	FTestArenaPlatform Player;
	Player.Name = FName(TEXT("PlayerPlatform"));
	Player.Location = FVector(-250.0, -150.0, 6.0);
	Player.Scale = FVector(3.3, 3.3, 0.12);
	Spec.Platforms.Add(Player);

	FTestArenaPlatform Enemy;
	Enemy.Name = FName(TEXT("EnemyPlatform"));
	Enemy.Location = FVector(270.0, 130.0, 6.0);
	Enemy.Scale = FVector(2.8, 2.8, 0.12);
	Spec.Platforms.Add(Enemy);

	Spec.CameraLocation = FVector(-700.0, -30.0, 215.0);
	Spec.CameraTarget = FVector(0.0, 40.0, 105.0);
	Spec.CameraFOV = 58.0f;

	Spec.SunRotation = FRotator(-42.0, -35.0, 0.0);
	Spec.SunIntensity = 8.0f;
	Spec.SkyLightIntensity = 1.0f;

	return Spec;
}
