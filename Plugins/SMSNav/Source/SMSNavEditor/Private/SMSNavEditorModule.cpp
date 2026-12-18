// Copyright NavProject. All Rights Reserved.

#include "SMSNavEditorModule.h"
#include "SMSNavModule.h"

IMPLEMENT_MODULE(FSMSNavEditorModule, SMSNavEditor)

void FSMSNavEditorModule::StartupModule()
{
	UE_LOG(LogSMSNav, Log, TEXT("SMS-Nav Editor module starting up"));
}

void FSMSNavEditorModule::ShutdownModule()
{
	UE_LOG(LogSMSNav, Log, TEXT("SMS-Nav Editor module shutting down"));
}
