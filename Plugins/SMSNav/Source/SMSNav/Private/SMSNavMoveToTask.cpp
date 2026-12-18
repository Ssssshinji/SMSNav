// Copyright NavProject. All Rights Reserved.

#include "SMSNavMoveToTask.h"
#include "SMSNavQueryFilter.h"
#include "SMSNavModule.h"
#include "Components/CapsuleComponent.h"
#include "StateTreeExecutionContext.h"
#include "AIController.h"
#include "Navigation/PathFollowingComponent.h"

EStateTreeRunStatus FSMSNavMoveToTask::EnterState(FStateTreeExecutionContext& Context,
	const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& InstanceData = Context.GetInstanceData(*this);

	if (!InstanceData.Controller)
	{
		UE_LOG(LogSMSNav, Warning, TEXT("SMSNavMoveToTask: No Controller set"));
		return EStateTreeRunStatus::Failed;
	}

	// Determine the target
	FAIMoveRequest MoveRequest;
	if (InstanceData.TargetActor)
	{
		MoveRequest = FAIMoveRequest(InstanceData.TargetActor);
	}
	else
	{
		MoveRequest = FAIMoveRequest(InstanceData.TargetLocation);
	}

	// Configure the move request with SMS-Nav filter
	MoveRequest.SetNavigationFilter(USMSNavQueryFilter::StaticClass());
	MoveRequest.SetUsePathfinding(InstanceData.bUsePathfinding);
	MoveRequest.SetAllowPartialPath(InstanceData.bAllowPartialPath);
	MoveRequest.SetAcceptanceRadius(InstanceData.AcceptanceRadius);
	MoveRequest.SetReachTestIncludesGoalRadius(InstanceData.bStopOnOverlap);
	MoveRequest.SetCanStrafe(InstanceData.bCanStrafe);
	MoveRequest.SetRequireNavigableEndLocation(true);

	// Execute the move
	const FPathFollowingRequestResult Result = InstanceData.Controller->MoveTo(MoveRequest);
	if (Result.Code == EPathFollowingRequestResult::Failed)
	{
		UE_LOG(LogSMSNav, Warning, TEXT("SMSNavMoveToTask: MoveTo failed for %s"),
			*InstanceData.Controller->GetName());
		return EStateTreeRunStatus::Failed;
	}
	else if (Result.Code == EPathFollowingRequestResult::AlreadyAtGoal)
	{
		UE_LOG(LogSMSNav, Log, TEXT("SMSNavMoveToTask: Already at goal for %s"),
			*InstanceData.Controller->GetName());
		return EStateTreeRunStatus::Succeeded;
	}

	UE_LOG(LogSMSNav, Log, TEXT("SMSNavMoveToTask: Started moving %s -> %s"),
		*InstanceData.Controller->GetName(),
		InstanceData.TargetActor ? *InstanceData.TargetActor->GetName() : *InstanceData.TargetLocation.ToString());

	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FSMSNavMoveToTask::Tick(FStateTreeExecutionContext& Context,
	const float DeltaTime) const
{
	const FInstanceDataType& InstanceData = Context.GetInstanceData(*this);

	if (!InstanceData.Controller)
	{
		return EStateTreeRunStatus::Failed;
	}

	const UPathFollowingComponent* PathFollowing = InstanceData.Controller->GetPathFollowingComponent();
	if (!PathFollowing)
	{
		return EStateTreeRunStatus::Failed;
	}

	// Check if the move has completed
	const EPathFollowingStatus::Type Status = PathFollowing->GetStatus();
	if (Status == EPathFollowingStatus::Idle)
	{
		if (PathFollowing->DidMoveReachGoal())
		{
			// 如果目标是固定的 Location，直接算作成功
			if (InstanceData.TargetActor == nullptr)
			{
				return EStateTreeRunStatus::Succeeded;
			}

			// --- 动态目标校验阶段 ---
			const FVector AILocation = InstanceData.Controller->GetPawn()->GetActorLocation();
			const FVector TargetLocation = InstanceData.TargetActor->GetActorLocation();

			// 计算 2D 距离（忽略高度差，符合寻路逻辑）
			const float ActualDistSq = FVector::DistSquared2D(AILocation, TargetLocation);

			// 计算真实的达标半径
			// 基础允许误差 (你的 AcceptanceRadius)
			float AllowedDist = InstanceData.AcceptanceRadius;

			// 如果开启了 StopOnOverlap，必须把双方的胶囊体半径加回来，否则会陷入死循环！
			if (InstanceData.bStopOnOverlap)
			{
				if (const UCapsuleComponent* AICapsule = InstanceData.Controller->GetPawn()->FindComponentByClass<UCapsuleComponent>())
				{
					AllowedDist += AICapsule->GetScaledCapsuleRadius();
				}
				if (const UCapsuleComponent* TargetCapsule = InstanceData.TargetActor->FindComponentByClass<UCapsuleComponent>())
				{
					AllowedDist += TargetCapsule->GetScaledCapsuleRadius();
				}
			}

			// 给一个 50cm 的容差缓冲，防止因为浮点精度在边界反复横跳
			constexpr float Tolerance = 50.0f;
			const float ThresholdSq = FMath::Square(AllowedDist + Tolerance);

			if (ActualDistSq <= ThresholdSq)
			{
				// 距离足够近，这是真正的成功！
				UE_LOG(LogSMSNav, Log, TEXT("SMSNavMoveToTask: TRUE Success. Distance is %.1f"), FMath::Sqrt(ActualDistSq));
				return EStateTreeRunStatus::Succeeded;
			}
			else
			{
				// 伪成功：AI 走到了旧地点，但玩家已经跑了。
				UE_LOG(LogSMSNav, Log, TEXT("SMSNavMoveToTask: Spurious success (Target moved %.1f cm away). Re-issuing move!"), FMath::Sqrt(ActualDistSq));

				// 重新构建请求，让底层重新跑一次寻路
				FAIMoveRequest ReRequest(InstanceData.TargetActor);
				ReRequest.SetNavigationFilter(USMSNavQueryFilter::StaticClass());
				ReRequest.SetAcceptanceRadius(InstanceData.AcceptanceRadius);
				ReRequest.SetReachTestIncludesGoalRadius(InstanceData.bStopOnOverlap);
				// ... (把你 EnterState 里的其他参数也带上)

				// 重新发起移动，并告诉 StateTree 任务继续执行！
				InstanceData.Controller->MoveTo(ReRequest);
				return EStateTreeRunStatus::Running;
			}
		}
		else
		{
			UE_LOG(LogSMSNav, Warning, TEXT("SMSNavMoveToTask: Move failed/aborted for %s"),
				*InstanceData.Controller->GetName());
			return EStateTreeRunStatus::Failed;
		}
	}

	return EStateTreeRunStatus::Running;
}

void FSMSNavMoveToTask::ExitState(FStateTreeExecutionContext& Context,
	const FStateTreeTransitionResult& Transition) const
{
	UE_LOG(LogSMSNav, Log, TEXT("SMSNavMoveToTask::ExitState called (TransitionType=%d)"),
		static_cast<int32>(Transition.ChangeType));

	FInstanceDataType& InstanceData = Context.GetInstanceData(*this);

	// If we're leaving the state while still moving, abort the move
	if (InstanceData.Controller)
	{
		UPathFollowingComponent* PathFollowing = InstanceData.Controller->GetPathFollowingComponent();
		if (PathFollowing && PathFollowing->GetStatus() == EPathFollowingStatus::Moving)
		{
			UE_LOG(LogSMSNav, Log, TEXT("SMSNavMoveToTask: Aborting move for %s"),
				*InstanceData.Controller->GetName());
			PathFollowing->AbortMove(*InstanceData.Controller, FPathFollowingResultFlags::UserAbort);
		}
	}
}
