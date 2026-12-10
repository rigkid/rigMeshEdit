#include "app.h"

#include <imgui.h>
#include <imgui_internal.h>
#include <spdlog/spdlog.h>

#include "core/RigKitEngine.h"
#include "core/pack/MPack.h"
#include "packs/rig3D/src/rig3D.h"
#include "packs/rigComponent/src/CLight.h"
#include "packs/rigComponent/src/CSelection.h"
#include "packs/rigComponent/src/CTransform.h"
#include "packs/rigComponent/src/rig.h"
#include "packs/rigComponent/src/rigComponent.h"
#include "packs/rigImGui/src/Mui.h"
#include "packs/rigImGui/src/rigImGui.h"
#include "packs/rigMeshEdit/src/rigMeshEdit.h"
#include "packs/rigObj/src/rigObj.h"
#include "packs/rigRender3D/src/rigRender3D.h"
#include "packs/rigSystems/src/rigSystems.h"

void GizmoApp::setup() {
	spdlog::info("gizmo - Mesh Edit (gizmo + OBJ open/save)");
	m_engine->setClearColor(0.10f, 0.11f, 0.14f, 1.0f);

	auto* packs = m_engine->getPackManager();
	if (!packs) {
		return;
	}
	packs->registerPack(std::make_shared<rigkit::rigComponent>());
	packs->registerPack(std::make_shared<rigkit::rigSystems>());
	packs->registerPack(std::make_shared<rigkit::rig3D>());
	packs->registerPack(std::make_shared<rigkit::rigRender3D>());
	packs->registerPack(std::make_shared<rigkit::rigObj>());
	packs->registerPack(std::make_shared<rigkit::rigImGui>());
	packs->registerPack(std::make_shared<rigkit::rigMeshEdit>());
	packs->initAll();
	packs->setupAll();

	if (auto* mui = dynamic_cast<rigkit::Mui*>(m_engine->getUiManager())) {
		mui->setDockPassthroughCentral(true);
		mui->setGizmoOp(rigkit::Mui::GizmoOp::Translate);
		if (auto* wm = mui->getWindowManager()) {
			wm->hideWindow("Texture Paint");
		}
		mui->setDockLayoutBuilder([mui](ImGuiID dockspaceId) {
			ImGuiDockNode* node = ImGui::DockBuilderGetNode(dockspaceId);
			if (!node || node->IsSplitNode()) {
				mui->setDockLayoutBuilder(nullptr);
				return;
			}
			const ImGuiViewport* vp = ImGui::GetMainViewport();
			ImGui::DockBuilderRemoveNode(dockspaceId);
			ImGui::DockBuilderAddNode(dockspaceId, ImGuiDockNodeFlags_DockSpace);
			ImGui::DockBuilderSetNodeSize(dockspaceId, vp->WorkSize);
			ImGuiID right = 0, center = 0;
			ImGui::DockBuilderSplitNode(dockspaceId, ImGuiDir_Right, 0.34f, &right, &center);
			ImGui::DockBuilderDockWindow("Mesh Edit", right);
			ImGui::DockBuilderFinish(dockspaceId);
			mui->setDockLayoutBuilder(nullptr);
		});
	}

	auto* ecs = m_engine->getECSManager();
	if (!ecs) {
		return;
	}

	auto cam = rig::makeCamera(*ecs, {2.2f, 1.6f, 3.2f}, true, "gizmo-camera");
	auto& camXf = ecs->getComponent<rigkit::ecs::CTransform>(cam);
	camXf.setEulerRadians({-0.4f, 0.6f, 0.0f});

	auto light = rig::makeLight(*ecs, {0.f, 0.f, 0.f}, rigkit::ecs::CLight::Type::Directional,
								"gizmo-light");
	auto& lightXf = ecs->getComponent<rigkit::ecs::CTransform>(light);
	lightXf.setEulerRadians({-0.9f, 0.35f, 0.f});
	auto& lightData = ecs->getComponent<rigkit::ecs::CLight>(light);
	lightData.banded = true;
	lightData.bands = 3;
	lightData.ambient = 0.38f;

	rig::makePalette(*ecs, rigkit::ecs::CPalette::default16(), "gizmo-palette");

	auto box = rig::makeMeshBox(*ecs, 1.0f, rig::fill(0.95f, 0.55f, 0.25f), "gizmo-box");
	rigkit::ecs::CSelection sel;
	sel.isSelected = true;
	ecs->addComponent<rigkit::ecs::CSelection>(box, sel);
}
