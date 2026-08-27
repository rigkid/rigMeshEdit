#pragma once
#include <entt/entt.hpp>
#include <memory>
#include <string>

#include "core/U_core.h"
#include "packs/rigProject/src/rigProject.h"

enum class MeshEditMode { Object = 0, Vertex = 1, Face = 2 };

class LowPolyApp : public rigkit::IApp {
  public:
	LowPolyApp() {
		window().width = 1280;
		window().height = 800;
		window().title = "Low Poly Editor";
		settings().appName = "lowpoly";
	}
	void setup() override;
	void update(float dt) override;
	void draw() override {}

  private:
	void handleViewportPick();
	void handleViewportNav();
	bool centralBedRect(float& outX, float& outY, float& outW, float& outH) const;
	void resolveCamera();
	void seedOrbitGraph();
	void syncEditorChrome();

	std::shared_ptr<rigkit::rigProject> m_document;
	std::string m_docPath;
	entt::entity m_camera = entt::null;
	entt::entity m_model = entt::null;
	entt::entity m_graph = entt::null;
	entt::entity m_light = entt::null;
	/// Auto-orbit camera (Space toggles). Off by default - MMB nav is primary.
	bool m_orbit = false;
	/// Object / Vertex / Face (Tab cycles).
	MeshEditMode m_editMode = MeshEditMode::Object;
	/// True while MMB nav is active (pauses auto-orbit).
	bool m_navDragging = false;
	double m_navLastX = 0.0;
	double m_navLastY = 0.0;
	/// Mirrored from camera `COrbitDrive::speed` for the Classic .txt panel readout.
	float m_orbitSpeed = 0.35f;
};
