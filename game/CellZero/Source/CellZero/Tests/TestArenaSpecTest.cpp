// Tests de la spec de la arena de pruebas de combate (CellZero.Arena).
#include "Misc/AutomationTest.h"
#include "Arena/TestArenaSpec.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTestArenaSpecHasTwoPlatformsTest, "CellZero.Arena.SpecHasTwoPlatforms",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTestArenaSpecHasTwoPlatformsTest::RunTest(const FString& Parameters)
{
	const FTestArenaSpec Spec = MakeDefaultTestArenaSpec();
	TestEqual(TEXT("Numero de plataformas"), Spec.Platforms.Num(), 2);
	if (Spec.Platforms.Num() == 2)
	{
		TestEqual(TEXT("Nombre plataforma 0"), Spec.Platforms[0].Name.ToString(), FString(TEXT("PlayerPlatform")));
		TestEqual(TEXT("Nombre plataforma 1"), Spec.Platforms[1].Name.ToString(), FString(TEXT("EnemyPlatform")));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTestArenaSpecPlatformsSitOnGroundTest, "CellZero.Arena.PlatformsSitOnGround",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTestArenaSpecPlatformsSitOnGroundTest::RunTest(const FString& Parameters)
{
	const FTestArenaSpec Spec = MakeDefaultTestArenaSpec();
	const float GroundHalfX = Spec.GroundScale.X * TestArenaPlaneUnitCm * 0.5f;
	const float GroundHalfY = Spec.GroundScale.Y * TestArenaPlaneUnitCm * 0.5f;
	for (const FTestArenaPlatform& Platform : Spec.Platforms)
	{
		const float Radius = 50.0f * Platform.Scale.X;
		const float BottomZ = Platform.Location.Z - 50.0f * Platform.Scale.Z;
		TestTrue(*FString::Printf(TEXT("%s: la base de la plataforma toca el suelo"), *Platform.Name.ToString()), FMath::IsNearlyZero(BottomZ, 0.01f));
		TestTrue(*FString::Printf(TEXT("%s: dentro del suelo en X"), *Platform.Name.ToString()), FMath::Abs(Platform.Location.X) + Radius <= GroundHalfX);
		TestTrue(*FString::Printf(TEXT("%s: dentro del suelo en Y"), *Platform.Name.ToString()), FMath::Abs(Platform.Location.Y) + Radius <= GroundHalfY);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTestArenaSpecCameraFramesPlatformsTest, "CellZero.Arena.CameraFramesBothPlatforms",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTestArenaSpecCameraFramesPlatformsTest::RunTest(const FString& Parameters)
{
	const FTestArenaSpec Spec = MakeDefaultTestArenaSpec();
	const FVector ViewDir = (Spec.CameraTarget - Spec.CameraLocation).GetSafeNormal();
	TestTrue(TEXT("La camara mira hacia +X"), ViewDir.X > 0.8f);
	TestTrue(TEXT("La camara esta detras de la plataforma del jugador"), Spec.Platforms.Num() > 0 && Spec.CameraLocation.X < Spec.Platforms[0].Location.X);
	for (const FTestArenaPlatform& Platform : Spec.Platforms)
	{
		const float Forward = FVector::DotProduct(Platform.Location - Spec.CameraLocation, ViewDir);
		TestTrue(*FString::Printf(TEXT("%s delante de la camara"), *Platform.Name.ToString()), Forward > 0.0f);
	}
	TestTrue(TEXT("FOV razonable"), Spec.CameraFOV >= 40.0f && Spec.CameraFOV <= 75.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTestArenaSpecSunAndSkyLitTest, "CellZero.Arena.SunAndSkyAreLit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTestArenaSpecSunAndSkyLitTest::RunTest(const FString& Parameters)
{
	const FTestArenaSpec Spec = MakeDefaultTestArenaSpec();
	TestTrue(TEXT("Pitch del sol"), Spec.SunRotation.Pitch >= -80.0f && Spec.SunRotation.Pitch <= -20.0f);
	TestTrue(TEXT("Intensidad del sol"), Spec.SunIntensity > 0.0f);
	TestTrue(TEXT("Intensidad del skylight"), Spec.SkyLightIntensity > 0.0f);
	TestTrue(TEXT("Malla de suelo en /Engine"), Spec.GroundMeshPath.StartsWith(TEXT("/Engine/")));
	TestTrue(TEXT("Malla de plataforma en /Engine"), Spec.PlatformMeshPath.StartsWith(TEXT("/Engine/")));
	return true;
}
