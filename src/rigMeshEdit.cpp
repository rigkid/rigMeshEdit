#include "rigMeshEdit.h"

#include "MeshEditWindow.h"
#include "TexturePaintWindow.h"
#include "MWindow.h"
#include "core/IMui.h"
#include "core/RigKitEngine.h"
#include "core/pack/PackRegistry.h"
#include <spdlog/spdlog.h>

namespace rigkit {

rigMeshEdit::rigMeshEdit() : IPack("rigMeshEdit") {
	setDescription("Mesh edit: ImGuizmo, face pick, texture paint, OBJ IO");
	addDependency("rigComponent");
	addDependency("rigSystems");
	addDependency("rigImGui");
	addDependency("rigObj");
	addDependency("rigProject");
}

bool rigMeshEdit::init() {
	spdlog::info("[rigMeshEdit] init");
	return true;
}

void rigMeshEdit::setup() {
	auto* engine = getEngine();
	if (!engine) {
		return;
	}
	auto* ui = engine->getUiManager();
	if (!ui) {
		spdlog::warn("[rigMeshEdit] no IMui — skip edit windows (need rigImGui)");
		return;
	}
	auto* wm = ui->getWindowManager();
	if (!wm) {
		return;
	}
	wm->createWindow<MeshEditWindow>();
	wm->showWindow("Mesh Edit");
	wm->createWindow<TexturePaintWindow>();
	wm->showWindow("Texture Paint");
	spdlog::info("[rigMeshEdit] Mesh Edit + Texture Paint windows registered");
}

} // namespace rigkit

namespace {
struct rigMeshEditRegistrar {
	rigMeshEditRegistrar() {
		rigkit::PackRegistry::instance().addFactory("rigMeshEdit", []() {
			return std::shared_ptr<rigkit::IPack>(std::make_shared<rigkit::rigMeshEdit>());
		});
	}
};
static rigMeshEditRegistrar rigMeshEdit_auto_reg;
} // namespace
