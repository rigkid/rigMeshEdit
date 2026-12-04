#pragma once

#include "ImGuiPanel.h"
#include "Mui.h"
#include "app.h"

/**
 * @brief Blender-style left tool strip - modes, transform tools, Face topo ops.
 */
class ToolShelfWindow : public rigkit::ImGuiPanel {
  public:
	ToolShelfWindow();

	void setEditModePtr(MeshEditMode* mode) { m_editMode = mode; }

	/** @brief Spawn a mesh primitive (cube/plane/triangle/pyramid/octahedron). */
	void addPrimitive(const char* kind);

  protected:
	void renderContents() override;

  private:
	bool toolButton(const char* id, const char* label, bool active);
	void setGizmoOp(rigkit::Mui::GizmoOp op);
	void runFaceOp(const char* name);

	MeshEditMode* m_editMode = nullptr;
	float m_extrudeDistance = 0.25f;
	float m_insetAmount = 0.25f;
	int m_addSerial = 0;
};
