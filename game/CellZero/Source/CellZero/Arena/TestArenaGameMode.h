#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "TestArenaGameMode.generated.h"

class ACameraActor;

/**
 * GameMode de la arena de pruebas de combate.
 * Construye la arena al arrancar (suelo, plataformas, sol, cielo y camara fija) usando FTestArenaSpec.
 * Si se pasa -arenashot=<archivo>, pide una captura del viewport y sale solo.
 */
UCLASS()
class CELLZERO_API ATestArenaGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ATestArenaGameMode();

	virtual void StartPlay() override;

	/** Lee -arenashot=<archivo> de la linea de comandos. Devuelve false si no esta o esta vacio. */
	static bool TryParseArenaShotName(const FString& InCommandLine, FString& OutFileName);

private:
	void BuildTestArena();
	void HandleArenaShot();
	void HandleShotQuit();

	UPROPERTY()
	TObjectPtr<ACameraActor> ArenaCamera;

	FString PendingShotName;
	FTimerHandle ShotTimer;
	FTimerHandle QuitTimer;
};
