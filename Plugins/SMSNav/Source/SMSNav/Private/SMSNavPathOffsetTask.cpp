// Copyright NavProject. All Rights Reserved.

#include "SMSNavPathOffsetTask.h"
#include "NavMesh/NavMeshPath.h"

FSMSNavPathOffsetTask::FSMSNavPathOffsetTask(FNavMeshPath* InNavMeshPath, float InOffsetDistance)
	: NavMeshPath(InNavMeshPath)
	, OffsetDistance(InOffsetDistance)
{
}

void FSMSNavPathOffsetTask::DoWork()
{
	if (NavMeshPath)
	{
		NavMeshPath->OffsetFromCorners(static_cast<FVector::FReal>(OffsetDistance));
	}
}

FORCEINLINE TStatId FSMSNavPathOffsetTask::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(FSMSNavPathOffsetTask, STATGROUP_ThreadPoolAsyncTasks);
}
