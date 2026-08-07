#pragma once

#include "ecs/MEcs.h"

#include <cstdint>

namespace rig {
namespace meshEdit {

struct PickHit {
	entt::entity entity = entt::null;
	uint32_t face = 0;
	float t = 1e30f;
};

/**
 * @brief Ray-pick the closest triangle under a viewport pixel.
 * @details Uses active `CCamera` + `CTransform::world` (calls `SHierarchy`).
 * Skips line meshes. Mouse coords are GLFW-style (origin top-left).
 * @return true when a triangle was hit.
 */
bool pickFace(rigkit::MEcs& ecs, int viewportW, int viewportH, float mouseX, float mouseY,
			  PickHit& out);

/**
 * @brief Apply a pick hit to selection.
 * @details Selects the mesh entity (`CSelection`). Sets or toggles `CFaceSelection`
 * for the hit face (`toggle` when Ctrl-style multi-select).
 */
void applyFacePick(rigkit::MEcs& ecs, const PickHit& hit, bool toggleFace);

} // namespace meshEdit
} // namespace rig
