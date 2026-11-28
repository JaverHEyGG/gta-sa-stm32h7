#pragma once
/* Upstream CGeneral compat helpers used by Vector.cpp, Vector2D.cpp, ColSphere.cpp */
#include "math.h"
#include <stdint.h>

namespace CGeneral {
    inline float LimitRadianAngle(float angle) {
        float res = (angle < -25.0f) ? -25.0f : ((angle > 25.0f) ? 25.0f : angle);
        while (res >= 3.14159265359f) res -= 6.28318530718f;
        while (res < -3.14159265359f) res += 6.28318530718f;
        return res;
    }

    inline bool SolveQuadratic(float a, float b, float c, float& x1, float& x2) {
        float discr = b * b - 4.0f * a * c;
        if (discr < 0.0f) return false;
        float sq = sqrtf(discr);
        float denom = 1.0f / (2.0f * a);
        x1 = (-b - sq) * denom;
        x2 = (-b + sq) * denom;
        return true;
    }

    inline uint32_t GetNodeHeadingFromVector(float x, float y) {
        float angle = atan2f(-x, y);
        if (angle < 0.0f) angle += 6.283185307f;
        angle += 0.39269908f;
        if (angle >= 6.283185307f) angle -= 6.283185307f;
        return (uint32_t)floorf(angle / 0.78539816f);
    }

    inline float GetRandomNumberInRange(float minV, float maxV) {
        return minV + (maxV - minV) * ((float)rand() * (1.0f / 32767.0f));
    }
}
