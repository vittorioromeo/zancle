// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/Graphics/VBOHandle.hpp"

#include "Zancle/GLUtils/GLBufferObject.hpp"
#include "Zancle/GLUtils/GLUniqueResource.hpp"

#include "Zancle/Container/Vector.hpp"

#include "Zancle/Base/Assert.hpp"
#include "Zancle/Base/Macros.hpp"
#include "Zancle/Base/Memcpy.hpp"
#include "Zancle/Base/SizeT.hpp"


namespace za
{
////////////////////////////////////////////////////////////
struct VBOHandle::Impl
{
    GLVertexBufferObject vbo;

    za::Vector<unsigned char> bytes;

    explicit Impl(GLVertexBufferObject&& theVbo) : vbo(ZA_MOVE(theVbo))
    {
    }

    Impl(const Impl&)            = delete;
    Impl& operator=(const Impl&) = delete;
};


////////////////////////////////////////////////////////////
VBOHandle::VBOHandle() : m_impl{tryCreateGLUniqueResource<GLVertexBufferObject>().value()}
{
}


////////////////////////////////////////////////////////////
VBOHandle::~VBOHandle() = default;


////////////////////////////////////////////////////////////
void VBOHandle::reserveBytes(const za::SizeT bytes)
{
    m_impl->bytes.reserve(bytes);
}


////////////////////////////////////////////////////////////
za::SizeT VBOHandle::getCapacityBytes() const
{
    return m_impl->bytes.capacity();
}


////////////////////////////////////////////////////////////
void VBOHandle::bind()
{
    m_impl->vbo.bind();
}


////////////////////////////////////////////////////////////
za::SizeT VBOHandle::uploadStreamingData(const void* const data, const za::SizeT byteCount)
{
    ZA_ASSERT(data != nullptr);
    ZA_ASSERT(byteCount > 0u);

    const auto offset = m_impl->bytes.size();
    ZA_MEMCPY(m_impl->bytes.reserveMore(byteCount), data, byteCount);
    m_impl->bytes.unsafeSetSize(offset + byteCount);
    return offset;
}


////////////////////////////////////////////////////////////
void VBOHandle::submitUploads()
{
    // Replace the store once per handle, even for multiple attributes in one draw.
    // The driver retains storage used by earlier draws. No CPU-side fence wait.
    bind();
    glCheck(
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(m_impl->bytes.size()), m_impl->bytes.data(), GL_STREAM_DRAW));
}


////////////////////////////////////////////////////////////
void VBOHandle::clearUploads() noexcept
{
    m_impl->bytes.clear();
}

} // namespace za
