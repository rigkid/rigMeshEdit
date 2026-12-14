#pragma once

#include <cstdint>
#include <limits>
#include "ecs/MEcs.h"

namespace rig {
namespace meshEdit {

struct PickHit {
	entt::entity entity = entt::null;
	uint32_t face = 0;
	uint32_t vertex = std::numeric_limits<uint32_t>::max();
	float t = 1e30f;
};

/**
 * @brief Ray-pick the closest authored face under a viewport pixel.
 * @details Uses active `CCamera` + `CTransform::world` (calls `SHierarchy`).
 * Hits a tessellated triangle, then maps to the n-gon face. Skips line meshes.
 * @return true when a face was hit.
 */
bool pickFace(rigkit::MEcs& ecs, int viewportW, int viewportH, float mouseX, float mouseY,
			  PickHit& out);

/**
 * @brief Ray-pick the closest visible 3D object (`CMesh`, `CSphere`, or `CInstance`).
 * @details Uses active `CCamera` + `CTransform::world` (calls `SHierarchy`).
 * Skips hidden entities (`CRenderVisibility::visible == false`) and line meshes.
 * @return true when an entity was hit.
 */
bool pickObject(rigkit::MEcs& ecs, int viewportW, int viewportH, float mouseX, float mouseY,
				PickHit& out);

/**
 * @brief Screen-space pick the closest mesh vertex under a viewport pixel.
 * @details Hits within `pixelRadius` of the cursor; prefers nearer depth.
 * @return true when a vertex was hit.
 */
bool pickVertex(rigkit::MEcs& ecs, int viewportW, int viewportH, float mouseX, float mouseY,
				PickHit& out, float pixelRadius = 12.f);

/**
 * @brief Apply a pick hit to face selection.
 * @details Selects the mesh entity (`CSelection`). Sets or toggles `CFaceSelection`
 * for the hit face (`toggle` when Ctrl-style multi-select). Clears vertex selection.
 */
void applyFacePick(rigkit::MEcs& ecs, const PickHit& hit, bool toggleFace);

/**
 * @brief Apply a pick hit to vertex selection.
 * @details Selects the mesh entity. Sets or toggles `CVertexSelection`. Clears faces.
 */
void applyVertexPick(rigkit::MEcs& ecs, const PickHit& hit, bool toggleVertex);

} // namespace meshEdit
} // namespace rig
