#pragma once
// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/Graphics/Export.hpp"

#include "Zancle/Graphics/BatchedGeometry.hpp"
#include "Zancle/Graphics/DrawIndexedVerticesSettings.hpp"
#include "Zancle/Graphics/DrawVerticesSettings.hpp"
#include "Zancle/Graphics/IndexType.hpp"
#include "Zancle/Graphics/Transformable.hpp"
#include "Zancle/Graphics/Vertex.hpp"

#include "Zancle/Geometry/Priv/Vec2Base.hpp"

#include "Zancle/Container/Vector.hpp"

#include "Zancle/Vocabulary/InPlacePImpl.hpp"

#include "Zancle/Base/Assert.hpp"
#include "Zancle/Base/Macros.hpp"
#include "Zancle/Base/SizeT.hpp"


////////////////////////////////////////////////////////////
// Forward declarations
////////////////////////////////////////////////////////////
namespace za
{
class Font;
struct GLVAOGroup;
class FontFace;
class GlyphMappedText;
class RenderTarget;
class Shape;
class Text;

struct ArrowShapeData;
struct ChevronShapeData;
struct CircleShapeData;
struct CogShapeData;
struct CrossShapeData;
struct CurvedArrowShapeData;
struct EllipseShapeData;
struct GlyphMapping;
struct GlyphMappedTextData;
struct HeartShapeData;
struct PieSliceShapeData;
struct RectangleShapeData;
struct RingPieSliceShapeData;
struct RingShapeData;
struct RoundedRectangleShapeData;
struct Sprite;
struct StarShapeData;
struct TrapezoidShapeData;
struct TextData;
struct Transform;
} // namespace za


namespace za::priv
{
////////////////////////////////////////////////////////////
/// Shared editable staging for both submission strategies.
struct CPUStorage
{
    ////////////////////////////////////////////////////////////
    /// \brief Clears all vertex and index data from the storage
    ///
    /// Resets the internal vertex and index vectors to be empty.
    ///
    ////////////////////////////////////////////////////////////
    [[gnu::always_inline, gnu::flatten]] void clear()
    {
        vertices.clear();
        indices.clear();
    }

    ////////////////////////////////////////////////////////////
    /// \brief Reserves capacity for more vertices and returns a pointer to the new region
    ///
    /// Ensures that the internal vertex vector has enough capacity to
    /// store at least `count` additional vertices.
    ///
    /// \param count Number of additional vertices to reserve space for
    /// \return Pointer to the beginning of the reserved (but uncommitted) vertex region
    ///
    ////////////////////////////////////////////////////////////
    [[nodiscard, gnu::always_inline, gnu::flatten]] Vertex* reserveMoreVertices(const za::SizeT count)
    {
        return vertices.reserveMore(count);
    }

    ////////////////////////////////////////////////////////////
    /// \brief Ensure the vertex storage can accommodate `count` vertices without changing the committed size
    ///
    ////////////////////////////////////////////////////////////
    [[gnu::always_inline, gnu::flatten]] void reserveVertexCapacity(const za::SizeT count)
    {
        vertices.reserve(count);
    }

    ////////////////////////////////////////////////////////////
    /// \brief Reserves capacity for more indices and returns a pointer to the new region
    ///
    /// Ensures that the internal index vector has enough capacity to
    /// store at least `count` additional indices.
    ///
    /// \param count Number of additional indices to reserve space for
    /// \return Pointer to the beginning of the reserved (but uncommitted) index region
    ///
    ////////////////////////////////////////////////////////////
    [[nodiscard, gnu::always_inline, gnu::flatten]] IndexType* reserveMoreIndices(const za::SizeT count)
    {
        return indices.reserveMore(count);
    }

    ////////////////////////////////////////////////////////////
    /// \brief Ensure the index storage can accommodate `count` indices without changing the committed size
    ///
    ////////////////////////////////////////////////////////////
    [[gnu::always_inline, gnu::flatten]] void reserveIndexCapacity(const za::SizeT count)
    {
        indices.reserve(count);
    }

    ////////////////////////////////////////////////////////////
    /// \brief Commits a number of previously reserved vertices
    ///
    /// Updates the size of the vertex vector to include `count`
    /// more vertices, which are assumed to have been written into
    /// the memory obtained from a prior `reserveMoreVertices` call.
    /// This is an unsafe operation if `count` exceeds reserved capacity.
    ///
    /// \param count Number of vertices to commit
    ///
    ////////////////////////////////////////////////////////////
    [[gnu::always_inline, gnu::flatten]] void commitMoreVertices(const za::SizeT count) noexcept
    {
        vertices.unsafeSetSize(vertices.size() + count);
    }

    ////////////////////////////////////////////////////////////
    /// \brief Commits a number of previously reserved indices
    ///
    /// Updates the size of the index vector to include `count`
    /// more indices, which are assumed to have been written into
    /// the memory obtained from a prior `reserveMoreIndices` call.
    /// This is an unsafe operation if `count` exceeds reserved capacity.
    ///
    /// \param count Number of indices to commit
    ///
    ////////////////////////////////////////////////////////////
    [[gnu::always_inline, gnu::flatten]] void commitMoreIndices(const za::SizeT count) noexcept
    {
        indices.unsafeSetSize(indices.size() + count);
    }

    ////////////////////////////////////////////////////////////
    /// \brief Gets the current number of committed vertices
    ///
    /// \return The total number of vertices currently stored
    ///
    ////////////////////////////////////////////////////////////
    [[nodiscard, gnu::always_inline, gnu::flatten, gnu::pure]] IndexType getNumVertices() const noexcept
    {
        return static_cast<IndexType>(vertices.size());
    }

    ////////////////////////////////////////////////////////////
    /// \brief Gets the current number of committed indices
    ///
    /// \return The total number of indices currently stored
    ///
    ////////////////////////////////////////////////////////////
    [[nodiscard, gnu::always_inline, gnu::flatten, gnu::pure]] IndexType getNumIndices() const noexcept
    {
        return static_cast<IndexType>(indices.size());
    }

    ////////////////////////////////////////////////////////////
    // Member data
    ////////////////////////////////////////////////////////////
    za::Vector<Vertex>    vertices; //!< CPU buffer for vertices
    za::Vector<IndexType> indices;  //!< CPU buffer for indices
};

////////////////////////////////////////////////////////////
/// GPU submission state. The CPU batch owns all editable geometry.
struct ZA_GRAPHICS_API PersistentGPUStorage
{
    PersistentGPUStorage();
    ~PersistentGPUStorage();
    PersistentGPUStorage(const PersistentGPUStorage&) = delete;
    PersistentGPUStorage& operator=(const PersistentGPUStorage&) = delete;
    PersistentGPUStorage(PersistentGPUStorage&&) noexcept;
    PersistentGPUStorage& operator=(PersistentGPUStorage&&) noexcept;

    void clear();
    void reserveVertexCapacity(za::SizeT count);
    void reserveIndexCapacity(za::SizeT count);
    void                            uploadVertices(const Vertex* vertices, za::SizeT count, za::SizeT offset);
    void                            uploadIndices(const IndexType* indices, za::SizeT count, za::SizeT offset);
    [[nodiscard]] const GLVAOGroup& getVAOGroup() const;
    void commitPendingDrawSubmission() const;

private:
    struct Impl;
    za::InPlacePImpl<Impl, 2048> impl;
};


////////////////////////////////////////////////////////////
/// Both batch modes use this tessellator. Only allocation of GPU storage
/// and submission depend on the target.
class [[nodiscard]] ZA_GRAPHICS_API DrawableBatchImpl : public Transformable
{
public:
    ////////////////////////////////////////////////////////////
    /// \brief Reserves space for a given number of triangles
    ///
    /// Pre-allocates memory in the internal storage for the specified
    /// number of triangles (3 vertices and 3 indices per triangle).
    /// This can help avoid reallocations when adding many triangles.
    ///
    /// \param triangleCount Number of triangles to reserve space for
    ///
    ////////////////////////////////////////////////////////////
    [[gnu::always_inline, gnu::flatten]] void reserveTriangles(const za::SizeT triangleCount)
    {
        m_storage.reserveIndexCapacity(3u * triangleCount);
        m_storage.reserveVertexCapacity(3u * triangleCount);
    }

    ////////////////////////////////////////////////////////////
    /// \brief Reserves space for a given number of quads
    ///
    /// Pre-allocates memory in the internal storage for the specified
    /// number of quads (4 vertices and 6 indices per quad, typically
    /// rendered as two triangles). This can help avoid reallocations
    /// when adding many quads.
    ///
    /// \param quadCount Number of quads to reserve space for
    ///
    ////////////////////////////////////////////////////////////
    [[gnu::always_inline, gnu::flatten]] void reserveQuads(const za::SizeT quadCount)
    {
        m_storage.reserveIndexCapacity(6u * quadCount);
        m_storage.reserveVertexCapacity(4u * quadCount);
    }

    ////////////////////////////////////////////////////////////
    /// \brief Adds raw vertex data to the batch
    ///
    /// Appends vertices to the batch. The `type` parameter currently
    /// only supports `za::PrimitiveType::Triangles`, `za::PrimitiveType::TriangleFan`
    /// and `za::PrimitiveType::TriangleStrip`.
    /// Other types may lead to undefined behavior or be ignored.
    ///
    /// \param settings Struct containing vertex data, count, and primitive type
    ///
    /// \warning Only supports triangle, fan, or strip, primitives.
    ///
    ////////////////////////////////////////////////////////////
    void add(const DrawVerticesSettings& settings);

    ////////////////////////////////////////////////////////////
    /// \brief Adds raw indexed vertex data to the batch
    ///
    /// Appends indexed vertices to the batch. The `type` parameter currently
    /// only supports `za::PrimitiveType::Triangles`, `za::PrimitiveType::TriangleFan`
    /// and `za::PrimitiveType::TriangleStrip`.
    /// Other types may lead to undefined behavior or be ignored.
    ///
    /// Indices are adjusted to be relative to the start of the newly added vertices.
    ///
    /// \param settings Struct containing vertex data, index data, counts, and primitive type
    ///
    /// \warning Only supports triangle, fan, or strip, primitives.
    ///
    ////////////////////////////////////////////////////////////
    void add(const DrawIndexedVerticesSettings& settings);

    ////////////////////////////////////////////////////////////
    /// \brief Adds an `za::Sprite` to the batch
    ///
    /// Extracts vertex data from the sprite and appends it to the batch.
    ///
    /// \param sprite The sprite to add
    ///
    ////////////////////////////////////////////////////////////
    void add(const Sprite& sprite);

    ////////////////////////////////////////////////////////////
    /// \brief Adds an `za::Shape` to the batch
    ///
    /// Extracts vertex data from the shape (both fill and outline)
    /// and appends it to the batch.
    ///
    /// \param shape The shape to add
    ///
    ////////////////////////////////////////////////////////////
    void add(const Shape& shape);

    ////////////////////////////////////////////////////////////
    /// \brief Adds an `za::Text` object to the batch
    ///
    /// Extracts vertex data from the text object (including fill and outline)
    /// and appends it to the batch.
    ///
    /// \param text The text object to add
    ///
    ////////////////////////////////////////////////////////////
    void add(const Text& text);

    ////////////////////////////////////////////////////////////
    /// \brief Adds an `za::GlyphMappedText` to the batch
    ///
    /// Extracts vertex data from the glyph-mapped text object (including fill and outline)
    /// and appends it to the batch.
    ///
    /// \param text The glyph-mapped text object to add
    ///
    ////////////////////////////////////////////////////////////
    void add(const GlyphMappedText& text);

    ////////////////////////////////////////////////////////////
    /// \brief Adds an arrow shape defined by `za::ArrowShapeData` to the batch
    ///
    /// Generates vertices for an arrow based on the provided data
    /// and appends them to the batch.
    ///
    /// \param sdArrow Data defining the arrow shape
    ///
    /// \return A `BatchedGeometry` with `fill` and `outline` spans referring to the added vertices.
    ///
    /// \warning The returned span is invalidated after the next call to `add` or batch flush.
    ///
    ////////////////////////////////////////////////////////////
    BatchedGeometry add(const ArrowShapeData& sdArrow);

    ////////////////////////////////////////////////////////////
    /// \brief Adds a circle shape defined by `za::CircleShapeData` to the batch
    ///
    /// Generates vertices for a circle based on the provided data
    /// and appends them to the batch.
    ///
    /// \param sdCircle Data defining the circle shape
    ///
    /// \return A `BatchedGeometry` with `fill` and `outline` spans referring to the added vertices.
    ///
    /// \warning The returned span is invalidated after the next call to `add` or batch flush.
    ///
    ////////////////////////////////////////////////////////////
    BatchedGeometry add(const CircleShapeData& sdCircle);

    ////////////////////////////////////////////////////////////
    /// \brief Adds a curved arrow shape defined by `za::CurvedArrowShapeData` to the batch
    ///
    /// Generates vertices for a curved arrow based on the provided data
    /// and appends them to the batch.
    ///
    /// \param sdCurvedArrow Data defining the curved arrow shape
    ///
    /// \return A `BatchedGeometry` with `fill` and `outline` spans referring to the added vertices.
    ///
    /// \warning The returned span is invalidated after the next call to `add` or batch flush.
    ///
    ////////////////////////////////////////////////////////////
    BatchedGeometry add(const CurvedArrowShapeData& sdCurvedArrow);

    ////////////////////////////////////////////////////////////
    /// \brief Adds an ellipse shape defined by `za::EllipseShapeData` to the batch
    ///
    /// Generates vertices for an ellipse based on the provided data
    /// and appends them to the batch.
    ///
    /// \param sdEllipse Data defining the ellipse shape
    ///
    /// \return A `BatchedGeometry` with `fill` and `outline` spans referring to the added vertices.
    ///
    /// \warning The returned span is invalidated after the next call to `add` or batch flush.
    ///
    ////////////////////////////////////////////////////////////
    BatchedGeometry add(const EllipseShapeData& sdEllipse);

    ////////////////////////////////////////////////////////////
    /// \brief Adds a pie slice shape defined by `za::PieSliceShapeData` to the batch
    ///
    /// Generates vertices for a pie slice based on the provided data
    /// and appends them to the batch.
    ///
    /// \param sdPieSlice Data defining the pie slice shape
    ///
    /// \return A `BatchedGeometry` with `fill` and `outline` spans referring to the added vertices.
    ///
    /// \warning The returned span is invalidated after the next call to `add` or batch flush.
    ///
    ////////////////////////////////////////////////////////////
    BatchedGeometry add(const PieSliceShapeData& sdPieSlice);

    ////////////////////////////////////////////////////////////
    /// \brief Adds a rectangle shape defined by `za::RectangleShapeData` to the batch
    ///
    /// Generates vertices for a rectangle based on the provided data
    /// and appends them to the batch.
    ///
    /// \param sdRectangle Data defining the rectangle shape
    ///
    /// \return A `BatchedGeometry` with `fill` and `outline` spans referring to the added vertices.
    ///
    /// \warning The returned span is invalidated after the next call to `add` or batch flush.
    ///
    ////////////////////////////////////////////////////////////
    BatchedGeometry add(const RectangleShapeData& sdRectangle);

    ////////////////////////////////////////////////////////////
    /// \brief Adds a ring shape defined by `za::RingShapeData` to the batch
    ///
    /// Generates vertices for a ring based on the provided data
    /// and appends them to the batch.
    ///
    /// \param sdRing Data defining the ring shape
    ///
    /// \return A `BatchedGeometry` with `fill` and `outline` spans referring to the added vertices.
    ///
    /// \warning The returned span is invalidated after the next call to `add` or batch flush.
    ///
    ////////////////////////////////////////////////////////////
    BatchedGeometry add(const RingShapeData& sdRing);

    ////////////////////////////////////////////////////////////
    /// \brief Adds a ring pie slice shape defined by `za::RingPieSliceShapeData` to the batch
    ///
    /// Generates vertices for a ring pie slice based on the provided data
    /// and appends them to the batch.
    ///
    /// \param sdRingPieSlice Data defining the ring pie slice shape
    ///
    /// \return A `BatchedGeometry` with `fill` and `outline` spans referring to the added vertices.
    ///
    /// \warning The returned span is invalidated after the next call to `add` or batch flush.
    ///
    ////////////////////////////////////////////////////////////
    BatchedGeometry add(const RingPieSliceShapeData& sdRingPieSlice);

    ////////////////////////////////////////////////////////////
    /// \brief Adds a rounded rectangle shape defined by `za::RoundedRectangleShapeData` to the batch
    ///
    /// Generates vertices for a rounded rectangle based on the provided data
    /// and appends them to the batch.
    ///
    /// \param sdRoundedRectangle Data defining the rounded rectangle shape
    ///
    /// \return A `BatchedGeometry` with `fill` and `outline` spans referring to the added vertices.
    ///
    /// \warning The returned span is invalidated after the next call to `add` or batch flush.
    ///
    ////////////////////////////////////////////////////////////
    BatchedGeometry add(const RoundedRectangleShapeData& sdRoundedRectangle);

    ////////////////////////////////////////////////////////////
    /// \brief Adds a star shape defined by `za::StarShapeData` to the batch
    ///
    /// Generates vertices for a star based on the provided data
    /// and appends them to the batch.
    ///
    /// \param sdStarShape Data defining the star shape
    ///
    /// \return A `BatchedGeometry` with `fill` and `outline` spans referring to the added vertices.
    ///
    /// \warning The returned span is invalidated after the next call to `add` or batch flush.
    ///
    ////////////////////////////////////////////////////////////
    BatchedGeometry add(const StarShapeData& sdStarShape);

    ////////////////////////////////////////////////////////////
    /// \brief Adds a cross (plus) shape defined by `za::CrossShapeData` to the batch
    ///
    /// \param sdCross Data defining the cross shape
    ///
    /// \return A `BatchedGeometry` with `fill` and `outline` spans referring to the added vertices.
    ///
    /// \warning The returned span is invalidated after the next call to `add` or batch flush.
    ///
    ////////////////////////////////////////////////////////////
    BatchedGeometry add(const CrossShapeData& sdCross);

    ////////////////////////////////////////////////////////////
    /// \brief Adds a trapezoid shape defined by `za::TrapezoidShapeData` to the batch
    ///
    /// \param sdTrapezoid Data defining the trapezoid shape
    ///
    /// \return A `BatchedGeometry` with `fill` and `outline` spans referring to the added vertices.
    ///
    /// \warning The returned span is invalidated after the next call to `add` or batch flush.
    ///
    ////////////////////////////////////////////////////////////
    BatchedGeometry add(const TrapezoidShapeData& sdTrapezoid);

    ////////////////////////////////////////////////////////////
    /// \brief Adds a chevron shape defined by `za::ChevronShapeData` to the batch
    ///
    /// \param sdChevron Data defining the chevron shape
    ///
    /// \return A `BatchedGeometry` with `fill` and `outline` spans referring to the added vertices.
    ///
    /// \warning The returned span is invalidated after the next call to `add` or batch flush.
    ///
    ////////////////////////////////////////////////////////////
    BatchedGeometry add(const ChevronShapeData& sdChevron);

    ////////////////////////////////////////////////////////////
    /// \brief Adds a heart shape defined by `za::HeartShapeData` to the batch
    ///
    /// \param sdHeart Data defining the heart shape
    ///
    /// \return A `BatchedGeometry` with `fill` and `outline` spans referring to the added vertices.
    ///
    /// \warning The returned span is invalidated after the next call to `add` or batch flush.
    ///
    ////////////////////////////////////////////////////////////
    BatchedGeometry add(const HeartShapeData& sdHeart);

    ////////////////////////////////////////////////////////////
    /// \brief Adds a cog (gear) shape defined by `za::CogShapeData` to the batch
    ///
    /// \param sdCog Data defining the cog shape
    ///
    /// \return A `BatchedGeometry` with `fill` and `outline` spans referring to the added vertices.
    ///
    /// \warning The returned span is invalidated after the next call to `add` or batch flush.
    ///
    ////////////////////////////////////////////////////////////
    BatchedGeometry add(const CogShapeData& sdCog);

    ////////////////////////////////////////////////////////////
    /// \brief Adds text geometry defined by `za::Font` and `za::TextData` to the batch
    ///
    /// Generates vertices for text based on the provided font and text data
    /// (which includes string, character size, style, fill/outline colors)
    /// and appends them to the batch.
    ///
    /// \param font The font to use for generating text geometry
    /// \param textData Data defining the text to render
    ///
    /// \return A `BatchedGeometry` with `fill` and `outline` spans referring to the added vertices.
    ///
    /// \warning The returned span is invalidated after the next call to `add` or batch flush.
    ///
    ////////////////////////////////////////////////////////////
    BatchedGeometry add(const Font& font, const TextData& textData);

    ////////////////////////////////////////////////////////////
    /// \brief Add text geometry using a glyph mapping (stateless)
    ///
    /// Generates vertices for text based on the provided glyph mapping and text data.
    ///
    /// \param glyphMapping The glyph mapping to use for generating text geometry
    /// \param textData Data defining the text to render
    ///
    /// \return A `BatchedGeometry` with `fill` and `outline` spans referring to the added vertices.
    ///
    /// \warning The returned span is invalidated after the next call to `add` or batch flush.
    ///
    ////////////////////////////////////////////////////////////
    BatchedGeometry add(const FontFace& fontFace, const GlyphMapping& glyphMapping, const GlyphMappedTextData& textData);

    ////////////////////////////////////////////////////////////
    /// \brief Clears all geometry from the batch
    ///
    /// Removes all vertices and indices from the batch, making it empty.
    /// This calls the `clear` method of the underlying storage.
    ///
    ////////////////////////////////////////////////////////////
    [[gnu::always_inline]] void clear()
    {
        m_storage.clear();
    }

    ////////////////////////////////////////////////////////////
    /// \brief Checks if the batch is empty
    ///
    /// \return `true` if the batch contains no vertices or indices, `false` otherwise
    ///
    ////////////////////////////////////////////////////////////
    [[nodiscard, gnu::always_inline, gnu::flatten, gnu::pure]] bool isEmpty() const noexcept
    {
        return m_storage.getNumVertices() == 0u && m_storage.getNumIndices() == 0u;
    }

    ////////////////////////////////////////////////////////////
    /// \brief Gets the total number of vertices in the batch
    ///
    /// \return The current number of vertices stored in the batch
    ///
    ////////////////////////////////////////////////////////////
    [[nodiscard, gnu::always_inline, gnu::flatten, gnu::pure]] IndexType getNumVertices() const noexcept
    {
        return m_storage.getNumVertices();
    }

    ////////////////////////////////////////////////////////////
    /// \brief Gets the total number of indices in the batch
    ///
    /// \return The current number of indices stored in the batch
    ///
    ////////////////////////////////////////////////////////////
    [[nodiscard, gnu::always_inline, gnu::flatten, gnu::pure]] IndexType getNumIndices() const noexcept
    {
        return m_storage.getNumIndices();
    }

private:
    friend RenderTarget;

    ////////////////////////////////////////////////////////////
    /// \brief Generates and adds vertices for a shape resembling a triangle fan
    ///
    /// This utility function is used internally to create geometry for shapes
    /// that can be represented as a central point connected to a series of
    /// outer points (like circles, regular polygons, pie slices).
    ///
    /// \param nPoints Number of points on the shape's perimeter (excluding center)
    /// \param descriptor Shape-specific data (e.g., `CircleShapeData`)
    /// \param pointFn A function that takes an index and returns the coordinate of an outer point
    /// \param localApex Optional fan apex in LOCAL (untransformed) coordinates. When non-null, the
    ///                  apex is transformed alongside the perimeter points, so the caller does not
    ///                  need to pre-transform anything. When null, the center of the perimeter's
    ///                  LOCAL bounding box is used. The apex must see every edge of the perimeter,
    ///                  which that center always does only for convex shapes.
    ///
    /// \return A `BatchedGeometry` with `fill` and `outline` spans referring to the added vertices.
    ///
    /// \warning The returned span is invalidated after the next call to `add` or batch flush.
    ///
    ////////////////////////////////////////////////////////////
    BatchedGeometry drawTriangleFanShapeFromPoints(za::SizeT    nPoints,
                                                   const auto&  descriptor,
                                                   auto&&       pointFn,
                                                   const Vec2f* localApex = nullptr);

    ////////////////////////////////////////////////////////////
    /// \brief Adds vertices for a shape's fill to the batch
    ///
    /// Transforms and appends pre-calculated fill vertices.
    ///
    /// \param transform The transform to apply to the vertices
    /// \param data Pointer to the fill vertex data
    /// \param size Number of fill vertices
    ///
    ////////////////////////////////////////////////////////////
    void addShapeFill(const Transform& transform, const Vertex* data, za::SizeT size);

    ////////////////////////////////////////////////////////////
    /// \brief Adds vertices for a shape's outline to the batch
    ///
    /// Transforms and appends pre-calculated outline vertices.
    ///
    /// \param transform The transform to apply to the vertices
    /// \param data Pointer to the outline vertex data
    /// \param size Number of outline vertices
    ///
    ////////////////////////////////////////////////////////////
    void addShapeOutline(const Transform& transform, const Vertex* data, za::SizeT size);

    ////////////////////////////////////////////////////////////
    /// \brief Internal implementation that appends `text` (or `glyphMappedText`) vertices to the batch
    ///
    /// Generic over `za::Text` and `za::GlyphMappedText`.
    ///
    ////////////////////////////////////////////////////////////
    void addTextImpl(const auto& text);

    ////////////////////////////////////////////////////////////
    /// \brief Internal implementation that appends stateless text vertices to the batch
    ///
    /// Generic over the glyph source (`za::Font` or
    /// `za::GlyphMapping`) and the corresponding text data type
    /// (`za::TextData` or `za::GlyphMappedTextData`).
    ///
    ////////////////////////////////////////////////////////////
    BatchedGeometry addTextDataImpl(const auto&  glyphSource,
                                    const auto&  textData,
                                    bool         isBold,
                                    unsigned int characterSize,
                                    float        outlineThickness);

protected:
    ////////////////////////////////////////////////////////////
    // Member data
    ////////////////////////////////////////////////////////////
    CPUStorage m_storage;
};

} // namespace za::priv


namespace za
{
////////////////////////////////////////////////////////////
/// \brief A drawable batch that stores vertex data in CPU memory
/// \ingroup graphics
///
/// `CPUDrawableBatch` is a batch that
/// uses `za::priv::CPUStorage`. This means all vertex and index data
/// is stored in system memory (RAM).
///
/// Example:
/// \code
/// za::CPUDrawableBatch batch;
///
/// batch.add(za::Sprite{/* ... */});
/// batch.add(font, za::TextData{/* ... */});
/// batch.add(za::CircleShapeData{/* ... */});
/// // ... add more drawables
///
/// window.draw(batch); // Vertex data uploaded to the GPU here
/// \endcode
///
/// \see `za::PersistentGPUDrawableBatch`, `za::priv::DrawableBatchImpl`, `za::priv::CPUStorage`
///
////////////////////////////////////////////////////////////
class CPUDrawableBatch : public priv::DrawableBatchImpl
{
};

////////////////////////////////////////////////////////////
/// \brief A drawable batch that stores vertex data in persistent GPU memory
/// \ingroup graphics
///
/// Editable geometry is staged in system memory. Submission appends
/// the new vertices and indices to persistently mapped buffers. A redraw
/// reuses the already submitted prefix until the batch is cleared.
///
/// Example:
/// \code
/// za::PersistentGPUDrawableBatch batch;
///
/// batch.add(za::Sprite{/* ... */});
/// batch.add(font, za::TextData{/* ... */});
/// batch.add(za::CircleShapeData{/* ... */});
/// // ... add more drawables
///
/// window.draw(batch);
/// \endcode
///
/// \see `za::CPUDrawableBatch`, `za::priv::DrawableBatchImpl`, `za::priv::PersistentGPUStorage`
///
////////////////////////////////////////////////////////////
class PersistentGPUDrawableBatch : public priv::DrawableBatchImpl
{
    friend RenderTarget;

protected:
    mutable priv::PersistentGPUStorage m_gpu;

public:
    void clear()
    {
        m_storage.clear();
        m_gpu.clear();
    }

    void reserveTriangles(const za::SizeT count)
    {
        DrawableBatchImpl::reserveTriangles(count);
        m_gpu.reserveIndexCapacity(3u * count);
        m_gpu.reserveVertexCapacity(3u * count);
    }

    void reserveQuads(const za::SizeT count)
    {
        DrawableBatchImpl::reserveQuads(count);
        m_gpu.reserveIndexCapacity(6u * count);
        m_gpu.reserveVertexCapacity(4u * count);
    }

    /// Upload staged vertices. Previously submitted ranges are immutable.
    void flushVertexWritesToGPU(const za::SizeT count, const za::SizeT offset) const
    {
        ZA_ASSERT(offset <= getNumVertices() && count <= getNumVertices() - offset);
        m_gpu.uploadVertices(m_storage.vertices.data(), count, offset);
    }

    /// Upload staged indices. Previously submitted ranges are immutable.
    void flushIndexWritesToGPU(const za::SizeT count, const za::SizeT offset) const
    {
        ZA_ASSERT(offset <= getNumIndices() && count <= getNumIndices() - offset);
        m_gpu.uploadIndices(m_storage.indices.data(), count, offset);
    }
};

} // namespace za
