#pragma once

#include "core/pack/IPack.h"
namespace rigkit {

/**
 * @brief Code pack - ImGuizmo edit of selected `CTransform` (via rigImGui).
 * @details Registers Mesh Edit + Texture Paint, and a host gizmo drawer on the
 * central GL bed. Low-level API: `rig::meshEdit::drawSelected`.
 */
class rigMeshEdit : public IPack {
  public:
	rigMeshEdit();
	bool init() override;
	void setup() override;
};

} // namespace rigkit
