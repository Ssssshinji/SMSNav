// Copyright NavProject. All Rights Reserved.

#include "SMSNavDemoMonster.h"

#include "SMSNavDemoAIController.h"
#include "SMSNavSettings.h"

#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	const TCHAR* GroupNames[] = { TEXT("Small"), TEXT("Medium"), TEXT("Large"), TEXT("Huge") };

	// Same color coding as the plugin's poly flag debug view.
	const FLinearColor GroupColors[] =
	{
		FLinearColor(0.10f, 0.90f, 0.10f), // Small  - green
		FLinearColor(0.95f, 0.80f, 0.05f), // Medium - yellow
		FLinearColor(0.05f, 0.80f, 0.95f), // Large  - cyan
		FLinearColor(0.95f, 0.10f, 0.10f), // Huge   - red
	};
}

ASMSNavDemoMonster::ASMSNavDemoMonster()
{
	PrimaryActorTick.bCanEverTick = false;

	GetCapsuleComponent()->InitCapsuleSize(45.f, 90.f);
	GetCapsuleComponent()->SetCollisionProfileName(TEXT("Pawn"));
	// Dynamic NavMesh generation would otherwise carve holes where monsters stand.
	GetCapsuleComponent()->SetCanEverAffectNavigation(false);

	// ACharacter's skeletal mesh is unused; hide it and add a static cylinder instead.
	GetMesh()->SetVisibility(false);
	GetMesh()->SetCanEverAffectNavigation(false);

	Visual = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Visual"));
	Visual->SetupAttachment(GetCapsuleComponent());
	Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Visual->SetCanEverAffectNavigation(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CylinderMesh.Succeeded())
	{
		Visual->SetStaticMesh(CylinderMesh.Object);
	}

	AIControllerClass = ASMSNavDemoAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	bUseControllerRotationYaw = false;
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bOrientRotationToMovement = true;
	Movement->RotationRate = FRotator(0.f, 180.f, 0.f);
	Movement->MaxWalkSpeed = 180.f;
}

void ASMSNavDemoMonster::ConfigureForGroup(ESMSNavCapsuleRadiusGroups InGroup)
{
	RadiusGroup = InGroup;

	const USMSNavSettings* Settings = USMSNavSettings::Get();
	const float Radius = Settings ? Settings->RadiusGroupValues.FindRef(InGroup) : 45.f;
	const float HalfHeight = Radius * 2.f;

	GetCapsuleComponent()->SetCapsuleSize(Radius, HalfHeight);

	// Engine cylinder is 100 cm tall / 100 cm wide; scale it to the capsule.
	const float Scale = Radius * 2.f / 100.f;
	Visual->SetRelativeScale3D(FVector(Scale));
	Visual->SetRelativeLocation(FVector(0.f, 0.f, -HalfHeight + 50.f * Scale));

	const int32 GroupIndex = FMath::Clamp(static_cast<int32>(InGroup), 0, 3);
	Label = FString::Printf(TEXT("%s (R=%.0f)"), GroupNames[GroupIndex], Radius);

	if (UMaterialInterface* BaseMaterial = LoadObject<UMaterialInterface>(
		nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
	{
		UMaterialInstanceDynamic* BodyMaterial = UMaterialInstanceDynamic::Create(BaseMaterial, this);
		BodyMaterial->SetVectorParameterValue(TEXT("Color"), GroupColors[GroupIndex]);
		Visual->SetMaterial(0, BodyMaterial);
	}
}
