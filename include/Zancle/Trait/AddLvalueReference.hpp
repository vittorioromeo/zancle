#pragma once
// LICENSE AND COPYRIGHT (C) INFORMATION
// https://github.com/vittorioromeo/Zancle/blob/master/license.md


////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
#include "Zancle/HasBuiltin.hpp"


#if ZA_HAS_BUILTIN(__add_lvalue_reference)

    ////////////////////////////////////////////////////////////
    #define ZA_ADD_LVALUE_REFERENCE(...) __add_lvalue_reference(__VA_ARGS__)

namespace za::priv
{
////////////////////////////////////////////////////////////
template <typename T>
struct AddLvalueReferenceImpl
{
    using type = ZA_ADD_LVALUE_REFERENCE(T);
};

} // namespace za::priv

#else

////////////////////////////////////////////////////////////
// Headers
////////////////////////////////////////////////////////////
    #include "Zancle/Trait/VoidT.hpp"


namespace za::priv
{
////////////////////////////////////////////////////////////
template <typename T, typename = void>
struct AddLvalueReferenceImpl
{
    using type = T;
};


////////////////////////////////////////////////////////////
template <typename T>
struct AddLvalueReferenceImpl<T, VoidT<T&>>
{
    using type = T&;
};

} // namespace za::priv

    ////////////////////////////////////////////////////////////
    #define ZA_ADD_LVALUE_REFERENCE(...) typename ::za::priv::AddLvalueReferenceImpl<__VA_ARGS__>::type

#endif


namespace za
{
////////////////////////////////////////////////////////////
template <typename T>
#if defined(__GNUC__) && !defined(__clang__) // GCC rejects builtin traits in function signatures
using AddLvalueReference = typename priv::AddLvalueReferenceImpl<T>::type;
#else
using AddLvalueReference = ZA_ADD_LVALUE_REFERENCE(T);
#endif

} // namespace za
