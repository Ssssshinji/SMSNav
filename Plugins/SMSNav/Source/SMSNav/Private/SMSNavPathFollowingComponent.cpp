// Copyright NavProject. All Rights Reserved.

#include "SMSNavPathFollowingComponent.h"
#include "SMSNavSettings.h"
#include "SMSNavModule.h"

#include "NavMesh/NavMeshPath.h"
#include "NavMesh/RecastNavMesh.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Controller.h"
#include "AIController.h"
#include "Components/CapsuleComponent.h"
#include "DrawDebugHelpers.h"

USMSNavPathFollowingComponent::USMSNavPathFollowingComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

void USMSNavPathFollowingComponent::OnPathUpdated()
{
	Super::OnPathUpdated();

	if (!ShouldApplyPathOffset(Path))
	{
		// Still show the unoffset path when debug drawing is on.
		DrawDebugPath(Path, /*bIsPostOffset=*/false);
		ForgetOffsetResult();
		return;
	}

	// RequestMove() and later "Updated" events both end up here. Offset each
	// distinct path content exactly once so the offset doesn't compound.
	if (IsPathAlreadyOffset(Path))
	{
		return;
	}

	DrawDebugPath(Path, /*bIsPostOffset=*/false);
	ApplyPathOffset();
	RememberOffsetResult(Path);
}

bool USMSNavPathFollowingComponent::ShouldApplyPathOffset(const FNavPathSharedPtr& InPath) const
{
	const USMSNavSettings* Settings = USMSNavSettings::Get();
	if (!Settings || !Settings->bEnablePathOffset)
	{
		return false;
	}

	if (!InPath.IsValid() || !InPath->IsValid())
	{
		return false;
	}

	// Skip straight-line paths (only start and end points)
	if (InPath->GetPathPoints().Num() < Settings->MinPathPointsForOffset)
	{
		return false;
	}

	return true;
}

bool USMSNavPathFollowingComponent::IsPathAlreadyOffset(const FNavPathSharedPtr& InPath) const
{
	if (!InPath.IsValid() || LastOffsetPath.Pin() != InPath)
	{
		return false;
	}

	const TArray<FNavPathPoint>& Points = InPath->GetPathPoints();
	if (Points.Num() != LastOffsetPoints.Num())
	{
		return false;
	}

	for (int32 PointIndex = 0; PointIndex < Points.Num(); ++PointIndex)
	{
		if (!(Points[PointIndex] == LastOffsetPoints[PointIndex]))
		{
			return false;
		}
	}

	return true;
}

void USMSNavPathFollowingComponent::RememberOffsetResult(const FNavPathSharedPtr& InPath)
{
	LastOffsetPath = InPath;
	LastOffsetPoints.Reset();
	if (InPath.IsValid())
	{
		LastOffsetPoints.Append(InPath->GetPathPoints());
	}
}

void USMSNavPathFollowingComponent::ForgetOffsetResult()
{
	LastOffsetPath.Reset();
	LastOffsetPoints.Reset();
}

void USMSNavPathFollowingComponent::ApplyPathOffset()
{
	if (!Path.IsValid())
	{
		return;
	}

	FNavMeshPath* NavMeshPath = Path->CastPath<FNavMeshPath>();
	if (!NavMeshPath)
	{
		return;
	}

	const float CapsuleRadius = GetAgentCapsuleRadius();
	if (CapsuleRadius <= 0.f)
	{
		return;
	}

	const USMSNavSettings* Settings = USMSNavSettings::Get();

	// Log before offset
	const int32 PointCountBefore = Path->GetPathPoints().Num();

	// Dispatch based on the selected strategy
	const ESMSNavPathOffsetStrategy Strategy = Settings ? Settings->PathOffsetStrategy
		: ESMSNavPathOffsetStrategy::EngineDefault;

	switch (Strategy)
	{
	case ESMSNavPathOffsetStrategy::RaycastBisector:
		ApplyRaycastBisectorOffset(NavMeshPath, CapsuleRadius);
		break;

	case ESMSNavPathOffsetStrategy::EngineDefault:
	default:
		NavMeshPath->OffsetFromCorners(static_cast<FVector::FReal>(CapsuleRadius));
		break;
	}

	// Log after offset
	const int32 PointCountAfter = Path->GetPathPoints().Num();

	const TCHAR* StrategyName = (Strategy == ESMSNavPathOffsetStrategy::RaycastBisector)
		? TEXT("RaycastBisector") : TEXT("EngineDefault");

	UE_LOG(LogSMSNav, Log,
		TEXT("SMSNav PathOffset: Agent=%s | Strategy=%s | CapsuleRadius=%.1f cm | Points: %d -> %d | Offset applied"),
		*GetOwner()->GetName(),
		StrategyName,
		CapsuleRadius,
		PointCountBefore,
		PointCountAfter);

	// Draw post-offset debug path
	DrawDebugPath(Path, /*bIsPostOffset=*/true);
}

void USMSNavPathFollowingComponent::ApplyRaycastBisectorOffset(
	FNavMeshPath* NavMeshPath, float CapsuleRadius)
{
	if (!NavMeshPath || CapsuleRadius <= 0.f)
	{
		return;
	}

	// Get the RecastNavMesh that produced this path
	ARecastNavMesh* RecastNavMesh = Cast<ARecastNavMesh>(Path->GetNavigationDataUsed());
	if (!RecastNavMesh || !RecastNavMesh->HasValidNavmesh())
	{
		UE_LOG(LogSMSNav, Warning, TEXT("ApplyRaycastBisectorOffset: No valid RecastNavMesh"));
		return;
	}

	// NavMesh is already shrunk by BaseAgentRadius from physical walls.
	// Only agents larger than BaseAgentRadius need additional offset.
	// NetOffsetDist = the extra clearance this agent needs beyond what NavMesh already provides.
	const float BaseAgentRadius = RecastNavMesh->AgentRadius;
	const float NetOffsetDist = FMath::Max(0.f, CapsuleRadius - BaseAgentRadius);

	if (NetOffsetDist <= KINDA_SMALL_NUMBER)
	{
		// Agent is small enough that NavMesh boundary is already safe clearance
		UE_LOG(LogSMSNav, Verbose,
			TEXT("ApplyRaycastBisectorOffset: AgentRadius=%.1f <= BaseRadius=%.1f, no offset needed"),
			CapsuleRadius, BaseAgentRadius);
		return;
	}

	const USMSNavSettings* Settings = USMSNavSettings::Get();
	// Trace just beyond NetOffsetDist to detect walls; no need to trace the full CapsuleRadius
	const float TraceDist = NetOffsetDist * (Settings ? Settings->RaycastBisectorTraceMultiplier : 1.5f);

	// Use default query filter for geometry detection (all walkable polys visible)
	const FSharedConstNavQueryFilter QueryFilter = RecastNavMesh->GetDefaultQueryFilter();

	TArray<FNavPathPoint>& PathPoints = NavMeshPath->GetPathPoints();
	const int32 PointCount = PathPoints.Num();

	// Only process interior points (skip first and last)
	for (int32 i = 1; i < PointCount - 1; ++i)
	{
		FNavPathPoint& CurrentPoint = PathPoints[i];
		const FNavPathPoint& PrevPoint = PathPoints[i - 1];
		const FNavPathPoint& NextPoint = PathPoints[i + 1];

		// Compute DirIn and DirOut (2D, on the XY plane)
		const FVector DirIn2D = (CurrentPoint.Location - PrevPoint.Location).GetSafeNormal2D();
		const FVector DirOut2D = (NextPoint.Location - CurrentPoint.Location).GetSafeNormal2D();

		// Skip degenerate directions
		if (DirIn2D.IsNearlyZero() || DirOut2D.IsNearlyZero())
		{
			continue;
		}

		// Compute outward bisector direction: DirIn - DirOut points away from the corner
		FVector Bisector = (DirIn2D - DirOut2D).GetSafeNormal2D();

		// If degenerate (straight path, no corner), skip
		if (Bisector.IsNearlyZero())
		{
			continue;
		}

		// Raycast outward along the bisector to detect nearby walls
		const FVector RayStart = CurrentPoint.Location;
		const FVector RayEnd = CurrentPoint.Location + Bisector * TraceDist;

		FVector HitLocation;
		ARecastNavMesh::FRaycastResult RaycastResult;
		const bool bHit = ARecastNavMesh::NavMeshRaycast(
			RecastNavMesh, RayStart, RayEnd,
			HitLocation, QueryFilter, GetOwner(), RaycastResult);

		// Default: push by the net offset distance this agent needs
		float PushDist = NetOffsetDist;

		if (bHit && RaycastResult.HitTime < 1.0)
		{
			// Ray hit a wall before reaching TraceDist
			const float DistToWall = TraceDist * static_cast<float>(RaycastResult.HitTime);

			// Clamp: don't push past the wall (5cm safety margin), and never exceed NetOffsetDist
			PushDist = FMath::Min(NetOffsetDist, FMath::Max(0.f, DistToWall - 5.0f));
		}

		// Apply the offset
		if (PushDist > 0.f)
		{
			CurrentPoint.Location += Bisector * PushDist;
		}
	}
}

float USMSNavPathFollowingComponent::GetAgentCapsuleRadius() const
{
	// Get the owner pawn's capsule component
	if (const AActor* Owner = GetOwner())
	{
		if (const APawn* Pawn = Cast<APawn>(Owner))
		{
			if (const UCapsuleComponent* Capsule = Pawn->FindComponentByClass<UCapsuleComponent>())
			{
				return Capsule->GetScaledCapsuleRadius();
			}
		}

		// If owner is a controller, get its pawn
		if (const AAIController* AIController = Cast<AAIController>(Owner))
		{
			if (const APawn* Pawn = AIController->GetPawn())
			{
				if (const UCapsuleComponent* Capsule = Pawn->FindComponentByClass<UCapsuleComponent>())
				{
					return Capsule->GetScaledCapsuleRadius();
				}
			}
		}
	}

	return 45.0f; // default fallback
}

void USMSNavPathFollowingComponent::DrawDebugPath(const FNavPathSharedPtr& InPath, bool bIsPostOffset)
{
	const USMSNavSettings* Settings = USMSNavSettings::Get();
	if (!Settings || !Settings->bDebugDrawPath)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	if (!InPath.IsValid() || !InPath->IsValid())
	{
		return;
	}

	const float DrawDuration = Settings->DebugDrawPathDuration;
	const auto& Points = InPath->GetPathPoints();
	if (Points.Num() < 2)
	{
		return;
	}

	// Pre-offset = green, Post-offset = red
	const FColor LineColor = bIsPostOffset ? FColor::Red : FColor::Green;
	const FColor SphereColor = bIsPostOffset ? FColor::Red : FColor::Green;
	const float LineThickness = bIsPostOffset ? 3.0f : 2.0f;
	const float SphereRadius = bIsPostOffset ? 10.0f : 8.0f;
	const float SphereThickness = bIsPostOffset ? 2.0f : 1.5f;

	// Draw path lines
	for (int32 i = 0; i < Points.Num() - 1; ++i)
	{
		DrawDebugLine(World, Points[i].Location, Points[i + 1].Location,
			LineColor, false, DrawDuration, 0, LineThickness);
	}

	// Draw path point spheres
	for (const FNavPathPoint& Pt : Points)
	{
		DrawDebugSphere(World, Pt.Location, SphereRadius, 6, SphereColor, false, DrawDuration, 0, SphereThickness);
	}

	// Draw label at start point (only once, on pre-offset)
	if (!bIsPostOffset)
	{
		const float CapsuleRadius = GetAgentCapsuleRadius();
		const FString Label = FString::Printf(TEXT("%s R=%.0f | %d pts"),
			*GetOwner()->GetName(), CapsuleRadius, Points.Num());
		DrawDebugString(World, Points[0].Location + FVector(0, 0, 50),
			Label, nullptr, FColor::White, DrawDuration, true, 1.0f);
	}
}
