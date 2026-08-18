#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <glm/glm.hpp>

#include "ecs/MEcs.h"
#include "CDrawStyle.h"
#include "CIndexedAtlas.h"
#include "CMesh.h"
#include "CTransform.h"

namespace classic_txt {

struct IoResult {
	bool ok = false;
	std::string error;
	std::string warning;
};

struct Face {
	std::vector<uint32_t> indices; // 0-based into mesh vertices
	uint8_t color = 0;
	bool dbl = false;
	bool notex = false;
	std::vector<glm::vec2> uvs; // classic .txt UV units (not 0..1)
};

struct Mesh {
	std::string name = "mesh";
	glm::vec3 position{0.f};
	glm::vec3 rotation{0.f}; // shadow rot (classic .txt units 0..1)
	std::vector<glm::vec3> vertices;
	std::vector<Face> faces;
};

struct Model {
	std::string name = "unnamed";
	int zoom = 16;
	int background = 1;
	int alpha = 0;
	std::vector<Mesh> meshes;
	/// 128 x 120 palette indices (classic .txt footer).
	std::vector<uint8_t> texture;
	int texW = 128;
	int texH = 120;
};

/**
 * @brief Load a classic project `.txt` (header + Lua mesh tables + hex texture).
 */
IoResult load(const std::string& path, Model& out);

/**
 * @brief Write a classic project `.txt`.
 */
IoResult save(const std::string& path, const Model& model);

/**
 * @brief Expand one classic-txt mesh into `CMesh` (shared verts + n-gon faces).
 * @details Vertices are world-space (`position` applied). UVs map into a 128-wide atlas
 * using the format's 8-texel UV unit. `notex` faces get palette color only (no UV).
 */
void toCMesh(const Mesh& in, rigkit::ecs::CMesh& out);

/**
 * @brief Build a classic-txt mesh from a `CMesh` (+ transform position).
 * @details Emits one face per authored n-gon (`loops`), else one per triangle.
 */
void fromCMesh(const rigkit::ecs::CMesh& mesh, const rigkit::ecs::CTransform& xf,
			   const std::string& name, int atlasW, int atlasH, Mesh& out);

/**
 * @brief Apply footer texture into an indexed atlas (pads to atlas size with 0).
 */
void applyTexture(const Model& model, rigkit::ecs::CIndexedAtlas& atlas);

/**
 * @brief Spawn each mesh as an entity (`CTransform` + `CMesh` + fill).
 * @return Spawned entities in mesh order (empty on failure).
 */
std::vector<entt::entity> spawnModelEntities(rigkit::MEcs& ecs, const Model& model,
											 const rigkit::ecs::CDrawStyle& style = {});

} // namespace classic_txt
