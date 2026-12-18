// Copyright NavProject. All Rights Reserved.

#include "SMSNavQueryFilter.h"
#include "SMSNavSettings.h"
#include "SMSNavModule.h"

#include "GameFramework/Pawn.h"
#include "GameFramework/Controller.h"
#include "Components/CapsuleComponent.h"
#include "AI/Navigation/NavQueryFilter.h"

USMSNavQueryFilter::USMSNavQueryFilter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bInstantiateForQuerier = true;
}

void USMSNavQueryFilter::InitializeFilter(
	const ANavigationData& NavData,
	const UObject* Querier,
	FNavigationQueryFilter& Filter) const
{
	// 1. Read the agent's capsule radius
	const float CapsuleRadius = GetCapsuleRadiusFromQuerier(Querier);

	// 2. Find which size group this agent belongs to
	const USMSNavSettings* Settings = USMSNavSettings::Get();
	if (!Settings || Settings->RadiusGroupValues.Num() == 0)
	{
		UE_LOG(LogSMSNav, Warning, TEXT("InitializeFilter: No radius groups configured"));
		return;
	}

	const ESMSNavCapsuleRadiusGroups AgentGroup = SMSNavHelpers::RadiusToGroup(
		CapsuleRadius, Settings->RadiusGroupValues);

	// 3. Set IncludeFlags to the agent's group bit.
	//    Only polys with this bit set will be included in pathfinding.
	//    Since flags are cumulative (wider = more bits), a Large agent
	//    with IncludeFlags = LargePassable will only traverse polys
	//    that have the LargePassable bit, which excludes narrow corridors.
	const uint16 IncludeBits = SMSNavHelpers::RadiusGroupToFlag(AgentGroup);
	Filter.SetIncludeFlags(IncludeBits);

	// Group name for debug display
	const TCHAR* GroupNames[] = { TEXT("Small"), TEXT("Medium"), TEXT("Large"), TEXT("Huge") };
	const int32 GroupIdx = static_cast<int32>(AgentGroup);

	UE_LOG(LogSMSNav, Log,
		TEXT("SMSNav Filter: Querier=%s | CapsuleRadius=%.1f cm | Group=%s | IncludeFlags=0x%04X"),
		Querier ? *Querier->GetName() : TEXT("null"),
		CapsuleRadius,
		GroupIdx < 4 ? GroupNames[GroupIdx] : TEXT("Unknown"),
		IncludeBits);
}

float USMSNavQueryFilter::GetCapsuleRadiusFromQuerier(const UObject* Querier) const
{
	if (!Querier)
	{
		return DefaultCapsuleRadius;
	}

	// Try to get the pawn
	const APawn* Pawn = Cast<APawn>(Querier);
	if (!Pawn)
	{
		// Maybe it's a controller
		if (const AController* Controller = Cast<AController>(Querier))
		{
			Pawn = Controller->GetPawn();
		}
	}

	if (Pawn)
	{
		if (const UCapsuleComponent* Capsule = Pawn->FindComponentByClass<UCapsuleComponent>())
		{
			return Capsule->GetScaledCapsuleRadius();
		}
	}

	return DefaultCapsuleRadius;
}
