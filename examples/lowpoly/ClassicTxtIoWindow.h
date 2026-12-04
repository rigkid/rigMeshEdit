#pragma once

#include <imgui.h>
#include <entt/entt.hpp>
#include <imfilebrowser.h>
#include <string>
#include <vector>
#include "ImGuiPanel.h"

/**
 * @brief Author panel - classic project `.txt` open/save (example chrome, not a pack).
 */
class ClassicTxtIoWindow : public rigkit::ImGuiPanel {
  public:
	ClassicTxtIoWindow();

	void setOrbitSpeedPtr(float* speed) { m_orbitSpeed = speed; }

  protected:
	void renderContents() override;

  private:
	void importTxt(const std::string& path);
	void exportTxt(const std::string& path);
	void destroyImported();

	ImGui::FileBrowser m_open{ImGuiFileBrowserFlags_CloseOnEsc};
	ImGui::FileBrowser m_save{ImGuiFileBrowserFlags_EnterNewFilename |
							  ImGuiFileBrowserFlags_CreateNewDir |
							  ImGuiFileBrowserFlags_CloseOnEsc};
	std::vector<entt::entity> m_imported;
	float* m_orbitSpeed = nullptr;
};
