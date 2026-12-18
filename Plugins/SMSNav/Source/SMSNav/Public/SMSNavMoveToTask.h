// Copyright NavProject. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "StateTreeTaskBase.h"
#include "SMSNavMoveToTask.generated.h"

class AAIController;

/**
 * StateTree task that moves the AI agent to a target location or actor
 * using the SMS-Nav query filter for corridor width-aware pathfinding.
 *
 * This task automatically injects USMSNavQueryFilter into the MoveTo request,
 * ensuring that the agent only follows paths through corridors wide enough
 * for its capsule radius.
 */
USTRUCT()
struct FSMSNavMoveToTaskInstanceData
{
	GENERATED_BODY()

	/** AI Controller that will execute the move */
	UPROPERTY(EditAnywhere, Category = Context)
	TObjectPtr<AAIController> Controller;

	/** Target actor to move to. If set, takes priority over TargetLocation. */
	UPROPERTY(EditAnywhere, Category = Parameter)
	TObjectPtr<AActor> TargetActor = nullptr;

	/** Target location to move to. Used only if TargetActor is null. */
	UPROPERTY(EditAnywhere, Category = Parameter)
	FVector TargetLocation = FVector::ZeroVector;

	/** Acceptance radius. Agent will stop within this distance of the target. */
	UPROPERTY(EditAnywhere, Category = Parameter, meta = (ClampMin = "-1.0"))
	float AcceptanceRadius = -1.0f;

	/** Whether to stop on overlap with the target. */
	UPROPERTY(EditAnywhere, Category = Parameter)
	bool bStopOnOverlap = true;

	/** Whether to use pathfinding. If false, moves in a straight line. */
	UPROPERTY(EditAnywhere, Category = Parameter)
	bool bUsePathfinding = true;

	/** Whether the agent can strafe while moving. */
	UPROPERTY(EditAnywhere, Category = Parameter)
	bool bCanStrafe = true;

	/** Whether to allow partial paths (when the destination is unreachable). */
	UPROPERTY(EditAnywhere, Category = Parameter)
	bool bAllowPartialPath = true;
};

USTRUCT(meta = (DisplayName = "SMS-Nav Move To", Category = "SMS-Nav"))
struct FSMSNavMoveToTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FSMSNavMoveToTaskInstanceData;

	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }

	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context,
		const FStateTreeTransitionResult& Transition) const override;

	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context,
		const float DeltaTime) const override;

	virtual void ExitState(FStateTreeExecutionContext& Context,
		const FStateTreeTransitionResult& Transition) const override;
};
