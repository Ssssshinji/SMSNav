// Copyright NavProject. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "SMSNavTypes.h"
#include "SMSNavDemoMonster.generated.h"

class UStaticMeshComponent;

/**
 * Capsule-bodied demo monster. Its capsule radius comes from the SMS-Nav radius
 * group, which is what both the query filter and the path offset component read.
 */
UCLASS()
class ASMSNavDemoMonster : public ACharacter
{
	GENERATED_BODY()

public:
	ASMSNavDemoMonster();

	/** Resize the capsule and mesh for the given group. Call before FinishSpawning. */
	void ConfigureForGroup(ESMSNavCapsuleRadiusGroups InGroup);

	ESMSNavCapsuleRadiusGroups GetRadiusGroup() const { return RadiusGroup; }
	const FString& GetLabel() const { return Label; }

private:
	/** Colored cylinder standing in for the monster's body. */
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Visual;

	UPROPERTY()
	ESMSNavCapsuleRadiusGroups RadiusGroup = ESMSNavCapsuleRadiusGroups::Small;

	UPROPERTY()
	FString Label;
};
