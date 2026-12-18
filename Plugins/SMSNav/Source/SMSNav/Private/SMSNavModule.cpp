// Copyright NavProject. All Rights Reserved.

#include "SMSNavModule.h"
#include "SMSNavPolyFlagModifier.h"

#include "HAL/IConsoleManager.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "NavMesh/RecastNavMesh.h"
#include "NavigationSystem.h"

#define SMSNAV_MODULE_NAME "SMSNav"

SMSNAV_API DEFINE_LOG_CATEGORY(LogSMSNav)

static void SMSNavDrawPolyFlagsCmd(const TArray<FString>& Args)
{
	// Parse optional duration argument (seconds)
	float Duration = 30.0f;
	if (Args.Num() > 0)
	{
		const float Parsed = FCString::Atof(*Args[0]);
		if (Parsed > 0.f)
		{
			Duration = Parsed;
		}
	}

	UWorld* World = GEngine ? GEngine->GetCurrentPlayWorld() : nullptr;

#if WITH_EDITOR
	if (!World)
	{
		if (GIsEditor && GEngine)
		{
			for (const FWorldContext& Ctx : GEngine->GetWorldContexts())
			{
				if (Ctx.World())
				{
					World = Ctx.World();
					break;
				}
			}
		}
	}
#endif

	if (!World)
	{
		UE_LOG(LogSMSNav, Warning, TEXT("SMSNav.DrawPolyFlags: No world found"));
		return;
	}

	UNavigationSystemV1* NavSys = UNavigationSystemV1::GetCurrent(World);
	if (!NavSys)
	{
		UE_LOG(LogSMSNav, Warning, TEXT("SMSNav.DrawPolyFlags: No NavigationSystem found in world %s"), *World->GetName());
		return;
	}

	ARecastNavMesh* RecastNavMesh = Cast<ARecastNavMesh>(NavSys->GetDefaultNavDataInstance());
	if (!RecastNavMesh)
	{
		UE_LOG(LogSMSNav, Warning, TEXT("SMSNav.DrawPolyFlags: No RecastNavMesh found"));
		return;
	}

	UE_LOG(LogSMSNav, Log, TEXT("SMSNav.DrawPolyFlags: Drawing poly flags for world %s (%.1fs)"), *World->GetName(), Duration);
	SMSNavPolyFlagModifier::DrawDebugPolyFlags(World, RecastNavMesh, Duration);
}

void FSMSNavModule::StartupModule()
{
	UE_LOG(LogSMSNav, Log, TEXT("SMS-Nav module starting up"));

	// Register console command: SMSNav.DrawPolyFlags [Duration]
	IConsoleManager::Get().RegisterConsoleCommand(
		TEXT("SMSNav.DrawPolyFlags"),
		TEXT("Draw navmesh poly flag debug colors. Args: [Duration] seconds (default 30). Small=Green, Medium=Yellow, Large=Cyan, Huge=Red."),
		FConsoleCommandWithArgsDelegate::CreateStatic(&SMSNavDrawPolyFlagsCmd),
		ECVF_Default
	);
}

void FSMSNavModule::ShutdownModule()
{
	// Unregister console command
	IConsoleManager::Get().UnregisterConsoleObject(TEXT("SMSNav.DrawPolyFlags"));

	UE_LOG(LogSMSNav, Log, TEXT("SMS-Nav module shutting down"));
}

IMPLEMENT_MODULE(FSMSNavModule, SMSNav)
