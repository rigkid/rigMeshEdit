#pragma once
#include "core/U_core.h"

class GizmoApp : public rigkit::IApp {
  public:
	GizmoApp() {
		window().width = 800;
		window().height = 600;
		window().title = "rigMeshEdit — gizmo";
	}
	void setup() override;
	void update(float) override {}
	void draw() override {}
};
