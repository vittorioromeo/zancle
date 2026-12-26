#pragma once
// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/Graphics/IndexType.hpp"
#include "Zancle/Graphics/PrimitiveType.hpp"
#include "Zancle/Graphics/Vertex.hpp"

#include "Zancle/Vocabulary/Span.hpp"

#include "Zancle/Base/RequireDesignatedInitializers.hpp"
#include "Zancle/Base/SizeT.hpp"


////////////////////////////////////////////////////////////
// Forward declarations
////////////////////////////////////////////////////////////
namespace za
{
class VAOHandle;
}

namespace za
{
////////////////////////////////////////////////////////////
/// \brief Parameters for `za::RenderTarget::drawInstancedIndexedVertices`
///
/// Bundles the data needed to issue an instanced *and* indexed draw
/// call: a vertex pool, an index list defining a single instance,
/// the instance count, and a `za::VAOHandle` carrying the per-instance
/// attribute streams.
///
////////////////////////////////////////////////////////////
struct [[nodiscard]] DrawInstancedIndexedVerticesSettings // NOLINT(cppcoreguidelines-pro-type-member-init)
{
    ZA_REQUIRE_DESIGNATED_INITIALIZERS;

    VAOHandle&                vaoHandle;     //!< VAO holding per-instance attribute streams
    za::Span<const Vertex>    vertexSpan;    //!< Pool of vertices referenced by `indexSpan`
    za::Span<const IndexType> indexSpan;     //!< Indices defining the primitives of a single instance
    za::SizeT                 instanceCount; //!< Number of instances to draw
    PrimitiveType             primitiveType; //!< How to interpret the indexed primitives of a single instance

    /// Optional immutable mesh revision, scoped to vaoHandle. Change it
    /// whenever any vertex or index changes. Zero streams the mesh every draw.
    za::SizeT meshRevision{};
};

} // namespace za


////////////////////////////////////////////////////////////
/// \struct za::DrawInstancedIndexedVerticesSettings
/// \ingroup graphics
///
/// `za::DrawInstancedIndexedVerticesSettings` combines indexing
/// (vertex reuse) with instancing (geometry reuse). The same indexed
/// mesh is replayed `instanceCount` times in a single draw call,
/// with per-instance attributes pulled from `vaoHandle`.
///
/// \see `za::DrawIndexedVerticesSettings`, `za::DrawInstancedVerticesSettings`,
///      `za::VAOHandle`, `za::InstanceAttributeBinder`, `za::RenderTarget`
///
////////////////////////////////////////////////////////////
