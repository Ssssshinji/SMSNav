// Copyright NavProject. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "SMSNavTypes.h"
#include "SMSNavSettings.generated.h"

/**
 * Project-wide settings for the SMS-Nav plugin.
 * Access via Project Settings > Plugins > SMS-Nav.
 */
UCLASS(config = Game, defaultconfig, meta = (DisplayName = "SMS-Nav Settings"))
class SMSNAV_API USMSNavSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	USMSNavSettings();

	//~ Begin UDeveloperSettings interface
	virtual FName GetCategoryName() const override { return FName("Plugins"); }
	virtual FText GetSectionText() const override;
	//~ End UDeveloperSettings interface

	/** Map from named radius group to actual capsule radius in cm. */
	UPROPERTY(EditAnywhere, Config, Category = "Agent Sizes",
		meta = (ToolTip = "Map capsule radius group names to actual radius values in cm"))
	TMap<ESMSNavCapsuleRadiusGroups, float> RadiusGroupValues;

	/** The agent radius (cm) used when generating the NavMesh.
	 *  The NavMesh boundary is shrunk inward by this amount from physical walls.
	 *  This value must match the Supported Agents radius in Navigation System settings.
	 *  Used to correct measured corridor widths: physical_width = measured + 2 * this value. */
	UPROPERTY(EditAnywhere, Config, Category = "Agent Sizes",
		meta = (ToolTip = "Base agent radius used during NavMesh generation, in cm"))
	float BaseNavMeshAgentRadius = 34.5f;

	/** Whether to enable path offset (pushing agents away from navmesh edges). */
	UPROPERTY(EditAnywhere, Config, Category = "Path Offset")
	bool bEnablePathOffset = true;

	/** Strategy for pushing path points away from navmesh edges. */
	UPROPERTY(EditAnywhere, Config, Category = "Path Offset")
	ESMSNavPathOffsetStrategy PathOffsetStrategy = ESMSNavPathOffsetStrategy::EngineDefault;

	/** RaycastBisector: multiplier applied to capsule radius to determine how far to trace outward.
	 *  Higher values detect walls further away but may overshoot in tight corridors. */
	UPROPERTY(EditAnywhere, Config, Category = "Path Offset",
		meta = (ClampMin = "0.5", ClampMax = "5.0",
				EditCondition = "PathOffsetStrategy == ESMSNavPathOffsetStrategy::RaycastBisector"))
	float RaycastBisectorTraceMultiplier = 1.5f;

	/** Minimum path point count to trigger offset computation. Paths with fewer points are skipped. */
	UPROPERTY(EditAnywhere, Config, Category = "Path Offset", meta = (ClampMin = "2"))
	int32 MinPathPointsForOffset = 3;

	/** Whether to draw debug visualization of poly flags in editor. */
	UPROPERTY(EditAnywhere, Config, Category = "Debug")
	bool bDebugDrawPolyFlags = false;

	/** Whether to draw debug visualization of AI paths (green=before offset, red=after offset). */
	UPROPERTY(EditAnywhere, Config, Category = "Debug")
	bool bDebugDrawPath = false;

	/** How long debug path lines persist (seconds). */
	UPROPERTY(EditAnywhere, Config, Category = "Debug", meta = (ClampMin = "0.1", ClampMax = "30"))
	float DebugDrawPathDuration = 5.0f;

	/** Get the singleton settings object. */
	static const USMSNavSettings* Get();
};
