// Copyright NavProject. All Rights Reserved.

#include "SMSNavWorldSubsystem.h"
#include "SMSNavPolyFlagModifier.h"
#include "SMSNavSettings.h"
#include "SMSNavModule.h"

#include "NavMesh/RecastNavMesh.h"
#include "NavigationSystem.h"
#include "Engine/World.h"

void USMSNavWorldSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	UE_LOG(LogSMSNav, Log, TEXT("SMS-Nav World subsystem initialized for world: %s"),
		GetWorld() ? *GetWorld()->GetName() : TEXT("null"));

	// Try binding immediately (NavSys may already exist for some worlds).
	TryBindNavSysDelegate();

	// If NavSys wasn't ready yet, these delegates give us another chance:
	// - OnPostWorldInit: fires after world fully initializes (NavSys should exist by then)
	// - PostLoadMap: fires on map reload in editor
	FWorldDelegates::OnPostWorldInitialization.AddUObject(
		this, &USMSNavWorldSubsystem::OnPostWorldInit);
	FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(
		this, &USMSNavWorldSubsystem::OnPostLoadMap);
}

void USMSNavWorldSubsystem::Deinitialize()
{
	FWorldDelegates::OnPostWorldInitialization.RemoveAll(this);
	FCoreUObjectDelegates::PostLoadMapWithWorld.RemoveAll(this);

	if (BoundNavSys.IsValid())
	{
		BoundNavSys->OnNavigationGenerationFinishedDelegate.RemoveDynamic(
			this, &USMSNavWorldSubsystem::OnNavigationGenerationFinished);
		BoundNavSys = nullptr;
	}

	bFlagsAppliedForCurrentNavData = false;

	Super::Deinitialize();
}

void USMSNavWorldSubsystem::OnPostWorldInit(UWorld* World, const UWorld::InitializationValues)
{
	// Only respond to our own world
	if (World != GetWorld())
	{
		return;
	}
	TryBindNavSysDelegate();
}

void USMSNavWorldSubsystem::OnPostLoadMap(UWorld* LoadedWorld)
{
	if (LoadedWorld != GetWorld())
	{
		return;
	}
	TryBindNavSysDelegate();
}

void USMSNavWorldSubsystem::TryBindNavSysDelegate()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	UNavigationSystemV1* NavSys = UNavigationSystemV1::GetCurrent(World);
	if (!NavSys)
	{
		UE_LOG(LogSMSNav, Verbose, TEXT("SMS-Nav WorldSubsystem: NavSys not found in world %s"), *World->GetName());
		return;
	}

	// Already bound to this NavSys — nothing to do.
	if (BoundNavSys == NavSys)
	{
		return;
	}

	// If we were bound to a different NavSys, remove old binding.
	if (BoundNavSys.IsValid())
	{
		BoundNavSys->OnNavigationGenerationFinishedDelegate.RemoveDynamic(
			this, &USMSNavWorldSubsystem::OnNavigationGenerationFinished);
	}

	// Bind to the new NavSys.
	NavSys->OnNavigationGenerationFinishedDelegate.AddDynamic(
		this, &USMSNavWorldSubsystem::OnNavigationGenerationFinished);

	BoundNavSys = NavSys;
	bFlagsAppliedForCurrentNavData = false;

	UE_LOG(LogSMSNav, Log, TEXT("SMS-Nav WorldSubsystem: Bound to OnNavigationGenerationFinishedDelegate for world %s"), *World->GetName());

	// If NavMesh already exists and has been built, apply flags immediately.
	// This handles the case where NavMesh was built before this subsystem initialized.
	ARecastNavMesh* RecastNavMesh = Cast<ARecastNavMesh>(NavSys->GetDefaultNavDataInstance());
	if (RecastNavMesh && RecastNavMesh->GetRecastMesh())
	{
		UE_LOG(LogSMSNav, Log, TEXT("SMS-Nav WorldSubsystem: NavMesh already exists, applying flags immediately"));
		SMSNavPolyFlagModifier::ApplyPolyFlags(RecastNavMesh);
		bFlagsAppliedForCurrentNavData = true;
	}
}

void USMSNavWorldSubsystem::OnNavigationGenerationFinished(ANavigationData* NavData)
{
	if (!NavData)
	{
		return;
	}

	ARecastNavMesh* RecastNavMesh = Cast<ARecastNavMesh>(NavData);
	if (!RecastNavMesh)
	{
		return;
	}

	UE_LOG(LogSMSNav, Log, TEXT("SMS-Nav WorldSubsystem: Navigation generation finished for RecastNavMesh: %s"),
		*RecastNavMesh->GetName());

	ApplyFlagsForNavMesh(RecastNavMesh);
}

void USMSNavWorldSubsystem::ApplyFlagsForNavMesh(ARecastNavMesh* RecastNavMesh)
{
	if (!RecastNavMesh)
	{
		return;
	}

	SMSNavPolyFlagModifier::ApplyPolyFlags(RecastNavMesh);
	bFlagsAppliedForCurrentNavData = true;

	// Debug draw is separate from the runtime flag application
	const USMSNavSettings* Settings = USMSNavSettings::Get();
	if (Settings && Settings->bDebugDrawPolyFlags && RecastNavMesh->GetWorld())
	{
		SMSNavPolyFlagModifier::DrawDebugPolyFlags(RecastNavMesh->GetWorld(), RecastNavMesh);
	}
}
