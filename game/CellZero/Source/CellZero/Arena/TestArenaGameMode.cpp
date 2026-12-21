#include "Arena/TestArenaGameMode.h"
#include "Arena/TestArenaSpec.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "TimerManager.h"
#include "UnrealClient.h"

ATestArenaGameMode::ATestArenaGameMode()
{
	DefaultPawnClass = nullptr;
	HUDClass = nullptr;
}

bool ATestArenaGameMode::TryParseArenaShotName(const FString& InCommandLine, FString& OutFileName)
{
	const FString Key = TEXT("-arenashot=");
	const int32 KeyIdx = InCommandLine.Find(Key, ESearchCase::IgnoreCase);
	if (KeyIdx == INDEX_NONE)
	{
		return false;
	}
	const int32 Start = KeyIdx + Key.Len();
	int32 End = Start;
	while (End < InCommandLine.Len() && !FChar::IsWhitespace(InCommandLine[End]))
	{
		++End;
	}
	FString Value = InCommandLine.Mid(Start, End - Start);
	Value.TrimQuotesInline();
	if (Value.IsEmpty())
	{
		return false;
	}
	OutFileName = Value;
	return true;
}

void ATestArenaGameMode::StartPlay()
{
	Super::StartPlay();
	BuildTestArena();

	if (TryParseArenaShotName(FCommandLine::Get(), PendingShotName))
	{
		GetWorldTimerManager().SetTimer(ShotTimer, this, &ATestArenaGameMode::HandleArenaShot, 2.0f, false);
		GetWorldTimerManager().SetTimer(QuitTimer, this, &ATestArenaGameMode::HandleShotQuit, 4.0f, false);
	}
}

static AStaticMeshActor* SpawnArenaMesh(UWorld* World, const FString& MeshPath, const FString& MaterialPath, const FVector& Location, const FVector& Scale)
{
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *MeshPath);
	UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, *MaterialPath);
	if (!Mesh)
	{
		UE_LOG(LogTemp, Error, TEXT("TestArena: no se pudo cargar la malla %s"), *MeshPath);
		return nullptr;
	}
	AStaticMeshActor* Actor = World->SpawnActor<AStaticMeshActor>(Location, FRotator::ZeroRotator);
	if (!Actor)
	{
		return nullptr;
	}
	Actor->SetMobility(EComponentMobility::Movable);
	UStaticMeshComponent* Comp = Actor->GetStaticMeshComponent();
	Comp->SetStaticMesh(Mesh);
	if (Material)
	{
		Comp->SetMaterial(0, Material);
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("TestArena: no se pudo cargar el material %s"), *MaterialPath);
	}
	Actor->SetActorLocation(Location);
	Actor->SetActorScale3D(Scale);
	return Actor;
}

void ATestArenaGameMode::BuildTestArena()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const FTestArenaSpec Spec = MakeDefaultTestArenaSpec();

	// Suelo de rejilla y plataformas
	SpawnArenaMesh(World, Spec.GroundMeshPath, Spec.GroundMaterialPath, Spec.GroundLocation, Spec.GroundScale);
	for (const FTestArenaPlatform& Platform : Spec.Platforms)
	{
		SpawnArenaMesh(World, Spec.PlatformMeshPath, Spec.PlatformMaterialPath, Platform.Location, Platform.Scale);
	}

	// Sol
	if (ADirectionalLight* Sun = World->SpawnActor<ADirectionalLight>(FVector::ZeroVector, Spec.SunRotation))
	{
		if (UDirectionalLightComponent* SunComp = Cast<UDirectionalLightComponent>(Sun->GetLightComponent()))
		{
			SunComp->SetMobility(EComponentMobility::Movable);
			SunComp->SetIntensity(Spec.SunIntensity);
			SunComp->SetAtmosphereSunLight(true);
		}
	}

	// Cielo
	World->SpawnActor<ASkyAtmosphere>(FVector::ZeroVector, FRotator::ZeroRotator);

	// Luz ambiental del cielo (captura en tiempo real)
	if (ASkyLight* Sky = World->SpawnActor<ASkyLight>(FVector::ZeroVector, FRotator::ZeroRotator))
	{
		if (USkyLightComponent* SkyComp = Sky->GetLightComponent())
		{
			SkyComp->SetMobility(EComponentMobility::Movable);
			SkyComp->SetIntensity(Spec.SkyLightIntensity);
			SkyComp->SetRealTimeCapture(true);
			SkyComp->RecaptureSky();
		}
	}

	// Camara fija de combate
	const FRotator CamRot = (Spec.CameraTarget - Spec.CameraLocation).Rotation();
	ArenaCamera = World->SpawnActor<ACameraActor>(Spec.CameraLocation, CamRot);
	if (ArenaCamera)
	{
		if (UCameraComponent* CamComp = ArenaCamera->GetCameraComponent())
		{
			CamComp->SetFieldOfView(Spec.CameraFOV);
		}
		if (APlayerController* PC = World->GetFirstPlayerController())
		{
			PC->bAutoManageActiveCameraTarget = false;
			PC->SetViewTarget(ArenaCamera);
		}
	}
}

void ATestArenaGameMode::HandleArenaShot()
{
	FScreenshotRequest::RequestScreenshot(PendingShotName, false, false);
}

void ATestArenaGameMode::HandleShotQuit()
{
	FPlatformMisc::RequestExit(false);
}
