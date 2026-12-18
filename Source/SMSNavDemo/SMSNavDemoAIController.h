// Copyright NavProject. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "SMSNavDemoAIController.generated.h"

/**
 * AI controller that swaps the stock UPathFollowingComponent for the SMS-Nav one.
 *
 * USMSNavPathFollowingComponent pushes path points away from NavMesh edges by the
 * possessed pawn's capsule radius, so a 240 cm wide monster doesn't clip through
 * the walls of a 320 cm corridor.
 */
UCLASS()
class ASMSNavDemoAIController : public AAIController
{
	GENERATED_BODY()

public:
	explicit ASMSNavDemoAIController(const FObjectInitializer& ObjectInitializer);
};
