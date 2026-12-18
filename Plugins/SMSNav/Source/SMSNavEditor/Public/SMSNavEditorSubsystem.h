// Copyright NavProject. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "EditorSubsystem.h"
#include "SMSNavEditorSubsystem.generated.h"

/**
 * Editor subsystem that serves as a thin wrapper for the SMS-Nav WorldSubsystem.
 *
 * The actual poly flag application logic has been moved to USMSNavWorldSubsystem,
 * which works in both editor and runtime (PIE / packaged game).
 * This editor subsystem remains for backward compatibility and to ensure
 * the WorldSubsystem is initialized promptly in the editor environment.
 */
UCLASS(MinimalAPI)
class USMSNavEditorSubsystem : public UEditorSubsystem
{
	GENERATED_BODY()

public:
	SMSNAVEDITOR_API virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	SMSNAVEDITOR_API virtual void Deinitialize() override;
};
