// Copyright NavProject. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "SMSNavTypes.h"
#include "SMSNavDemoGameMode.generated.h"

class ANavigationData;
class ASMSNavDemoMonster;

/**
 * Minimal SMS-Nav demo (no binary map asset required).
 *
 * The arena is generated at runtime: two rooms connected only by four corridors
 * of increasing width (80 / 150 / 200 / 320 cm). One monster per SMS-Nav radius
 * group (Small / Medium / Large / Huge) is then spawned in the start room and
 * asked to walk to the opposite room. The plugin's query filter restricts each
 * monster to corridors wide enough for its capsule, and the path offset
 * component keeps large monsters off the walls at corridor corners.
 */
UCLASS()
class ASMSNavDemoGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ASMSNavDemoGameMode();

	virtual void StartPlay() override;

private:
	UFUNCTION()
	void HandleNavigationGenerationFinished(ANavigationData* NavData);

	/** True once the NavMesh has at least one polygon. */
	static bool HasNavMeshTiles(const ANavigationData* NavData);

	/** Spawn floor, walls, lights and the overview camera. */
	void BuildArena();

	/** Spawn one monster per corridor / radius group. */
	void SpawnMonsters();

	/** Send every spawned monster to its goal inside the east room. */
	void IssueMoveRequests();

	/** Periodic progress check; also the headless auto-quit path. */
	void UpdateStatus();

	/** Stop the status timer and exit the process when -SMSNavAutoQuit is set. */
	void QuitDemo();

	/** Spawn a cube-based box actor. @param HalfExtent Half size in cm. */
	void SpawnBox(const FVector& Center, const FVector& HalfExtent, const FLinearColor& Color);

	UPROPERTY()
	TArray<TObjectPtr<ASMSNavDemoMonster>> Monsters;

	TArray<bool> Arrived;

	FTimerHandle StatusTimer;
	bool bMonstersSpawned = false;
	double DemoStartTime = 0.0;
};
