#include "MeshEditSerializers.h"

#include "ecs/AddSerializer.h"
#include "CEdgeSelection.h"
#include "CFaceSelection.h"
#include "CIndexedAtlas.h"
#include "MeshEdge.h"

#include <cstdint>
#include <vector>

namespace rig {
namespace meshEdit {
namespace {

using rigkit::project::ordered_json;

void writeMeshEdges(ordered_json& j, const std::vector<rigkit::ecs::MeshEdge>& edges) {
	if (edges.empty()) {
		return;
	}
	j["edges"] = ordered_json::array();
	for (const auto& e : edges) {
		const rigkit::ecs::MeshEdge n = rigkit::ecs::meshEdge(e.a, e.b);
		j["edges"].push_back(ordered_json{{"a", n.a}, {"b", n.b}});
	}
}

void readMeshEdges(const ordered_json& j, std::vector<rigkit::ecs::MeshEdge>& edges) {
	edges.clear();
	if (!j.contains("edges") || !j["edges"].is_array()) {
		return;
	}
	for (const auto& item : j["edges"]) {
		if (!item.is_object()) {
			continue;
		}
		edges.push_back(rigkit::ecs::meshEdge(item.value("a", 0u), item.value("b", 0u)));
	}
}

bool serializeIndexedAtlas(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<rigkit::ecs::CIndexedAtlas>(e)) {
		return false;
	}
	const auto& a = reg.get<rigkit::ecs::CIndexedAtlas>(e);
	j["width"] = a.width;
	j["height"] = a.height;
	j["indices"] = a.indices;
	return true;
}

bool deserializeIndexedAtlas(entt::registry& reg, entt::entity e, const ordered_json& j) {
	rigkit::ecs::CIndexedAtlas a;
	a.width = j.value("width", a.width);
	a.height = j.value("height", a.height);
	if (j.contains("indices") && j["indices"].is_array()) {
		a.indices = j["indices"].get<std::vector<uint8_t>>();
	} else {
		a.resize(a.width, a.height, 0);
	}
	reg.emplace_or_replace<rigkit::ecs::CIndexedAtlas>(e, a);
	return true;
}

bool serializeFaceSelection(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<rigkit::ecs::CFaceSelection>(e)) {
		return false;
	}
	j["faces"] = reg.get<rigkit::ecs::CFaceSelection>(e).faces;
	return true;
}

bool deserializeFaceSelection(entt::registry& reg, entt::entity e, const ordered_json& j) {
	rigkit::ecs::CFaceSelection s;
	if (j.contains("faces") && j["faces"].is_array()) {
		s.faces = j["faces"].get<std::vector<uint32_t>>();
	}
	reg.emplace_or_replace<rigkit::ecs::CFaceSelection>(e, s);
	return true;
}

bool serializeEdgeSelection(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<rigkit::ecs::CEdgeSelection>(e)) {
		return false;
	}
	writeMeshEdges(j, reg.get<rigkit::ecs::CEdgeSelection>(e).edges);
	return true;
}

bool deserializeEdgeSelection(entt::registry& reg, entt::entity e, const ordered_json& j) {
	rigkit::ecs::CEdgeSelection s;
	readMeshEdges(j, s.edges);
	reg.emplace_or_replace<rigkit::ecs::CEdgeSelection>(e, std::move(s));
	return true;
}

} // namespace

void registerMeshEditSerializers(rigkit::project::ComponentSerializerRegistry& registry) {
	using rigkit::project::addSerializer;

	// No Contract schema covers these yet, so they travel as host extensions.
	addSerializer<rigkit::ecs::CIndexedAtlas>(registry, "IndexedAtlas", "x.rigkit.indexed_atlas",
											  serializeIndexedAtlas, deserializeIndexedAtlas);
	addSerializer<rigkit::ecs::CFaceSelection>(registry, "FaceSelection", "x.rigkit.face_selection",
											   serializeFaceSelection, deserializeFaceSelection);
	addSerializer<rigkit::ecs::CEdgeSelection>(registry, "EdgeSelection", "x.rigkit.edge_selection",
											   serializeEdgeSelection, deserializeEdgeSelection);
}

} // namespace meshEdit
} // namespace rig
