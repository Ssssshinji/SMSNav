// Copyright NavProject. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Navigation/PathFollowingComponent.h"
#include "SMSNavPathFollowingComponent.generated.h"

/**
 * Custom PathFollowingComponent that offsets path points away from navmesh edges
 * based on the agent's capsule radius. This prevents large agents from clipping
 * through walls on tight corridor corners.
 *
 * Supports two strategies selectable via SMSNavSettings:
 * - EngineDefault: uses FNavMeshPath::OffsetFromCorners() (topological, corridor-edge sliding)
 * - RaycastBisector: pushes corners outward along angle bisector, clamped by Detour raycast
 */
UCLASS()
class SMSNAV_API USMSNavPathFollowingComponent : public UPathFollowingComponent
{
	GENERATED_UCLASS_BODY()

public:
	//~ Begin UPathFollowingComponent interface

	/** Intercept path assignment to apply SMS-Nav offset. */
	virtual FAIRequestID RequestMove(const FAIMoveRequest& RequestData,
		FNavPathSharedPtr InPath) override;

	/** Called when path is updated -- reapply offset if needed. */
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

	/** Draw debug visualization of the path.
	 *  @param bIsPostOffset  If true, draw as post-offset (red); if false, draw as pre-offset (green). */
	void DrawDebugPath(const FNavPathSharedPtr& InPath, bool bIsPostOffset);
};
