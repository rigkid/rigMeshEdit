#pragma once

/**
 * @file
 * @brief `.rig` codecs for the mesh-edit PODs (selection and indexed atlas).
 */

namespace rigkit {
namespace project {
class ComponentSerializerRegistry;
}
} // namespace rigkit

namespace rig {
namespace meshEdit {

/**
 * @brief File the mesh-edit codecs on a document registry.
 * @details Call from `rigMeshEdit::setup` with `ecs->serializers()`. Covers
 * `CFaceSelection`, `CEdgeSelection`, and `CIndexedAtlas`, all as
 * `x.rigkit.*` host extensions (no Contract schema yet). It does not register
 * the components and does not need a UI.
 */
void registerMeshEditSerializers(rigkit::project::ComponentSerializerRegistry& registry);

} // namespace meshEdit
} // namespace rig
