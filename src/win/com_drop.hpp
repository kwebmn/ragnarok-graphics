#pragma once

// 3.0.29-beta.50: a COM object let go and forgotten
namespace uagfx::com {

template <class T>
void drop(T*& p) {
    if (p) p->Release();
    p = nullptr;
}

}  // namespace uagfx::com
