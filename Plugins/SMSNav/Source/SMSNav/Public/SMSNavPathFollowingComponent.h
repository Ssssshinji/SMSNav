// Copyright NavProject. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AI/Navigation/NavigationTypes.h"
#include "Navigation/PathFollowingComponent.h"
#include "SMSNavPathFollowingComponent.generated.h"

struct FNavMeshPath;

/**
 * Custom PathFollowingComponent that offsets path points away from navmesh edges
 * based on the agent's capsule radius. This prevents large agents from clipping
 * through walls on tight corridor corners.
 *
 * Supports two strategies selectable via SMSNavSettings:
 * - EngineDefault: uses FNavMeshPath::OffsetFromCorners() (topological, corridor-edge sliding)
 * - RaycastBisector: pushes corners outward along angle bisector, clamped by Detour raycast
 *
 * The offset is applied exactly once per distinct path content. The base class
 * calls OnPathUpdated() from RequestMove() and from every path-update event, so
 * OnPathUpdated() is the single entry point; calls for points that were already
 * offset are ignored. Without this guard the offset compounds -- each pass pushes
 * path points further and inserts more points, eventually pinning large agents
 * against walls.
 */
UCLASS()
class SMSNAV_API USMSNavPathFollowingComponent : public UPathFollowingComponent
{
	GENERATED_UCLASS_BODY()

public:
	//~ Begin UPathFollowingComponent interface

	/** Called when a path is assigned (RequestMove) or updated; applies the SMS-Nav offset. */
	virtual void OnPathUpdated() override;

	//~ End UPathFollowingComponent interface

protected:
	/** Apply path offset based on agent capsule radius.
	 *  Dispatches to EngineDefault or RaycastBisector based on settings. */
	virtual void ApplyPathOffset();

	/** Apply raycast-bisector path offset.
	 *  For each interior path point, computes outward bisector direction,
	 *  raycasts along it to find nearest wall, pushes point outward by CapsuleRadius
	 *  clamped to wall distance. */
	void ApplyRaycastBisectorOffset(struct FNavMeshPath* NavMeshPath, float CapsuleRadius);

	/** Get the capsule radius of the controlled pawn. */
	float GetAgentCapsuleRadius() const;

	/** Whether path offset should be applied to this path. */
	bool ShouldApplyPathOffset(const FNavPathSharedPtr& InPath) const;

	/** Whether InPath still holds exactly the offset result produced last time.
	 *  A path update that regenerated the points will differ and be offset again. */
	bool IsPathAlreadyOffset(const FNavPathSharedPtr& InPath) const;

	/** Store the offset result so the same path content is never offset twice. */
	void RememberOffsetResult(const FNavPathSharedPtr& InPath);

	/** Forget the stored offset result (path no longer qualifies for offset). */
	void ForgetOffsetResult();

	/** Draw debug visualization of the path.
	 *  @param bIsPostOffset  If true, draw as post-offset (red); if false, draw as pre-offset (green). */
	void DrawDebugPath(const FNavPathSharedPtr& InPath, bool bIsPostOffset);

private:
	/** Path last offset by this component, and the exact points it produced. */
	TWeakPtr<FNavigationPath, ESPMode::ThreadSafe> LastOffsetPath;
	TArray<FNavPathPoint> LastOffsetPoints;
};
