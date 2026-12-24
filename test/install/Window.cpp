#include "Zancle/Window/WindowContext.hpp"

#include "Zancle/Vocabulary/Optional.hpp"


// Links only `Zancle::Window`: if that is a shared library, it must find the libraries that it needs on its own.
int main()
{
    return za::WindowContext::create().hasValue() ? 0 : 1;
}
