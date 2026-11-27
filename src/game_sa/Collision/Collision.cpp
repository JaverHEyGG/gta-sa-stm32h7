/* ============================================================================
 * Ported from gta-reversed/source/game_sa/Collision/Collision.cpp
 * Exact GTA:SA 1.0 US sphere/box/line collision geometry algorithms.
 * ============================================================================ */
#include "Collision.h"
#include "stm32h7_hal.h"

namespace CCollision {

bool TestSphereSphere(const CColSphere& s1, const CColSphere& s2) {
    return (s1.m_vecCenter - s2.m_vecCenter).SquaredMagnitude() <= gtaSq(s1.m_fRadius + s2.m_fRadius);
}

bool TestSphereBox(const CSphere& sph, const CBox& box) {
    for (int i = 0; i < 3; ++i) {
        if (sph.m_vecCenter[i] + sph.m_fRadius < box.m_vecMin[i] ||
            sph.m_vecCenter[i] - sph.m_fRadius > box.m_vecMax[i]) {
            return false;
        }
    }
    return true;
}

/* Exact gta-reversed CalculateColPointInsideBox (0x411EC0) */
static void CalculateColPointInsideBox(const CBox& box, const CVector& point, CColPoint& colPoint) {
    const CVector ptToCenter = point - box.GetCenter();
    const CVector distToFace{
        ptToCenter.x <= 0.0f ? (point.x - box.m_vecMin.x) : (box.m_vecMax.x - point.x),
        ptToCenter.y <= 0.0f ? (point.y - box.m_vecMin.y) : (box.m_vecMax.y - point.y),
        ptToCenter.z <= 0.0f ? (point.z - box.m_vecMin.z) : (box.m_vecMax.z - point.z)
    };

    colPoint = {};
    colPoint.m_vecPoint = point;

    if (distToFace.x < distToFace.y && distToFace.x < distToFace.z) {
        colPoint.m_vecNormal.x = (ptToCenter.x <= 0.0f) ? -1.0f : 1.0f;
        colPoint.m_fDepth = distToFace.x;
    } else if (distToFace.y < distToFace.x && distToFace.y < distToFace.z) {
        colPoint.m_vecNormal.y = (ptToCenter.y <= 0.0f) ? -1.0f : 1.0f;
        colPoint.m_fDepth = distToFace.y;
    } else {
        colPoint.m_vecNormal.z = (ptToCenter.z <= 0.0f) ? -1.0f : 1.0f;
        colPoint.m_fDepth = distToFace.z;
    }
}

/* Exact gta-reversed ProcessSphereBox (0x412130) */
GTA_ITCM_FUNC bool ProcessSphereBox(const CColSphere& sph, const CColBox& box, CColPoint& colPoint, float& minDistSq) {
    if (!TestSphereBox(sph, box)) return false;

    CVector closest{
        gtaClamp(sph.m_vecCenter.x, box.m_vecMin.x, box.m_vecMax.x),
        gtaClamp(sph.m_vecCenter.y, box.m_vecMin.y, box.m_vecMax.y),
        gtaClamp(sph.m_vecCenter.z, box.m_vecMin.z, box.m_vecMax.z)
    };

    CVector diff = sph.m_vecCenter - closest;
    float distSq = diff.SquaredMagnitude();
    if (distSq > sph.m_fRadius * sph.m_fRadius || distSq >= minDistSq) {
        return false;
    }

    if (distSq < 1e-6f) {
        CalculateColPointInsideBox(box, sph.m_vecCenter, colPoint);
        colPoint.m_fDepth += sph.m_fRadius;
    } else {
        float dist = sqrtf(distSq);
        colPoint.m_vecPoint  = closest;
        colPoint.m_vecNormal = diff / dist;
        colPoint.m_fDepth    = sph.m_fRadius - dist;
    }
    colPoint.m_nSurfaceTypeA = sph.m_nSurface;
    colPoint.m_nSurfaceTypeB = box.m_nSurface;
    minDistSq = distSq;
    return true;
}

GTA_ITCM_FUNC bool ProcessSphereSphere(const CColSphere& s1, const CColSphere& s2, CColPoint& colPoint, float& minDistSq) {
    CVector diff = s1.m_vecCenter - s2.m_vecCenter;
    float distSq = diff.SquaredMagnitude();
    float maxR = s1.m_fRadius + s2.m_fRadius;
    if (distSq > maxR * maxR || distSq >= minDistSq) {
        return false;
    }

    float dist = sqrtf(distSq);
    CVector normal = (dist > 1e-5f) ? (diff / dist) : CVector(0.0f, 0.0f, 1.0f);
    colPoint.m_vecNormal = normal;
    colPoint.m_vecPoint  = s2.m_vecCenter + normal * s2.m_fRadius;
    colPoint.m_fDepth    = maxR - dist;
    colPoint.m_nSurfaceTypeA = s1.m_nSurface;
    colPoint.m_nSurfaceTypeB = s2.m_nSurface;
    minDistSq = distSq;
    return true;
}

/* Slab ray/segment intersection against AABB */
GTA_ITCM_FUNC bool ProcessLineBox(const CColLine& line, const CColBox& box, CColPoint& colPoint, float& minTouchDist) {
    CVector dir = line.m_vecEnd - line.m_vecStart;
    float tmin = 0.0f;
    float tmax = minTouchDist;
    int hitAxis = -1;
    float hitSign = 1.0f;

    for (int i = 0; i < 3; ++i) {
        float d = dir[i];
        float s = line.m_vecStart[i];
        if (fabsf(d) < 1e-6f) {
            if (s < box.m_vecMin[i] || s > box.m_vecMax[i]) return false;
        } else {
            float invD = 1.0f / d;
            float t1 = (box.m_vecMin[i] - s) * invD;
            float t2 = (box.m_vecMax[i] - s) * invD;
            float sign = -1.0f;
            if (t1 > t2) { float tmp = t1; t1 = t2; t2 = tmp; sign = 1.0f; }
            if (t1 > tmin) { tmin = t1; hitAxis = i; hitSign = sign; }
            if (t2 < tmax) { tmax = t2; }
            if (tmin > tmax) return false;
        }
    }

    if (tmin < 0.0f || tmin > minTouchDist) return false;

    minTouchDist = tmin;
    colPoint.m_vecPoint = line.m_vecStart + dir * tmin;
    colPoint.m_vecNormal.Reset();
    if (hitAxis >= 0) colPoint.m_vecNormal[hitAxis] = hitSign;
    else colPoint.m_vecNormal.z = 1.0f;
    colPoint.m_nSurfaceTypeB = box.m_nSurface;
    colPoint.m_fDepth = 0.0f;
    return true;
}

bool ProcessVerticalLine(const CColLine& line, const CMatrix& entityMat, const CColModel& colModel,
                         CColPoint& colPoint, float& maxTouchDist) {
    /* Transform segment into entity local space */
    CColLine localLine(
        entityMat.InverseTransformPoint(line.m_vecStart),
        entityMat.InverseTransformPoint(line.m_vecEnd)
    );

    bool hit = false;
    CColPoint bestLocal{};
    for (uint16_t i = 0; i < colModel.m_nNumBoxes; ++i) {
        if (ProcessLineBox(localLine, colModel.m_pBoxes[i], bestLocal, maxTouchDist)) {
            hit = true;
        }
    }
    if (hit) {
        colPoint = bestLocal;
        colPoint.m_vecPoint  = entityMat.TransformPoint(bestLocal.m_vecPoint);
        colPoint.m_vecNormal = entityMat.TransformVector(bestLocal.m_vecNormal).Normalized();
    }
    return hit;
}

bool ProcessLineOfSight(const CColLine& line, const CMatrix& entityMat, const CColModel& colModel,
                        CColPoint& colPoint, float& maxTouchDist) {
    return ProcessVerticalLine(line, entityMat, colModel, colPoint, maxTouchDist);
}

} // namespace CCollision
