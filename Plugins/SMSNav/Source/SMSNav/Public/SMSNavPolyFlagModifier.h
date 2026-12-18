// Copyright NavProject. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Detour/DetourNavMesh.h"

class ARecastNavMesh;
class dtNavMeshQuery;
class dtQueryFilter;
struct dtMeshTile;
struct dtPoly;

namespace SMSNavPolyFlagModifier
{
	/**
	 * Main entry: scan all polys in the given RecastNavMesh and set their flags
	 * based on corridor width (measured via dtNavMeshQuery::raycast from solid edges).
	 */
	SMSNAV_API void ApplyPolyFlags(ARecastNavMesh* RecastNavMesh);

	/**
	 * Measure the minimum corridor width for a single polygon using raycast.
	 * For each solid edge (neis[i] == 0), fires a ray perpendicular to the edge
	 * toward the polygon interior. dtNavMeshQuery::raycast automatically traverses
	 * connected polys until it hits a physical wall.
	 * Returns the minimum distance found across all solid edges, or 0 if unmeasurable.
	 */
	float MeasureMinCorridorWidth(
		const dtNavMeshQuery* NavQuery,
		const dtMeshTile* Tile,
		int32 PolyIndex,
		dtPolyRef PolyRef,
		const dtQueryFilter* Filter);

	/**
	 * Draw debug visualization of poly flags on the navmesh.
	 * Colors: Small=Green, Medium=Yellow, Large=Cyan, Huge=Red.
	 * @param Duration  How long the debug lines persist (seconds). Auto-clears after this time.
	 */
	SMSNAV_API void DrawDebugPolyFlags(UWorld* World, ARecastNavMesh* RecastNavMesh, float Duration = 30.0f);
}
