// Copyright NavProject. All Rights Reserved.

#include "SMSNavSettings.h"
#include "SMSNavModule.h"

USMSNavSettings::USMSNavSettings()
{
	// Default radius values in cm
	RadiusGroupValues.Add(ESMSNavCapsuleRadiusGroups::Small, 22.0f);
	RadiusGroupValues.Add(ESMSNavCapsuleRadiusGroups::Medium, 45.0f);
	RadiusGroupValues.Add(ESMSNavCapsuleRadiusGroups::Large, 80.0f);
	RadiusGroupValues.Add(ESMSNavCapsuleRadiusGroups::Huge, 120.0f);
}

FText USMSNavSettings::GetSectionText() const
{
	return NSLOCTEXT("SMSNav", "SectionText", "SMS-Nav");
}

const USMSNavSettings* USMSNavSettings::Get()
{
	return GetDefault<USMSNavSettings>();
}
