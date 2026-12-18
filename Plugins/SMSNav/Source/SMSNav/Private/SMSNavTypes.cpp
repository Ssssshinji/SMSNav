// Copyright NavProject. All Rights Reserved.

#include "SMSNavTypes.h"

ESMSNavCapsuleRadiusGroups SMSNavHelpers::RadiusToGroup(
	float CapsuleRadius,
	const TMap<ESMSNavCapsuleRadiusGroups, float>& RadiusMap)
{
	ESMSNavCapsuleRadiusGroups Result = ESMSNavCapsuleRadiusGroups::Small;

	// Sort groups by enum value and find the smallest group that fits
	float SmallestMatchingRadius = MAX_flt;
	for (const auto& Pair : RadiusMap)
	{
		if (Pair.Value >= CapsuleRadius && Pair.Value < SmallestMatchingRadius)
		{
			SmallestMatchingRadius = Pair.Value;
			Result = Pair.Key;
		}
	}

	// If no group is large enough, fall back to the largest group
	if (SmallestMatchingRadius == MAX_flt && RadiusMap.Num() > 0)
	{
		float LargestRadius = -1.0f;
		for (const auto& Pair : RadiusMap)
		{
			if (Pair.Value > LargestRadius)
			{
				LargestRadius = Pair.Value;
				Result = Pair.Key;
			}
		}
	}

	return Result;
}

uint16 SMSNavHelpers::WidthToFlagBits(
	float PhysicalWidthCm, // 注意：传进来的必须是已经补偿过的真实物理宽度
	const TMap<ESMSNavCapsuleRadiusGroups, float>& RadiusMap)
{
	uint16 Flags = 0;
	for (const auto& Pair : RadiusMap)
	{
		// 目标怪物需要的物理总直径
		float RequiredDiameter = 2.0f * Pair.Value;

		// 直接拿传进来的物理宽度硬碰硬对比
		if (PhysicalWidthCm >= RequiredDiameter)
		{
			Flags |= RadiusGroupToFlag(Pair.Key);
		}
	}
	return Flags;
}
