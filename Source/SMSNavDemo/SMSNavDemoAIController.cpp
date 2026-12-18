// Copyright NavProject. All Rights Reserved.

#include "SMSNavDemoAIController.h"
#include "SMSNavPathFollowingComponent.h"

ASMSNavDemoAIController::ASMSNavDemoAIController(const FObjectInitializer& ObjectInitializer)
	// AAIController creates "PathFollowingComponent" with CreateOptionalDefaultSubobject;
	// overriding the class here makes it construct USMSNavPathFollowingComponent instead.
	: Super(ObjectInitializer.SetDefaultSubobjectClass<USMSNavPathFollowingComponent>(TEXT("PathFollowingComponent")))
{
}
