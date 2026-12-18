// Copyright NavProject. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

SMSNAV_API DECLARE_LOG_CATEGORY_EXTERN(LogSMSNav, Log, All)

class FSMSNavModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
};
