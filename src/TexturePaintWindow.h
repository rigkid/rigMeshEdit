#pragma once

#include <cstdint>
#include <vector>

#include "ecs/MEcs.h"
#include "rendering/U_gladGlfw.h"
#include "CIndexedAtlas.h"
#include "CPalette.h"
#include "ImGuiPanel.h"

namespace rigkit {

/**
 * @brief Palette brush + indexed atlas UV sheet + face paint tools.
 */
class TexturePaintWindow : public ImGuiPanel {
  public:
	TexturePaintWindow();
	~TexturePaintWindow() override;

	int brushIndex() const { return m_brush; }
	bool viewportPickEnabled() const { return m_viewportPick; }
	bool paintOnPick() const { return m_paintOnPick; }

  protected:
	void renderContents() override;

  private:
	void ensurePreviewTexture(const ecs::CIndexedAtlas& atlas, const ecs::CPalette& palette);
	void destroyPreviewTexture();
	void assignUvsToSelectedFaces(MEcs& registry, entt::entity meshEntity);
	void paintSelectedFaces(MEcs& registry, entt::entity meshEntity);
	void extrudeSelectedFaces(MEcs& registry, entt::entity meshEntity);
	void insetSelectedFaces(MEcs& registry, entt::entity meshEntity);
	void deleteSelectedFaces(MEcs& registry, entt::entity meshEntity);
	void subdivideSelectedFaces(MEcs& registry, entt::entity meshEntity);

	int m_brush = 8;
	int m_brushRadius = 1;
	float m_extrudeDistance = 0.25f;
	float m_insetAmount = 0.25f;
	bool m_extrudeSeparate = false; // false = welded region (default)
	bool m_showUvOverlay = true;
	bool m_viewportPick = true;
	bool m_paintOnPick = false;
	GLuint m_previewTex = 0;
	int m_previewW = 0;
	int m_previewH = 0;
	std::vector<uint8_t> m_previewRgba;
};

} // namespace rigkit
