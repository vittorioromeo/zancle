#pragma once
// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/GLUtils/GLBufferObject.hpp"
#include "Zancle/GLUtils/GLCheck.hpp"
#include "Zancle/GLUtils/GLUniqueResource.hpp"
#include "Zancle/GLUtils/Glad.hpp"

#include "Zancle/Window/WindowContext.hpp"

#include "Zancle/Err/Err.hpp"

#include "Zancle/Container/AnkerlUnorderedDense.hpp"

#include "Zancle/Base/Abort.hpp"
#include "Zancle/Base/Assert.hpp"
#include "Zancle/Base/Macros.hpp"


namespace za
{
////////////////////////////////////////////////////////////
/// \brief Manages a group consisting of a VAO, VBO, and EBO
/// \ingroup glutils
///
/// Helper struct that encapsulates the common pattern of pairing a
/// Vertex Array Object (VAO) with a Vertex Buffer Object (VBO) and an
/// Element Buffer Object (EBO/IBO).
///
/// Because VAOs are not shareable between OpenGL contexts, this struct
/// stores **one VAO per context** in a hash map keyed by GL context ID.
/// The VBO and EBO, on the other hand, are shareable and are reused
/// across all contexts. A VAO for the currently active context is
/// created and configured lazily on the first call to `bind()` from
/// that context.
///
////////////////////////////////////////////////////////////
struct GLVAOGroup
{
    ////////////////////////////////////////////////////////////
    mutable ankerl::unordered_dense::map<unsigned int, unsigned int> perContextVAOIds; //!< Map from GL context ID to its lazily created VAO ID


    ////////////////////////////////////////////////////////////
    GLVertexBufferObject  vbo; //!< Vertex buffer object (shared by all contexts)
    GLElementBufferObject ebo; //!< Element index buffer object (shared by all contexts)


    ////////////////////////////////////////////////////////////
    /// \brief Counter bumped whenever `vbo` or `ebo` is replaced
    ///
    /// `GLBufferObject` ids can be recycled by the driver (the GL spec
    /// permits `glGenBuffers` to return a recently-freed id), so an
    /// id-only check cannot detect "the underlying buffer instance
    /// changed." This counter is bumped from the call site that
    /// performs the swap (e.g. the persistent ring-buffer growth in
    /// `PersistentGPUStorage::upload{Vertices,Indices}`).
    ///
    /// Caches that key VAO attribute-pointer state on a specific buffer
    /// instance (e.g. `RenderTarget`'s `StatesCache`) snapshot this
    /// counter alongside the VAO id; a mismatch on either signals
    /// "re-issue `glVertexAttribPointer`, the buffer instance behind
    /// the VAO's attributes is no longer the one we set them up for."
    ///
    ////////////////////////////////////////////////////////////
    mutable za::SizeT meshRevision{};
    mutable bool      indexedMesh{};
    unsigned int      attribStateGen{0u};


    ////////////////////////////////////////////////////////////
    /// \brief Default constructor
    ///
    /// Creates the underlying VBO and EBO. VAOs are not allocated here
    /// -- they are created on demand by `bind()` on the first call from
    /// each context.
    ///
    ////////////////////////////////////////////////////////////
    explicit GLVAOGroup() :
        vbo{tryCreateGLUniqueResource<GLVertexBufferObject>().value()},
        ebo{tryCreateGLUniqueResource<GLElementBufferObject>().value()}
    {
    }


    ////////////////////////////////////////////////////////////
    /// \brief Destructor
    ///
    /// Deletes this group's VAO for the currently active context. The
    /// VAOs of other contexts are deleted by `WindowContext` when those
    /// contexts are destroyed, since a VAO can only be deleted while its
    /// owning context is current.
    ///
    /// \warning Requires a thread-local GL context to be active when
    ///          the destructor runs.
    ///
    ////////////////////////////////////////////////////////////
    ~GLVAOGroup()
    {
        deleteCurrentContextVAO();
    }


    ////////////////////////////////////////////////////////////
    GLVAOGroup(const GLVAOGroup&)            = delete;
    GLVAOGroup& operator=(const GLVAOGroup&) = delete;


    ////////////////////////////////////////////////////////////
    GLVAOGroup(GLVAOGroup&&) noexcept = default;


    ////////////////////////////////////////////////////////////
    /// \brief Move assignment operator
    ///
    /// Releases the resources currently owned by `*this`, with the same
    /// limitation and requirement as the destructor.
    ///
    ////////////////////////////////////////////////////////////
    GLVAOGroup& operator=(GLVAOGroup&& rhs) noexcept
    {
        if (this == &rhs)
            return *this;

        deleteCurrentContextVAO();

        perContextVAOIds = ZA_MOVE(rhs.perContextVAOIds);
        vbo              = ZA_MOVE(rhs.vbo);
        ebo              = ZA_MOVE(rhs.ebo);
        attribStateGen   = rhs.attribStateGen;
        meshRevision     = rhs.meshRevision;
        indexedMesh      = rhs.indexedMesh;

        return *this;
    }


    ////////////////////////////////////////////////////////////
    /// \brief Bind the associated VAO, VBO, and EBO for the current context
    ///
    /// If no VAO exists yet for the currently active OpenGL context,
    /// one is created via `glGenVertexArrays`, registered with
    /// `WindowContext` (so that it gets cleaned up alongside the
    /// context), bound, and stored in `perContextVAOIds`. Otherwise,
    /// the cached VAO ID is bound directly. In either case, the shared
    /// VBO and EBO are bound after the VAO so that subsequent draw
    /// calls see the correct vertex layout.
    ///
    /// \warning Requires a thread-local GL context to be active.
    ///
    ////////////////////////////////////////////////////////////
    [[gnu::always_inline, gnu::flatten]] void bind() const
    {
        ZA_ASSERT(WindowContext::hasActiveThreadLocalGlContext());
        const unsigned int glContextId = WindowContext::getActiveThreadLocalGlContextId();

        const auto* it = perContextVAOIds.find(glContextId);

        if (it != perContextVAOIds.end())
        {
            glCheck(glBindVertexArray(it->second));
        }
        else
        {
            unsigned int id{};
            glCheck(glGenVertexArrays(1, &id));

            if (id == 0u)
            {
                priv::errMsg("Failed to create a vertex array object");
                za::abort();
            }

            auto res = perContextVAOIds.try_emplace(glContextId, id);

            const unsigned int vaoId = res.first->second;

            glCheck(glBindVertexArray(vaoId));
            WindowContext::registerUnsharedVAO(glContextId, vaoId);
        }

        vbo.bind();
        ebo.bind();
    }


    ////////////////////////////////////////////////////////////
    /// \brief Get the OpenGL ID of the VAO for the current context
    ///
    /// Looks up the cached VAO for the active GL context without
    /// creating one. To force lazy creation use `bind()`.
    ///
    /// \return The VAO ID for the active context, or `0` if no VAO has
    ///         been created for this context yet
    ///
    /// \warning Requires a thread-local GL context to be active.
    ///
    ////////////////////////////////////////////////////////////
    [[nodiscard, gnu::always_inline, gnu::flatten]] unsigned int getId() const
    {
        ZA_ASSERT(WindowContext::hasActiveThreadLocalGlContext());
        const unsigned int glContextId = WindowContext::getActiveThreadLocalGlContextId();

        const auto* it = perContextVAOIds.find(glContextId);

        if (it != perContextVAOIds.end())
            return it->second;

        return 0u;
    }


private:
    ////////////////////////////////////////////////////////////
    void deleteCurrentContextVAO() const
    {
        ZA_ASSERT(WindowContext::hasActiveThreadLocalGlContext());
        const unsigned int glContextId = WindowContext::getActiveThreadLocalGlContextId();

        const auto* it = perContextVAOIds.find(glContextId);

        if (it != perContextVAOIds.end())
            WindowContext::unregisterUnsharedVAO(glContextId, it->second);
    }
};

} // namespace za
