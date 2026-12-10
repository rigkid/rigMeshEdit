#include "rigMeshEdit.h"

#include "core/IMui.h"
#include "core/RigKitEngine.h"
#include "core/pack/PackRegistry.h"
#include "ecs/MEcs.h"
#include "MeshEditSerializers.h"

#if defined(RIGKIT_HAS_RIGIMGUI)
#include "MWindow.h"
#include "MeshEditWindow.h"
#include "MeshGizmo.h"
#include "Mui.h"
#include "TexturePaintWindow.h"
#endif

#include <spdlog/spdlog.h>

namespace rigkit {

rigMeshEdit::rigMeshEdit() : IPack("rigMeshEdit") {}

bool rigMeshEdit::init() {
	spdlog::info("[rigMeshEdit] init");
	return true;
}

void rigMeshEdit::setup() {
	auto* engine = getEngine();
	if (!engine) {
		return;
	}
	if (auto* ecsManager = engine->getECSManager()) {
		rig::meshEdit::registerMeshEditSerializers(ecsManager->serializers());
	}
#if defined(RIGKIT_HAS_RIGIMGUI)
	auto* ui = engine->getUiManager();
	if (!ui) {
		spdlog::warn("[rigMeshEdit] no IMui - skip edit windows (need rigImGui)");
		return;
	}
	auto* mui = dynamic_cast<Mui*>(ui);
	auto* wm = mui ? mui->getWindowManager() : nullptr;
	if (!wm) {
		return;
	}
	wm->createWindow<MeshEditWindow>();
	wm->showWindow("Mesh Edit");
	wm->createWindow<TexturePaintWindow>();
	wm->showWindow("Texture Paint");

	if (mui) {
		mui->setGizmoOp(Mui::GizmoOp::Translate);
		mui->setGizmoDrawer([engine](float x, float y, float w, float h, Mui::GizmoOp op) {
			if (!engine || !engine->getECSManager() || op == Mui::GizmoOp::Select) {
				return;
			}
			auto& state = rig::meshEdit::defaultGizmoState();
			switch (op) {
			case Mui::GizmoOp::Rotate:
				state.operation = rig::meshEdit::Operation::Rotate;
				break;
			case Mui::GizmoOp::Scale:
				state.operation = rig::meshEdit::Operation::Scale;
				break;
			case Mui::GizmoOp::Translate:
			default:
				state.operation = rig::meshEdit::Operation::Translate;
				break;
			}
			rig::meshEdit::drawSelected(*engine->getECSManager(), x, y, w, h, state);
		});
	}

	spdlog::info("[rigMeshEdit] Mesh Edit + Texture Paint windows registered");
#endif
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
