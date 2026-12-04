#include "TexturePaintWindow.h"

#include "core/RigKitEngine.h"
#include "CFaceSelection.h"
#include "CIndexedAtlas.h"
#include "CMesh.h"
#include "CPalette.h"
#include "CSelection.h"
#include "MeshFaces.h"
#include "MeshTopo.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <spdlog/spdlog.h>

namespace rigkit {
namespace {

const ecs::CPalette* firstPalette(MEcs& ecs) {
	auto view = ecs.view<ecs::CPalette>();
	for (auto e : view) {
		return &view.get<ecs::CPalette>(e);
	}
	return nullptr;
}

ecs::CIndexedAtlas* firstAtlas(MEcs& ecs) {
	auto view = ecs.view<ecs::CIndexedAtlas>();
	for (auto e : view) {
		return &view.get<ecs::CIndexedAtlas>(e);
	}
	return nullptr;
}

entt::entity firstSelectedMesh(MEcs& ecs) {
	auto view = ecs.view<ecs::CSelection, ecs::CMesh>();
	for (auto e : view) {
		const auto& s = view.get<ecs::CSelection>(e);
		if (s.isSelected || s.isMultiSelected) {
			return e;
		}
	}
	return entt::null;
}

} // namespace

TexturePaintWindow::TexturePaintWindow() : ImGuiPanel("Texture Paint") {
	setCategory("Edit");
}

TexturePaintWindow::~TexturePaintWindow() {
	destroyPreviewTexture();
}

void TexturePaintWindow::destroyPreviewTexture() {
	if (m_previewTex != 0) {
		glDeleteTextures(1, &m_previewTex);
		m_previewTex = 0;
	}
	m_previewW = 0;
	m_previewH = 0;
}

void TexturePaintWindow::ensurePreviewTexture(const ecs::CIndexedAtlas& atlas,
											  const ecs::CPalette& palette) {
	const int w = atlas.width;
	const int h = atlas.height;
	if (w <= 0 || h <= 0 || atlas.indices.size() < static_cast<size_t>(w * h)) {
		return;
	}
	m_previewRgba.resize(static_cast<size_t>(w * h * 4));
	for (int y = 0; y < h; ++y) {
		for (int x = 0; x < w; ++x) {
			const uint8_t idx = atlas.indices[static_cast<size_t>(y * w + x)];
			const glm::vec4 c = palette.color(static_cast<int>(idx));
			const size_t o = static_cast<size_t>((y * w + x) * 4);
			m_previewRgba[o + 0] = static_cast<uint8_t>(std::clamp(c.r, 0.f, 1.f) * 255.f);
			m_previewRgba[o + 1] = static_cast<uint8_t>(std::clamp(c.g, 0.f, 1.f) * 255.f);
			m_previewRgba[o + 2] = static_cast<uint8_t>(std::clamp(c.b, 0.f, 1.f) * 255.f);
			m_previewRgba[o + 3] = 255;
		}
	}
	if (m_previewTex == 0 || m_previewW != w || m_previewH != h) {
		destroyPreviewTexture();
		glGenTextures(1, &m_previewTex);
		m_previewW = w;
		m_previewH = h;
		glBindTexture(GL_TEXTURE_2D, m_previewTex);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE,
					 m_previewRgba.data());
	} else {
		glBindTexture(GL_TEXTURE_2D, m_previewTex);
		glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE,
						m_previewRgba.data());
	}
	glBindTexture(GL_TEXTURE_2D, 0);
}

void TexturePaintWindow::paintSelectedFaces(MEcs& registry, entt::entity meshEntity) {
	if (!registry.hasComponent<ecs::CMesh>(meshEntity)) {
		return;
	}
	auto& mesh = registry.getComponent<ecs::CMesh>(meshEntity);
	const uint32_t n = ecs::meshFaceCount(mesh);
	if (n == 0) {
		return;
	}
	if (mesh.facePalette.size() < n) {
		mesh.facePalette.resize(n, 0);
	}
	ecs::CFaceSelection* faces = nullptr;
	if (registry.hasComponent<ecs::CFaceSelection>(meshEntity)) {
		faces = &registry.getComponent<ecs::CFaceSelection>(meshEntity);
	}
	if (!faces || faces->faces.empty()) {
		spdlog::warn("[Texture Paint] no faces selected");
		return;
	}
	const uint8_t brush = static_cast<uint8_t>(m_brush & 15);
	for (uint32_t f : faces->faces) {
		if (f < n) {
			mesh.facePalette[f] = brush;
		}
	}

	// Present prefers atlas+UVs over facePalette - stamp the atlas so paint is visible.
	auto* atlas = firstAtlas(registry);
	if (!atlas || mesh.texcoords.size() != mesh.positions.size()) {
		return;
	}
	auto faceUvBounds = [&](uint32_t face, float& uMin, float& uMax, float& vMin, float& vMax) {
		uint32_t begin = 0, count = 0;
		if (!ecs::meshFaceRange(mesh, face, begin, count)) {
			return false;
		}
		uMin = 1.f;
		uMax = 0.f;
		vMin = 1.f;
		vMax = 0.f;
		bool any = false;
		for (uint32_t c = 0; c < count; ++c) {
			const uint32_t vi = ecs::meshFaceCorner(mesh, face, c);
			if (vi >= mesh.texcoords.size()) {
				continue;
			}
			const glm::vec2 uv = mesh.texcoords[vi];
			uMin = std::min(uMin, uv.x);
			uMax = std::max(uMax, uv.x);
			vMin = std::min(vMin, uv.y);
			vMax = std::max(vMax, uv.y);
			any = true;
		}
		return any;
	};
	for (uint32_t f : faces->faces) {
		if (f >= n) {
			continue;
		}
		float uMin = 0.f, uMax = 0.f, vMin = 0.f, vMax = 0.f;
		if (!faceUvBounds(f, uMin, uMax, vMin, vMax)) {
			continue;
		}
		const int x0 = std::clamp(static_cast<int>(uMin * static_cast<float>(atlas->width)), 0,
								  atlas->width - 1);
		const int x1 = std::clamp(static_cast<int>(uMax * static_cast<float>(atlas->width)), 0,
								  atlas->width - 1);
		const int y0 = std::clamp(static_cast<int>(vMin * static_cast<float>(atlas->height)), 0,
								  atlas->height - 1);
		const int y1 = std::clamp(static_cast<int>(vMax * static_cast<float>(atlas->height)), 0,
								  atlas->height - 1);
		for (int y = y0; y <= y1; ++y) {
			for (int x = x0; x <= x1; ++x) {
				atlas->stamp(x, y, brush, 0);
			}
		}
	}
}

void TexturePaintWindow::assignUvsToSelectedFaces(MEcs& registry, entt::entity meshEntity) {
	auto* atlas = firstAtlas(registry);
	if (!atlas || !registry.hasComponent<ecs::CMesh>(meshEntity)) {
		return;
	}
	auto& mesh = registry.getComponent<ecs::CMesh>(meshEntity);
	const uint32_t n = ecs::meshFaceCount(mesh);
	if (n == 0) {
		return;
	}
	if (mesh.texcoords.size() != mesh.positions.size()) {
		mesh.texcoords.assign(mesh.positions.size(), glm::vec2{0.f, 0.f});
	}
	ecs::CFaceSelection* faces = nullptr;
	if (registry.hasComponent<ecs::CFaceSelection>(meshEntity)) {
		faces = &registry.getComponent<ecs::CFaceSelection>(meshEntity);
	}
	if (!faces || faces->faces.empty()) {
		spdlog::warn("[Texture Paint] no faces selected for UV assign");
		return;
	}

	const int tile = 16;
	const int tilesPerRow = std::max(1, atlas->width / tile);
	int nextTile = 0;
	auto setFaceUv = [&](uint32_t face, int tileIndex) {
		const int tx = tileIndex % tilesPerRow;
		const int ty = tileIndex / tilesPerRow;
		const float u0 = static_cast<float>(tx * tile) / static_cast<float>(atlas->width);
		const float v0 = static_cast<float>(ty * tile) / static_cast<float>(atlas->height);
		const float u1 = static_cast<float>((tx + 1) * tile) / static_cast<float>(atlas->width);
		const float v1 = static_cast<float>((ty + 1) * tile) / static_cast<float>(atlas->height);
		uint32_t begin = 0, count = 0;
		if (!ecs::meshFaceRange(mesh, face, begin, count)) {
			return;
		}
		const glm::vec2 corners[4] = {{u0, v0}, {u1, v0}, {u1, v1}, {u0, v1}};
		for (uint32_t c = 0; c < count; ++c) {
			const uint32_t vi = ecs::meshFaceCorner(mesh, face, c);
			if (vi >= mesh.texcoords.size()) {
				continue;
			}
			if (count == 4) {
				mesh.texcoords[vi] = corners[c];
			} else {
				const float ang = (static_cast<float>(c) / static_cast<float>(count)) * 6.2831853f;
				const float uu = 0.5f + 0.5f * std::cos(ang);
				const float vv = 0.5f + 0.5f * std::sin(ang);
				mesh.texcoords[vi] = {u0 + (u1 - u0) * uu, v0 + (v1 - v0) * vv};
			}
		}

		const uint8_t fill = (face < mesh.facePalette.size()) ? mesh.facePalette[face]
															  : static_cast<uint8_t>(m_brush);
		for (int y = 0; y < tile; ++y) {
			for (int x = 0; x < tile; ++x) {
				atlas->stamp(tx * tile + x, ty * tile + y, fill, 0);
			}
		}
	};

	for (uint32_t f : faces->faces) {
		if (f < n) {
			setFaceUv(f, nextTile++);
		}
	}
	spdlog::info("[Texture Paint] assigned UVs to {} face(s)", faces->faces.size());
}

void TexturePaintWindow::extrudeSelectedFaces(MEcs& registry, entt::entity meshEntity) {
	if (!registry.hasComponent<ecs::CMesh>(meshEntity) ||
		!registry.hasComponent<ecs::CFaceSelection>(meshEntity)) {
		return;
	}
	auto& mesh = registry.getComponent<ecs::CMesh>(meshEntity);
	auto& faceSel = registry.getComponent<ecs::CFaceSelection>(meshEntity);
	if (faceSel.faces.empty()) {
		spdlog::warn("[Texture Paint] extrude: no faces selected");
		return;
	}
	const auto r = m_extrudeSeparate
					   ? rig::meshEdit::extrudeFacesSeparate(mesh, faceSel.faces, m_extrudeDistance)
					   : rig::meshEdit::extrudeFaces(mesh, faceSel.faces, m_extrudeDistance);
	if (!r.ok) {
		spdlog::error("[Texture Paint] extrude: {}", r.error);
		return;
	}
	faceSel.faces = r.newFaces;
	spdlog::info("[Texture Paint] extruded {} face(s) ({})", r.newFaces.size(),
				 m_extrudeSeparate ? "separate" : "welded");
}

void TexturePaintWindow::insetSelectedFaces(MEcs& registry, entt::entity meshEntity) {
	if (!registry.hasComponent<ecs::CMesh>(meshEntity) ||
		!registry.hasComponent<ecs::CFaceSelection>(meshEntity)) {
		return;
	}
	auto& mesh = registry.getComponent<ecs::CMesh>(meshEntity);
	auto& faceSel = registry.getComponent<ecs::CFaceSelection>(meshEntity);
	if (faceSel.faces.empty()) {
		spdlog::warn("[Texture Paint] inset: no faces selected");
		return;
	}
	const auto r = rig::meshEdit::insetFaces(mesh, faceSel.faces, m_insetAmount);
	if (!r.ok) {
		spdlog::error("[Texture Paint] inset: {}", r.error);
		return;
	}
	faceSel.faces = r.newFaces;
	spdlog::info("[Texture Paint] inset {} face(s)", r.newFaces.size());
}

void TexturePaintWindow::deleteSelectedFaces(MEcs& registry, entt::entity meshEntity) {
	if (!registry.hasComponent<ecs::CMesh>(meshEntity) ||
		!registry.hasComponent<ecs::CFaceSelection>(meshEntity)) {
		return;
	}
	auto& mesh = registry.getComponent<ecs::CMesh>(meshEntity);
	auto& faceSel = registry.getComponent<ecs::CFaceSelection>(meshEntity);
	if (faceSel.faces.empty()) {
		spdlog::warn("[Texture Paint] delete: no faces selected");
		return;
	}
	const auto r = rig::meshEdit::deleteFaces(mesh, faceSel.faces);
	if (!r.ok) {
		spdlog::error("[Texture Paint] delete: {}", r.error);
		return;
	}
	faceSel.clear();
	spdlog::info("[Texture Paint] deleted faces (compacted verts)");
}

void TexturePaintWindow::subdivideSelectedFaces(MEcs& registry, entt::entity meshEntity) {
	if (!registry.hasComponent<ecs::CMesh>(meshEntity) ||
		!registry.hasComponent<ecs::CFaceSelection>(meshEntity)) {
		return;
	}
	auto& mesh = registry.getComponent<ecs::CMesh>(meshEntity);
	auto& faceSel = registry.getComponent<ecs::CFaceSelection>(meshEntity);
	if (faceSel.faces.empty()) {
		spdlog::warn("[Texture Paint] subdivide: no faces selected");
		return;
	}
	const auto r = rig::meshEdit::subdivideFaces(mesh, faceSel.faces);
	if (!r.ok) {
		spdlog::error("[Texture Paint] subdivide: {}", r.error);
		return;
	}
	faceSel.faces = r.newFaces;
	spdlog::info("[Texture Paint] subdivided to {} face(s)", r.newFaces.size());
}

void TexturePaintWindow::renderContents() {
	auto* engine = getEngine();
	if (!engine) {
		return;
	}
	auto* ecs = engine->getECSManager();
	if (!ecs) {
		return;
	}
	const auto* palette = firstPalette(*ecs);
	auto* atlas = firstAtlas(*ecs);
	if (!palette || !atlas) {
		ImGui::TextDisabled("Need scene CPalette + CIndexedAtlas.");
		return;
	}

	ImGui::TextUnformatted("Palette");
	for (int i = 0; i < ecs::CPalette::kCount; ++i) {
		if (i > 0) {
			ImGui::SameLine();
		}
		const glm::vec4 c = palette->color(i);
		ImGui::PushID(i);
		if (ImGui::ColorButton("##sw", ImVec4(c.r, c.g, c.b, c.a),
							   ImGuiColorEditFlags_NoTooltip | ImGuiColorEditFlags_NoAlpha,
							   ImVec2(22, 22))) {
			m_brush = i;
		}
		if (m_brush == i) {
			ImGui::GetWindowDrawList()->AddRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(),
												IM_COL32(255, 255, 255, 255));
		}
		ImGui::PopID();
	}
	ImGui::SliderInt("Brush index", &m_brush, 0, 15);
	ImGui::SliderInt("Brush radius", &m_brushRadius, 0, 8);
	ImGui::Checkbox("UV overlay", &m_showUvOverlay);
	ImGui::Checkbox("Pick in 3D view", &m_viewportPick);
	ImGui::SameLine();
	ImGui::Checkbox("Face mode (paint on click)", &m_paintOnPick);
	ImGui::TextDisabled("Click = object. Ctrl+click = faces. Face mode also paints.");

	ImGui::Separator();
	ImGui::TextUnformatted("Atlas");
	ensurePreviewTexture(*atlas, *palette);
	const float scale = 2.0f;
	const ImVec2 size{static_cast<float>(atlas->width) * scale,
					  static_cast<float>(atlas->height) * scale};
	const ImVec2 canvasMin = ImGui::GetCursorScreenPos();
	if (m_previewTex != 0) {
		ImGui::Image(static_cast<ImTextureID>(static_cast<intptr_t>(m_previewTex)), size,
					 ImVec2(0, 1), ImVec2(1, 0));
	} else {
		ImGui::Dummy(size);
	}
	if (ImGui::IsItemHovered() && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
		const ImVec2 mouse = ImGui::GetIO().MousePos;
		const int x = static_cast<int>((mouse.x - canvasMin.x) / scale);
		const int yFromTop = static_cast<int>((mouse.y - canvasMin.y) / scale);
		const int y = atlas->height - 1 - yFromTop;
		atlas->stamp(x, y, static_cast<uint8_t>(m_brush & 15), m_brushRadius);
	}

	if (m_showUvOverlay) {
		const entt::entity sel = firstSelectedMesh(*ecs);
		if (sel != entt::null) {
			const auto& mesh = ecs->getComponent<ecs::CMesh>(sel);
			if (mesh.texcoords.size() == mesh.positions.size() && !mesh.indices.empty()) {
				auto* dl = ImGui::GetWindowDrawList();
				const ImU32 col = IM_COL32(255, 255, 255, 160);
				for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
					auto toScreen = [&](uint32_t vi) {
						const glm::vec2 uv = mesh.texcoords[vi];
						return ImVec2(canvasMin.x + uv.x * size.x,
									  canvasMin.y + (1.f - uv.y) * size.y);
					};
					const uint32_t i0 = mesh.indices[i];
					const uint32_t i1 = mesh.indices[i + 1];
					const uint32_t i2 = mesh.indices[i + 2];
					if (i0 < mesh.texcoords.size() && i1 < mesh.texcoords.size() &&
						i2 < mesh.texcoords.size()) {
						dl->AddTriangle(toScreen(i0), toScreen(i1), toScreen(i2), col, 1.0f);
					}
				}
			}
		}
	}

	ImGui::Separator();
	ImGui::TextUnformatted("Faces");
	const entt::entity meshEntity = firstSelectedMesh(*ecs);
	if (meshEntity == entt::null) {
		ImGui::TextDisabled("Select a mesh in Mesh Edit.");
		return;
	}
	auto& mesh = ecs->getComponent<ecs::CMesh>(meshEntity);
	const uint32_t nFaces = ecs::meshFaceCount(mesh);
	if (!ecs->hasComponent<ecs::CFaceSelection>(meshEntity)) {
		ecs->addComponent<ecs::CFaceSelection>(meshEntity, ecs::CFaceSelection{});
	}
	auto& faceSel = ecs->getComponent<ecs::CFaceSelection>(meshEntity);

	if (ImGui::Button("Paint selected faces")) {
		paintSelectedFaces(*ecs, meshEntity);
	}
	ImGui::SameLine();
	if (ImGui::Button("Assign UVs + fill tiles")) {
		assignUvsToSelectedFaces(*ecs, meshEntity);
	}
	ImGui::SameLine();
	if (ImGui::Button("Clear face sel")) {
		faceSel.clear();
	}

	ImGui::SliderFloat("Extrude", &m_extrudeDistance, 0.01f, 2.0f, "%.2f");
	ImGui::Checkbox("Extrude separate (no weld)", &m_extrudeSeparate);
	if (ImGui::Button("Extrude faces")) {
		extrudeSelectedFaces(*ecs, meshEntity);
	}
	ImGui::SameLine();
	if (ImGui::Button("Delete faces")) {
		deleteSelectedFaces(*ecs, meshEntity);
	}
	ImGui::SameLine();
	if (ImGui::Button("Subdivide")) {
		subdivideSelectedFaces(*ecs, meshEntity);
	}
	ImGui::SliderFloat("Inset", &m_insetAmount, 0.01f, 0.9f, "%.2f");
	if (ImGui::Button("Inset faces")) {
		insetSelectedFaces(*ecs, meshEntity);
	}

	if (ImGui::BeginChild("face_list", ImVec2(0.f, 140.f), true)) {
		for (uint32_t f = 0; f < nFaces; ++f) {
			const bool selected = faceSel.contains(f);
			char label[64];
			const int pal =
				(f < mesh.facePalette.size()) ? static_cast<int>(mesh.facePalette[f]) : -1;
			std::snprintf(label, sizeof(label), "Face %u (pal %d)", f, pal);
			if (ImGui::Selectable(label, selected)) {
				if (ImGui::GetIO().KeyCtrl) {
					faceSel.toggle(f);
				} else {
					faceSel.faces.clear();
					faceSel.faces.push_back(f);
				}
			}
		}
	}
	ImGui::EndChild();
	ImGui::TextDisabled("Click viewport to pick faces (Ctrl = toggle).");
}

} // namespace rigkit
