// Copyright NavProject. All Rights Reserved.

#include "SMSNavDemoGameMode.h"

#include "SMSNavDemo.h"
#include "SMSNavDemoAIController.h"
#include "SMSNavDemoMonster.h"
#include "SMSNavQueryFilter.h"
#include "SMSNavSettings.h"

#include "AI/Navigation/NavigationBounds.h"
#include "AIController.h"
#include "Camera/CameraActor.h"
#include "Components/BoxComponent.h"
#include "Components/LightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Detour/DetourNavMesh.h"
#include "Engine/DirectionalLight.h"
#include "Engine/Engine.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformMisc.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "NavMesh/RecastNavMesh.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationData.h"
#include "NavigationSystem.h"
#include "NavigationSystemTypes.h"
#include "TimerManager.h"

namespace
{
	struct FCorridorDef
	{
		float CenterY;
		float Width;
		ESMSNavCapsuleRadiusGroups Group;
	};

	// Four corridors from the west room to the east room. A corridor is passable
	// for a group when its physical width fits the group's capsule diameter
	// (see the cumulative flag logic in SMSNavPolyFlagModifier).
	const FCorridorDef GCorridors[] =
	{
		{ -450.f,  80.f, ESMSNavCapsuleRadiusGroups::Small  }, // 44 cm diameter
		{ -150.f, 150.f, ESMSNavCapsuleRadiusGroups::Medium }, // 90 cm diameter
		{  150.f, 200.f, ESMSNavCapsuleRadiusGroups::Large  }, // 160 cm diameter
		{  450.f, 320.f, ESMSNavCapsuleRadiusGroups::Huge   }, // 240 cm diameter
	};

	constexpr float CorridorHalfLength = 900.f;
	constexpr float ArenaHalfWidth = 1950.f;
	constexpr float ArenaHalfDepth = 800.f;
	constexpr float WallThickness = 100.f;
	constexpr float WallHeight = 500.f;
	constexpr float SpawnX = -1400.f;
	constexpr float GoalX = 1400.f;

	const FLinearColor FloorColor(0.35f, 0.35f, 0.38f);
	const FLinearColor WallColor(0.75f, 0.75f, 0.80f);
}

ASMSNavDemoGameMode::ASMSNavDemoGameMode()
{
	PrimaryActorTick.bCanEverTick = false;

	// The demo camera is the view target; no player pawn is needed.
	bStartPlayersAsSpectators = true;
	DefaultPawnClass = nullptr;
}

void ASMSNavDemoGameMode::StartPlay()
{
	Super::StartPlay();

	UE_LOG(LogSMSNavDemo, Log, TEXT("=== SMS-Nav demo starting ==="));

	BuildArena();

	UWorld* World = GetWorld();
	UNavigationSystemV1* NavSys = UNavigationSystemV1::GetCurrent(World);
	if (!NavSys)
	{
		UE_LOG(LogSMSNavDemo, Error, TEXT("No NavigationSystem in this world; aborting demo"));
		return;
	}

	// Make sure a RecastNavMesh exists before bounds arrive.
	NavSys->GetDefaultNavDataInstance(FNavigationSystem::ECreateIfMissing::Create);

	// Register navigation bounds covering the whole arena. A volume spawned at
	// runtime has no brush, so a box component supplies its bounds; the
	// navigation system only reads the actor's component bounding box.
	const FVector BoundsCenter(0.f, 0.f, (WallHeight - 100.f) * 0.5f);
	const FVector BoundsExtent(ArenaHalfWidth + 100.f, ArenaHalfDepth + 100.f, WallHeight * 0.5f + 100.f);

	ANavMeshBoundsVolume* NavVolume = World->SpawnActor<ANavMeshBoundsVolume>(BoundsCenter, FRotator::ZeroRotator);
	if (!NavVolume)
	{
		UE_LOG(LogSMSNavDemo, Error, TEXT("Failed to spawn NavMeshBoundsVolume; aborting demo"));
		return;
	}

	UBoxComponent* BoundsBox = NewObject<UBoxComponent>(NavVolume, TEXT("NavBoundsBox"));
	BoundsBox->SetupAttachment(NavVolume->GetRootComponent());
	BoundsBox->SetBoxExtent(BoundsExtent);
	BoundsBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BoundsBox->RegisterComponent();

	NavSys->OnNavigationBoundsUpdated(NavVolume);

	NavSys->OnNavigationGenerationFinishedDelegate.AddDynamic(
		this, &ASMSNavDemoGameMode::HandleNavigationGenerationFinished);

	DemoStartTime = FPlatformTime::Seconds();
	World->GetTimerManager().SetTimer(StatusTimer, this, &ASMSNavDemoGameMode::UpdateStatus, 0.5f, true);

	NavSys->Build();
}

void ASMSNavDemoGameMode::BuildArena()
{
	UWorld* World = GetWorld();

	// Floor.
	SpawnBox(FVector(0.f, 0.f, -10.f),
		FVector(ArenaHalfWidth + 150.f, ArenaHalfDepth + 150.f, 10.f), FloorColor);

	// Outer walls.
	SpawnBox(FVector(-ArenaHalfWidth, 0.f, WallHeight * 0.5f),
		FVector(WallThickness * 0.5f, ArenaHalfDepth, WallHeight * 0.5f), WallColor);
	SpawnBox(FVector(ArenaHalfWidth, 0.f, WallHeight * 0.5f),
		FVector(WallThickness * 0.5f, ArenaHalfDepth, WallHeight * 0.5f), WallColor);
	SpawnBox(FVector(0.f, -ArenaHalfDepth, WallHeight * 0.5f),
		FVector(ArenaHalfWidth, WallThickness * 0.5f, WallHeight * 0.5f), WallColor);
	SpawnBox(FVector(0.f, ArenaHalfDepth, WallHeight * 0.5f),
		FVector(ArenaHalfWidth, WallThickness * 0.5f, WallHeight * 0.5f), WallColor);

	// Walls between corridors. They run the full corridor length so the only
	// way between the two rooms is through a corridor.
	float CursorY = -ArenaHalfDepth;
	for (const FCorridorDef& Corridor : GCorridors)
	{
		const float CorridorBottom = Corridor.CenterY - Corridor.Width * 0.5f;
		const float CorridorTop = Corridor.CenterY + Corridor.Width * 0.5f;

		if (CorridorBottom > CursorY)
		{
			SpawnBox(
				FVector(0.f, (CursorY + CorridorBottom) * 0.5f, WallHeight * 0.5f),
				FVector(CorridorHalfLength, (CorridorBottom - CursorY) * 0.5f, WallHeight * 0.5f),
				WallColor);
		}

		CursorY = CorridorTop;
	}
	if (CursorY < ArenaHalfDepth)
	{
		SpawnBox(
			FVector(0.f, (CursorY + ArenaHalfDepth) * 0.5f, WallHeight * 0.5f),
			FVector(CorridorHalfLength, (ArenaHalfDepth - CursorY) * 0.5f, WallHeight * 0.5f),
			WallColor);
	}

	// Lights.
	if (ADirectionalLight* Sun = World->SpawnActor<ADirectionalLight>(
		FVector(0.f, 0.f, 1500.f), FRotator(-55.f, -30.f, 0.f)))
	{
		Sun->GetLightComponent()->SetMobility(EComponentMobility::Movable);
		Sun->GetLightComponent()->SetIntensity(4.f);
	}
	if (ASkyLight* Sky = World->SpawnActor<ASkyLight>())
	{
		Sky->GetLightComponent()->SetMobility(EComponentMobility::Movable);
	}

	// Overview camera, looking down the corridor bundle.
	if (ACameraActor* Camera = World->SpawnActor<ACameraActor>(
		FVector(0.f, -2800.f, 2400.f), FRotator(-32.f, 90.f, 0.f)))
	{
		if (APlayerController* PlayerController = World->GetFirstPlayerController())
		{
			PlayerController->SetViewTarget(Camera);
		}
	}
}

void ASMSNavDemoGameMode::SpawnBox(const FVector& Center, const FVector& HalfExtent, const FLinearColor& Color)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	UStaticMesh* CubeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UMaterialInterface* BaseMaterial = LoadObject<UMaterialInterface>(
		nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	AStaticMeshActor* Box = World->SpawnActor<AStaticMeshActor>();
	if (!Box)
	{
		return;
	}

	UStaticMeshComponent* MeshComponent = Box->GetStaticMeshComponent();
	MeshComponent->SetMobility(EComponentMobility::Movable);
	MeshComponent->SetStaticMesh(CubeMesh);
	MeshComponent->SetCollisionProfileName(TEXT("BlockAll"));

	// The engine cube is 100 cm per side.
	Box->SetActorLocation(Center);
	Box->SetActorScale3D(HalfExtent * 2.f / 100.f);

	if (BaseMaterial)
	{
		UMaterialInstanceDynamic* BoxMaterial = UMaterialInstanceDynamic::Create(BaseMaterial, Box);
		BoxMaterial->SetVectorParameterValue(TEXT("Color"), Color);
		MeshComponent->SetMaterial(0, BoxMaterial);
	}
}

bool ASMSNavDemoGameMode::HasNavMeshTiles(const ANavigationData* NavData)
{
	const ARecastNavMesh* RecastNavMesh = Cast<ARecastNavMesh>(NavData);
	const dtNavMesh* DetourMesh = RecastNavMesh ? RecastNavMesh->GetRecastMesh() : nullptr;
	if (!DetourMesh)
	{
		return false;
	}

	const int32 MaxTiles = DetourMesh->getMaxTiles();
	for (int32 TileIndex = 0; TileIndex < MaxTiles; ++TileIndex)
	{
		const dtMeshTile* Tile = DetourMesh->getTile(TileIndex);
		if (Tile && Tile->header && Tile->header->polyCount > 0)
		{
			return true;
		}
	}
	return false;
}

void ASMSNavDemoGameMode::HandleNavigationGenerationFinished(ANavigationData* NavData)
{
	const bool bHasTiles = HasNavMeshTiles(NavData);
	UE_LOG(LogSMSNavDemo, Log, TEXT("Navigation generation finished (%s, tiles: %s)"),
		NavData ? *NavData->GetName() : TEXT("null"), bHasTiles ? TEXT("yes") : TEXT("no"));

	// The first build of a runtime-created NavMesh can complete before the
	// navigation bounds are processed. Ignore empty builds, and re-issue
	// moves when an empty NavMesh later becomes usable.
	if (!bHasTiles)
	{
		return;
	}

	if (!bMonstersSpawned)
	{
		SpawnMonsters();
	}
	else
	{
		IssueMoveRequests();
	}
}

void ASMSNavDemoGameMode::SpawnMonsters()
{
	bMonstersSpawned = true;

	UWorld* World = GetWorld();
	const USMSNavSettings* Settings = USMSNavSettings::Get();

	for (const FCorridorDef& Corridor : GCorridors)
	{
		const float Radius = Settings ? Settings->RadiusGroupValues.FindRef(Corridor.Group) : 45.f;
		const FVector SpawnLocation(SpawnX, Corridor.CenterY, Radius * 2.f + 10.f);

		ASMSNavDemoMonster* Monster = World->SpawnActorDeferred<ASMSNavDemoMonster>(
			ASMSNavDemoMonster::StaticClass(),
			FTransform(SpawnLocation),
			nullptr,
			nullptr,
			ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		if (!Monster)
		{
			UE_LOG(LogSMSNavDemo, Error, TEXT("Failed to spawn monster for corridor at Y=%.0f"), Corridor.CenterY);
			continue;
		}

		Monster->ConfigureForGroup(Corridor.Group);
		Monster->FinishSpawning(FTransform(SpawnLocation));

		Monsters.Add(Monster);
		Arrived.Add(false);

		UE_LOG(LogSMSNavDemo, Log, TEXT("Spawned %s at %s (%s controller %s)"),
			*Monster->GetLabel(),
			*SpawnLocation.ToCompactString(),
			*ASMSNavDemoAIController::StaticClass()->GetName(),
			Monster->GetController() ? TEXT("ready") : TEXT("pending"));
	}

	IssueMoveRequests();
}

void ASMSNavDemoGameMode::IssueMoveRequests()
{
	for (int32 Index = 0; Index < Monsters.Num(); ++Index)
	{
		ASMSNavDemoMonster* Monster = Monsters[Index];
		AAIController* Controller = Monster ? Cast<AAIController>(Monster->GetController()) : nullptr;
		if (!Controller)
		{
			UE_LOG(LogSMSNavDemo, Error, TEXT("Monster %d has no AIController"), Index);
			continue;
		}

		const FVector GoalLocation(GoalX, GCorridors[Index].CenterY, 0.f);

		// The SMS-Nav filter is what makes each monster pick a corridor that
		// fits its capsule: it sets IncludeFlags from the pawn's radius.
		FAIMoveRequest MoveRequest(GoalLocation);
		MoveRequest.SetNavigationFilter(USMSNavQueryFilter::StaticClass());
		MoveRequest.SetAcceptanceRadius(50.f);
		MoveRequest.SetUsePathfinding(true);
		MoveRequest.SetAllowPartialPath(false);
		MoveRequest.SetReachTestIncludesGoalRadius(false);
		// Stop within 50 cm of the goal regardless of capsule size, so all
		// monsters visibly bunch up at the marker instead of stopping early.
		MoveRequest.SetReachTestIncludesAgentRadius(false);

		const FPathFollowingRequestResult MoveResult = Controller->MoveTo(MoveRequest);
		UE_LOG(LogSMSNavDemo, Log, TEXT("MoveTo %s -> %s (result code %d)"),
			*Monster->GetLabel(),
			*GoalLocation.ToCompactString(),
			static_cast<int32>(MoveResult.Code));
	}
}

void ASMSNavDemoGameMode::UpdateStatus()
{
	if (!bMonstersSpawned)
	{
		// Safety net: if the NavMesh never reports back, spawn anyway so the
		// failure is visible in the log instead of an empty level.
		if (FPlatformTime::Seconds() - DemoStartTime > 10.0)
		{
			UE_LOG(LogSMSNavDemo, Warning, TEXT("No NavMesh generation after 10s; spawning monsters anyway"));
			SpawnMonsters();
		}
		return;
	}

	int32 ArrivedCount = 0;
	for (int32 Index = 0; Index < Monsters.Num(); ++Index)
	{
		ASMSNavDemoMonster* Monster = Monsters[Index];
		AAIController* Controller = Monster ? Cast<AAIController>(Monster->GetController()) : nullptr;
		UPathFollowingComponent* PathFollowing = Controller ? Controller->GetPathFollowingComponent() : nullptr;
		if (!Monster || !PathFollowing)
		{
			continue;
		}

		UE_LOG(LogSMSNavDemo, Verbose, TEXT("%s: status=%d arrived=%s location=%s"),
			*Monster->GetLabel(),
			static_cast<int32>(PathFollowing->GetStatus()),
			Arrived[Index] ? TEXT("yes") : TEXT("no"),
			*Monster->GetActorLocation().ToCompactString());

		if (PathFollowing->GetStatus() == EPathFollowingStatus::Idle && PathFollowing->DidMoveReachGoal())
		{
			if (!Arrived[Index])
			{
				Arrived[Index] = true;
				UE_LOG(LogSMSNavDemo, Log,
					TEXT("%s reached the goal (corridor width %.0f cm, final Y=%.0f)"),
					*Monster->GetLabel(), GCorridors[Index].Width, Monster->GetActorLocation().Y);
			}
			++ArrivedCount;
		}

#if ENABLE_DRAW_DEBUG
		DrawDebugString(GetWorld(), Monster->GetActorLocation() + FVector(0.f, 0.f, 120.f),
			Monster->GetLabel(), nullptr, FColor::White, 0.6f, true, 1.5f);
#endif
	}

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(1, 0.6f, FColor::White,
			FString::Printf(TEXT("SMS-Nav demo: %d / %d monsters reached the goal"),
				ArrivedCount, Monsters.Num()));
	}

	if (Monsters.Num() > 0 && ArrivedCount == Monsters.Num())
	{
		UE_LOG(LogSMSNavDemo, Log, TEXT("All monsters reached the goal"));
		QuitDemo();
		return;
	}

	if (FPlatformTime::Seconds() - DemoStartTime > 90.0)
	{
		UE_LOG(LogSMSNavDemo, Warning, TEXT("Demo timed out after 90s (%d/%d arrived)"),
			ArrivedCount, Monsters.Num());
		QuitDemo();
	}
}

void ASMSNavDemoGameMode::QuitDemo()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(StatusTimer);
	}

	// Interactive sessions stay open; headless verification runs pass this flag.
	if (FParse::Param(FCommandLine::Get(), TEXT("SMSNavAutoQuit")))
	{
		UE_LOG(LogSMSNavDemo, Log, TEXT("SMSNavAutoQuit set, requesting exit"));
		FPlatformMisc::RequestExit(false);
	}
}
