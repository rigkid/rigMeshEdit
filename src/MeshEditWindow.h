#pragma once

#include "IWindow.h"
#include "MeshGizmo.h"
#include "ecs/MEcs.h"

#include <imgui.h>
#include <imfilebrowser.h>

namespace rigkit {

/**
 * @brief Author window — meshes, OBJ + .rig scene IO, ImGuizmo overlay.
 */
class MeshEditWindow : public IWindow {
  public:
	MeshEditWindow();

  protected:
	void renderContents() override;

  private:
	void clearSelection(MEcs& ecs);
	void selectOnly(MEcs& ecs, entt::entity entity);
	void ensureDocument(MEcs& ecs, const std::string& pathHint);

	rig::meshEdit::GizmoState m_state;
	ImGui::FileBrowser m_openDialog{ImGuiFileBrowserFlags_CloseOnEsc};
	ImGui::FileBrowser m_saveDialog{ImGuiFileBrowserFlags_EnterNewFilename |
									ImGuiFileBrowserFlags_CreateNewDir |
									ImGuiFileBrowserFlags_CloseOnEsc};
	ImGui::FileBrowser m_openRigDialog{ImGuiFileBrowserFlags_CloseOnEsc};
	ImGui::FileBrowser m_saveRigDialog{ImGuiFileBrowserFlags_EnterNewFilename |
									   ImGuiFileBrowserFlags_CreateNewDir |
									   ImGuiFileBrowserFlags_CloseOnEsc};
};

} // namespace rigkit
