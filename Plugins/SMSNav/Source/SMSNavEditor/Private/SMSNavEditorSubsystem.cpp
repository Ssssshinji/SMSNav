// Copyright NavProject. All Rights Reserved.

#include "SMSNavEditorSubsystem.h"
#include "SMSNavWorldSubsystem.h"
#include "SMSNavModule.h"

#include "Engine/World.h"
#include "Editor.h"

void USMSNavEditorSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	UE_LOG(LogSMSNav, Log, TEXT("SMS-Nav Editor subsystem initialized"));

	// The WorldSubsystem handles all the actual poly flag application.
	// We just ensure it gets initialized promptly when the editor world is ready.
	if (GEditor)
	{
		const auto& WorldContexts = GEditor->GetWorldContexts();
		for (const FWorldContext& Ctx : WorldContexts)
		{
			UWorld* World = Ctx.World();
			if (World && World->GetSubsystem<USMSNavWorldSubsystem>())
			{
				UE_LOG(LogSMSNav, Log, TEXT("SMS-Nav EditorSubsystem: WorldSubsystem already initialized for %s"), *World->GetName());
			}
		}
	}
}

void USMSNavEditorSubsystem::Deinitialize()
{
	Super::Deinitialize();
}
