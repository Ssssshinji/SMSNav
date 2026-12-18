// Copyright NavProject. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "NavFilters/NavigationQueryFilter.h"
#include "SMSNavTypes.h"
#include "SMSNavQueryFilter.generated.h"

/**
 * Custom navigation query filter that restricts pathfinding based on agent capsule radius.
 *
 * Uses the per-querier instantiation mechanism (bInstantiateForQuerier = true).
 * When a pathfinding request is made, InitializeFilter() is called with the Querier
 * (typically a Pawn or Controller). We read the pawn's capsule radius, determine which
 * size group it belongs to, and set IncludeFlags to that group's bit.
 *
 * Flag semantics (cumulative): wider corridors have MORE bits set.
 * A corridor passable by Large agents also has SmallPassable|MediumPassable|LargePassable.
 * Setting IncludeFlags = LargePassable means only polys with the LargePassable bit pass,
 * which effectively excludes narrow corridors that only have SmallPassable.
 *
 * Detour A* filter logic: (poly.flags & IncludeFlags) == IncludeFlags
 */
UCLASS(Blueprintable, Config = Game, DefaultConfig)
class SMSNAV_API USMSNavQueryFilter : public UNavigationQueryFilter
{
	GENERATED_UCLASS_BODY()

public:
	//~ Begin UNavigationQueryFilter interface

	/** Called per-querier when bInstantiateForQuerier is true.
	 *  Reads the Querier's capsule radius and sets IncludeFlags on the Filter
	 *  to only include polys wide enough for this agent. */
	virtual void InitializeFilter(
		const ANavigationData& NavData,
		const UObject* Querier,
		FNavigationQueryFilter& Filter) const override;

	//~ End UNavigationQueryFilter interface

protected:
	/** Extract the capsule radius from the Querier object.
	 *  Supports APawn (via GetCapsuleComponent), AController (via GetPawn),
	 *  and falls back to DefaultCapsuleRadius. */
	float GetCapsuleRadiusFromQuerier(const UObject* Querier) const;

	/** Fallback radius if the Querier has no capsule component. */
	UPROPERTY(EditAnywhere, Category = "SMS-Nav")
	float DefaultCapsuleRadius = 45.0f;
};
