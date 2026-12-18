// Copyright NavProject. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Async/AsyncWork.h"

struct FNavMeshPath;

/**
 * Async task for path offset computation.
 * Reserved for future use: if profiling shows OffsetFromCorners is a bottleneck
 * for very long paths, this task can offload the computation to a background thread.
 *
 * Current implementation: all offset computation is synchronous (see USMSNavPathFollowingComponent).
 */
class FSMSNavPathOffsetTask : public FNonAbandonableTask
{
	friend class FAsyncTask<FSMSNavPathOffsetTask>;

public:
	FSMSNavPathOffsetTask(FNavMeshPath* InNavMeshPath, float InOffsetDistance);

	void DoWork();
	FORCEINLINE TStatId GetStatId() const;

private:
	FNavMeshPath* NavMeshPath;
	float OffsetDistance;
};
