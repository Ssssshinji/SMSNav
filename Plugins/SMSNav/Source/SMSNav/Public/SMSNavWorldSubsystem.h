// Copyright NavProject. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "SMSNavWorldSubsystem.generated.h"

class ANavigationData;
class UNavigationSystemV1;

/**
 * World subsystem that automatically applies SMS-Nav poly flags
 * when NavMesh generation completes.
 *
 * Unlike UEditorSubsystem (editor-only), UWorldSubsystem works in both
 * editor and runtime (PIE / packaged game), ensuring ApplyPolyFlags
 * is called after any NavMesh rebuild regardless of the environment.
 */
UCLASS()
class USMSNavWorldSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Manually trigger poly flag application for the given RecastNavMesh. */
	SMSNAV_API void ApplyFlagsForNavMesh(class ARecastNavMesh* RecastNavMesh);

private:
	/** Try to bind to NavSys delegate. Safe to call multiple times. */
	void TryBindNavSysDelegate();

	/** Called after world initialization — retry NavSys binding. */
	void OnPostWorldInit(UWorld* World, const UWorld::InitializationValues);

	/** Called after a map is loaded — retry NavSys binding. */
	void OnPostLoadMap(UWorld* LoadedWorld);

	/** Called when NavMesh generation finishes for any NavigationData. */
	UFUNCTION()
	void OnNavigationGenerationFinished(ANavigationData* NavData);

	/** Whether we've successfully bound to the NavSys delegate. */
	TWeakObjectPtr<UNavigationSystemV1> BoundNavSys;

	/** Whether we've already applied flags for the current NavSys session. */
	bool bFlagsAppliedForCurrentNavData = false;
};
