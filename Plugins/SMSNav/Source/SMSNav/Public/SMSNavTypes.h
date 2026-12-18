// Copyright NavProject. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "SMSNavTypes.generated.h"

/** Named capsule radius groups. Designers configure actual radius values in SMSNavSettings. */
UENUM(BlueprintType)
enum class ESMSNavCapsuleRadiusGroups : uint8
{
	Small  = 0,
	Medium = 1,
	Large  = 2,
	Huge   = 3,
};

/**
 * Bitwise flag enum. Each bit represents a corridor width tier.
 *  A poly's flags indicate which agent sizes can traverse it.
 *  e.g., if bit 0 (SmallPassable) is set, a Small agent can pass through.
 *  Wider corridors have MORE bits set (cumulative): a Large-passable corridor
 *  also has SmallPassable|MediumPassable set.
 *
 * Note: UE BlueprintType only supports uint8 enum base, but we only need
 * 4 bits for our 4 size groups, so this is sufficient.
 */
UENUM(BlueprintType, Meta = (Bitflags, UseEnumValuesAsMaskValuesInEditor = "true"))
enum class ESMSNavCustomFlags : uint8
{
	None           = 0,
	SmallPassable  = (1 << 0),   // 0x01
	MediumPassable = (1 << 1),   // 0x02
	LargePassable  = (1 << 2),   // 0x04
	HugePassable   = (1 << 3),   // 0x08
};
ENUM_CLASS_FLAGS(ESMSNavCustomFlags);

/** Path offset strategy for pushing agents away from navmesh edges at corners. */
UENUM(BlueprintType)
enum class ESMSNavPathOffsetStrategy : uint8
{
	/** UE built-in OffsetFromCorners (topological, slides along corridor edges). */
	EngineDefault = 0,
	/** Raycast bisector: push corners outward along angle bisector, clamped by Detour raycast. */
	RaycastBisector = 1,
};

namespace SMSNavHelpers
{
	/** Convert a radius group enum value to its corresponding single-bit flag. */
	inline uint16 RadiusGroupToFlag(ESMSNavCapsuleRadiusGroups Group)
	{
		return static_cast<uint16>(1 << static_cast<uint8>(Group));
	}

	/**
	 * Find which radius group a given capsule radius belongs to.
	 * Returns the smallest group whose configured radius is >= the input radius.
	 * Falls back to the largest group if the radius exceeds all configured values.
	 */
	SMSNAV_API ESMSNavCapsuleRadiusGroups RadiusToGroup(
		float CapsuleRadius,
		const TMap<ESMSNavCapsuleRadiusGroups, float>& RadiusMap);

	/**
	 * Convert a measured corridor width (in cm) to the appropriate flag bitmask.
	 * Sets all bits for agent groups whose diameter (2 * radius) fits within the width.
	 */
	SMSNAV_API uint16 WidthToFlagBits(
		float WidthCm,
		const TMap<ESMSNavCapsuleRadiusGroups, float>& RadiusMap);
}
