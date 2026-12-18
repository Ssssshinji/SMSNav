// Copyright NavProject. All Rights Reserved.

#include "SMSNavPolyFlagModifier.h"
#include "SMSNavTypes.h"
#include "SMSNavSettings.h"
#include "SMSNavModule.h"

#include "NavMesh/RecastNavMesh.h"
#include "NavMesh/PImplRecastNavMesh.h"
#include "NavMesh/RecastHelpers.h"
#include "Detour/DetourNavMesh.h"
#include "Detour/DetourNavMeshQuery.h"
#include "Detour/DetourNavMeshBuilder.h"
#include "Detour/DetourStatus.h"
#include "Engine/World.h"
#include "DrawDebugHelpers.h"

void SMSNavPolyFlagModifier::ApplyPolyFlags(ARecastNavMesh* RecastNavMesh)
{
	if (!RecastNavMesh)
	{
		UE_LOG(LogSMSNav, Warning, TEXT("ApplyPolyFlags: RecastNavMesh is null"));
		return;
	}

	dtNavMesh* DetourMesh = RecastNavMesh->GetRecastMesh();
	if (!DetourMesh)
	{
		UE_LOG(LogSMSNav, Warning, TEXT("ApplyPolyFlags: DetourNavMesh is null"));
		return;
	}

	const USMSNavSettings* Settings = USMSNavSettings::Get();
	if (!Settings)
	{
		UE_LOG(LogSMSNav, Warning, TEXT("ApplyPolyFlags: SMSNavSettings is null"));
		return;
	}

	// Create a dtNavMeshQuery for raycasting across connected polys.
	dtNavMeshQuery* NavQuery = dtAllocNavMeshQuery();
	if (!NavQuery)
	{
		UE_LOG(LogSMSNav, Error, TEXT("ApplyPolyFlags: Failed to allocate dtNavMeshQuery"));
		return;
	}

	const dtStatus InitStatus = NavQuery->init(DetourMesh, 4096);
	if (dtStatusFailed(InitStatus))
	{
		UE_LOG(LogSMSNav, Error, TEXT("ApplyPolyFlags: Failed to init dtNavMeshQuery"));
		dtFreeNavMeshQuery(NavQuery);
		return;
	}

	// Setup filter: traverse all walkable polys regardless of flags.
	dtQueryFilter Filter;
	Filter.setIncludeFlags(0xFFFF);
	Filter.setExcludeFlags(0);

	// Read the actual agent radius from the RecastNavMesh — this is the radius
	// the navmesh was shrunk by during generation. Using the settings fallback
	// only if the RecastNavMesh doesn't have a valid value.
	float BaseAgentRadius = RecastNavMesh->AgentRadius;
	if (BaseAgentRadius <= 0.f)
	{
		BaseAgentRadius = Settings->BaseNavMeshAgentRadius;
	}
	UE_LOG(LogSMSNav, Log, TEXT("ApplyPolyFlags: AgentRadius = %.1f cm (from RecastNavMesh)"), BaseAgentRadius);

	const dtNavMesh* ConstDetourMesh = DetourMesh;
	const int32 MaxTiles = ConstDetourMesh->getMaxTiles();
	int32 TotalPolysModified = 0;
	int32 PolysSmall = 0, PolysMedium = 0, PolysLarge = 0, PolysHuge = 0;

	for (int32 TileIdx = 0; TileIdx < MaxTiles; ++TileIdx)
	{
		const dtMeshTile* Tile = ConstDetourMesh->getTile(TileIdx);
		if (!Tile || !Tile->header || Tile->header->polyCount == 0)
		{
			continue;
		}

		for (int32 PolyIdx = 0; PolyIdx < Tile->header->polyCount; ++PolyIdx)
		{
			const dtPoly& Poly = Tile->polys[PolyIdx];

			// Skip off-mesh connections
			if (Poly.getType() != DT_POLYTYPE_GROUND)
			{
				continue;
			}

			const dtPolyRef PolyRef = ConstDetourMesh->encodePolyId(
				Tile->salt,
				static_cast<unsigned int>(TileIdx),
				static_cast<unsigned int>(PolyIdx));

			// Measure corridor width via raycast from solid edges
			const float MeasuredWidth = MeasureMinCorridorWidth(
				NavQuery, Tile, PolyIdx, PolyRef, &Filter);

			// Shrinkage correction:
			// The navmesh boundary is shrunk inward by BaseAgentRadius from each wall.
			// So physical_width = measured_distance + 2 * BaseAgentRadius
			const float PhysicalWidth = MeasuredWidth + BaseAgentRadius * 2.0f;

			// Compute flag bits based on physical corridor width
			const uint16 FlagBits = SMSNavHelpers::WidthToFlagBits(PhysicalWidth, Settings->RadiusGroupValues);

			// Sample log: print first 5 polys per tile to avoid spam
			if (PolyIdx < 5)
			{
				UE_LOG(LogSMSNav, Log,
					TEXT("  Poly [Tile=%d Poly=%d] Measured=%.1f cm Physical=%.1f cm Flags=0x%04X"),
					TileIdx, PolyIdx, MeasuredWidth, PhysicalWidth, FlagBits);
			}

			DetourMesh->setPolyFlags(PolyRef, FlagBits);
			++TotalPolysModified;

			// Track width distribution
			if (FlagBits & static_cast<uint16>(ESMSNavCustomFlags::HugePassable))   ++PolysHuge;
			else if (FlagBits & static_cast<uint16>(ESMSNavCustomFlags::LargePassable))  ++PolysLarge;
			else if (FlagBits & static_cast<uint16>(ESMSNavCustomFlags::MediumPassable)) ++PolysMedium;
			else if (FlagBits & static_cast<uint16>(ESMSNavCustomFlags::SmallPassable))  ++PolysSmall;
		}
	}

	UE_LOG(LogSMSNav, Log, TEXT("ApplyPolyFlags: Modified %d polys across %d tiles"),
		TotalPolysModified, MaxTiles);
	UE_LOG(LogSMSNav, Log,
		TEXT("  Width distribution: Small=%d Medium=%d Large=%d Huge=%d"),
		PolysSmall, PolysMedium, PolysLarge, PolysHuge);

	dtFreeNavMeshQuery(NavQuery);
}

float SMSNavPolyFlagModifier::MeasureMinCorridorWidth(
	const dtNavMeshQuery* NavQuery,
	const dtMeshTile* Tile,
	int32 PolyIndex,
	dtPolyRef PolyRef,
	const dtQueryFilter* Filter)
{
	if (!NavQuery || !Tile || !Tile->header || PolyIndex >= Tile->header->polyCount)
	{
		return 0.0f;
	}

	const dtPoly& Poly = Tile->polys[PolyIndex];
	const int32 VertCount = static_cast<int32>(Poly.vertCount);

	if (VertCount < 3)
	{
		return 0.0f;
	}

	// Compute poly centroid on the XZ plane (Detour Y-up convention).
	float CentroidX = 0.0f, CentroidZ = 0.0f;
	for (int32 i = 0; i < VertCount; ++i)
	{
		const int32 VIdx = Poly.verts[i] * 3;
		CentroidX += static_cast<float>(Tile->verts[VIdx + 0]);
		CentroidZ += static_cast<float>(Tile->verts[VIdx + 2]);
	}
	CentroidX /= VertCount;
	CentroidZ /= VertCount;

	float MinWidth = FLT_MAX;

	// Max ray length for corridor width measurement (2000 cm should exceed any corridor)
	constexpr float RayLength = 2000.0f;

	// For each solid edge (neis[i] == 0, meaning physical wall), fire a raycast inward.
	for (int32 EdgeIdx = 0; EdgeIdx < VertCount; ++EdgeIdx)
	{
		// Only process solid edges — portal edges (neis != 0) are air, not walls.
		if (Poly.neis[EdgeIdx] != 0)
		{
			continue;
		}

		const int32 NextIdx = (EdgeIdx + 1) % VertCount;
		const int32 V0Idx = Poly.verts[EdgeIdx] * 3;
		const int32 V1Idx = Poly.verts[NextIdx] * 3;

		// Edge midpoint
		const float MidX = (static_cast<float>(Tile->verts[V0Idx + 0]) + static_cast<float>(Tile->verts[V1Idx + 0])) * 0.5f;
		const float MidY = (static_cast<float>(Tile->verts[V0Idx + 1]) + static_cast<float>(Tile->verts[V1Idx + 1])) * 0.5f;
		const float MidZ = (static_cast<float>(Tile->verts[V0Idx + 2]) + static_cast<float>(Tile->verts[V1Idx + 2])) * 0.5f;

		// Edge direction on the XZ plane
		const float EdgeDx = static_cast<float>(Tile->verts[V1Idx + 0]) - static_cast<float>(Tile->verts[V0Idx + 0]);
		const float EdgeDz = static_cast<float>(Tile->verts[V1Idx + 2]) - static_cast<float>(Tile->verts[V0Idx + 2]);

		// Two candidate inward normals (perpendicular to edge)
		float N1x = -EdgeDz, N1z = EdgeDx;
		float N2x = EdgeDz, N2z = -EdgeDx;

		// Pick the one pointing toward the polygon centroid
		const float ToCx = CentroidX - MidX;
		const float ToCz = CentroidZ - MidZ;
		const float Dot1 = N1x * ToCx + N1z * ToCz;
		const float Dot2 = N2x * ToCx + N2z * ToCz;

		float Nx, Nz;
		if (Dot1 > Dot2)
		{
			Nx = N1x; Nz = N1z;
		}
		else
		{
			Nx = N2x; Nz = N2z;
		}

		// Normalize the inward direction
		float Len = FMath::Sqrt(Nx * Nx + Nz * Nz);
		if (Len < 1e-6f)
		{
			continue;
		}
		Nx /= Len;
		Nz /= Len;

		// Nudge the start point slightly inward (1 cm) to avoid starting exactly on the edge.
		constexpr float NudgeDist = 1.0f;
		const float StartX = MidX + Nx * NudgeDist;
		const float StartZ = MidZ + Nz * NudgeDist;

		// Ray end: far along the inward normal
		const float EndX = StartX + Nx * RayLength;
		const float EndZ = StartZ + Nz * RayLength;

		// Prepare raycast parameters (UE 5.7 Detour uses individual output params, not dtRaycastHit)
		const dtReal StartPos[3] = { static_cast<dtReal>(StartX), static_cast<dtReal>(MidY), static_cast<dtReal>(StartZ) };
		const dtReal EndPos[3]   = { static_cast<dtReal>(EndX),   static_cast<dtReal>(MidY), static_cast<dtReal>(EndZ) };

		dtReal HitT = DT_REAL_MAX;
		dtReal HitNormal[3] = { 0, 0, 0 };

		// Path buffer for visited polys (raycast needs this to traverse connected polys)
		constexpr int32 MaxPathSize = 256;
		dtPolyRef VisitedPath[MaxPathSize];
		int32 PathCount = 0;

		const dtStatus RayStatus = NavQuery->raycast(
			PolyRef, StartPos, EndPos, Filter,
			&HitT, HitNormal,
			VisitedPath, &PathCount, MaxPathSize);

		if (dtStatusSucceed(RayStatus))
		{
			float Distance;
			if (HitT >= 1.0f || HitT >= DT_REAL_MAX)
			{
				// Ray didn't hit any wall within the ray length — corridor is wider than RayLength
				Distance = RayLength + NudgeDist;
			}
			else
			{
				// HitT is the ratio along the ray where the wall was hit
				// HitT 是比例，算出实际飞行距离后，必须把起点的内移量加回来！
        		Distance = (RayLength * static_cast<float>(HitT)) + NudgeDist;
			}

			if (Distance < MinWidth)
			{
				MinWidth = Distance;
			}
		}
	}

	// If no solid edges were found, this poly is in an open area.
	// Return 0 to indicate unmeasurable — it will get flags based on neighbor propagation
	// in a future enhancement. For now, polys with no solid edges get all flags.
	return (MinWidth < FLT_MAX) ? MinWidth : RayLength;
}

void SMSNavPolyFlagModifier::DrawDebugPolyFlags(UWorld* World, ARecastNavMesh* RecastNavMesh, float Duration)
{
	if (!World || !RecastNavMesh || Duration <= 0.f)
	{
		return;
	}

	dtNavMesh* DetourMesh = RecastNavMesh->GetRecastMesh();
	if (!DetourMesh)
	{
		return;
	}

	// Clear previous persistent debug lines to avoid overlap from prior calls
	FlushPersistentDebugLines(World);

	const dtNavMesh* ConstDetourMesh = DetourMesh;

	// Color mapping based on the narrowest passable group
	auto GetFlagColor = [](uint16 Flags) -> FColor
	{
		if (Flags & static_cast<uint16>(ESMSNavCustomFlags::HugePassable))
		{
			return FColor::Red;
		}
		if (Flags & static_cast<uint16>(ESMSNavCustomFlags::LargePassable))
		{
			return FColor::Cyan;
		}
		if (Flags & static_cast<uint16>(ESMSNavCustomFlags::MediumPassable))
		{
			return FColor::Yellow;
		}
		if (Flags & static_cast<uint16>(ESMSNavCustomFlags::SmallPassable))
		{
			return FColor::Green;
		}
		return FColor(128, 128, 128);
	};

	int32 PolyCount = 0;
	const int32 MaxTiles = ConstDetourMesh->getMaxTiles();

	for (int32 TileIdx = 0; TileIdx < MaxTiles; ++TileIdx)
	{
		const dtMeshTile* Tile = ConstDetourMesh->getTile(TileIdx);
		if (!Tile || !Tile->header || Tile->header->polyCount == 0)
		{
			continue;
		}

		for (int32 PolyIdx = 0; PolyIdx < Tile->header->polyCount; ++PolyIdx)
		{
			const dtPoly& Poly = Tile->polys[PolyIdx];
			if (Poly.getType() != DT_POLYTYPE_GROUND)
			{
				continue;
			}

			dtPolyRef PolyRef = ConstDetourMesh->encodePolyId(
				Tile->salt,
				static_cast<unsigned int>(TileIdx),
				static_cast<unsigned int>(PolyIdx));
			unsigned short Flags = 0;
			DetourMesh->getPolyFlags(PolyRef, &Flags);

			const FColor Color = GetFlagColor(Flags);

			const int32 VertCount = static_cast<int32>(Poly.vertCount);
			for (int32 i = 0; i < VertCount; ++i)
			{
				const int32 NextI = (i + 1) % VertCount;
				const int32 V0Idx = Poly.verts[i] * 3;
				const int32 V1Idx = Poly.verts[NextI] * 3;

				const FVector P0 = Recast2UnrealPoint(&Tile->verts[V0Idx]);
				const FVector P1 = Recast2UnrealPoint(&Tile->verts[V1Idx]);

				DrawDebugLine(World, P0, P1, Color, false, Duration, 0, 3.0f);
			}
			++PolyCount;
		}
	}

	UE_LOG(LogSMSNav, Log, TEXT("DrawDebugPolyFlags: Drew %d polys for %.1fs"), PolyCount, Duration);
}
