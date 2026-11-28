#pragma once
#include <stdint.h>
#include <initializer_list>
#include "Vector.h"
#include "RGBA.h"

namespace CLines {
    inline void RenderLineNoClipping(const CVector&, const CVector&, uint32_t, uint32_t) {}
}

namespace RenderBuffer {
    inline void ClearRenderBuffer() {}
    inline void PushVertex(const CVector&, CRGBA) {}
    inline void PushIndices(std::initializer_list<int32_t>, bool) {}
    inline void Render(uint32_t) {}
}
