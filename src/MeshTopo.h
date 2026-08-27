#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include "CMesh.h"

namespace rig {
namespace meshEdit {

struct TopoResult {
	bool ok = false;
	std::string error;
	/// New cap face indices after extrude/inset/subdivide. Empty for delete.
	std::vector<uint32_t> newFaces;
};

/**
 * @brief Extrude a welded face region along averaged vertex normals.
 * @details Shared verts get one extruded copy. Boundary edges grow side walls
 * (n-gon quads); interior shared edges do not. Caps replace the selected faces.
 * Copies `facePalette` / `texcoords` when present. Compacts unused verts afterward.
 * @param distance World units (positive = along averaged outward normals).
 */
TopoResult extrudeFaces(rigkit::ecs::CMesh& mesh, const std::vector<uint32_t>& faces,
						float distance);

/**
 * @brief Extrude each face independently (no welding). Useful for testing.
 */
TopoResult extrudeFacesSeparate(rigkit::ecs::CMesh& mesh, const std::vector<uint32_t>& faces,
								float distance);

/**
 * @brief Inset a welded face region toward face centroids.
 * @details Shared verts get one inset copy (averaged). Boundary edges grow side
 * walls; caps replace the selected faces. `amount` is 0..1 (0 = no move, 1 =
 * collapse to centroid). Compacts unused verts afterward.
 */
TopoResult insetFaces(rigkit::ecs::CMesh& mesh, const std::vector<uint32_t>& faces, float amount);

/**
 * @brief Delete selected faces (n-gons + matching facePalette entries).
 * @details Compacts unused vertices afterward.
 */
TopoResult deleteFaces(rigkit::ecs::CMesh& mesh, const std::vector<uint32_t>& faces);

/**
 * @brief Subdivide selected faces: edge mids + centroid to n quads (welded mids).
 * @details A quad becomes 4 quads; a triangle becomes 3 quads. `newFaces` lists
 * all child faces.
 */
TopoResult subdivideFaces(rigkit::ecs::CMesh& mesh, const std::vector<uint32_t>& faces);

/**
 * @brief Drop unused vertices and remap indices / loops / texcoords.
 */
TopoResult compactVertices(rigkit::ecs::CMesh& mesh);

} // namespace meshEdit
} // namespace rig
