#pragma once

#include "ecs/MEcs.h"
namespace rig {
namespace meshEdit {

enum class Operation { Translate, Rotate, Scale };

struct GizmoState {
	Operation operation = Operation::Translate;
	bool localSpace = false;
};

/**
 * @brief Pack-owned gizmo flags (local space). Operation follows `IMui::gizmoOp`.
 */
GizmoState& defaultGizmoState();

/**
 * @brief Draw ImGuizmo for the first `CSelection` entity.
 * @details With `CVertexSelection` or `CFaceSelection`, manipulates mesh verts
 * and sits on their centroid. Object mode writes `CTransform` and sits on the
 * mesh AABB (authored origin may be at the ground). `x,y,w,h` is ImGui screen
 * space for the GL bed - not the full OS window.
 */
bool drawSelected(rigkit::MEcs& ecs, float x, float y, float w, float h, GizmoState& state);

/** @brief Full-window convenience (`x,y` = 0). */
inline bool drawSelected(rigkit::MEcs& ecs, int viewportW, int viewportH, GizmoState& state) {
	return drawSelected(ecs, 0.f, 0.f, static_cast<float>(viewportW),
						static_cast<float>(viewportH), state);
}

/** @brief True while the user is dragging the gizmo (pause camera orbit, etc.). */
bool isUsing();

/** @brief True when the pointer is over the gizmo or a drag is active. */
bool isOverOrUsing();

} // namespace meshEdit
} // namespace rig

