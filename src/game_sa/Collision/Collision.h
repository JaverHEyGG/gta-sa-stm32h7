#pragma once
/* ============================================================================
 * Ported from gta-reversed/source/game_sa/Collision/
 * Exact GTA:SA CColPoint, CColSphere, CColBox, CColLine, CColModel & CCollision
 * ============================================================================ */
#include "game_sa/Core/Vector.h"
#include "game_sa/Core/Matrix.h"

enum eSurfaceType : uint8_t {
    SURFACE_DEFAULT    = 0,
    SURFACE_TARMAC     = 1,
    SURFACE_GRASS      = 2,
    SURFACE_CONCRETE   = 3,
    SURFACE_WOOD       = 4,
    SURFACE_METAL      = 5,
    SURFACE_WATER      = 6,
    SURFACE_WHEELBASE  = 13
};

struct CColPoint {
    CVector      m_vecPoint;
    CVector      m_vecNormal;
    eSurfaceType m_nSurfaceTypeA = SURFACE_DEFAULT;
    uint8_t      m_nPieceTypeA   = 0;
    eSurfaceType m_nSurfaceTypeB = SURFACE_DEFAULT;
    uint8_t      m_nPieceTypeB   = 0;
    float        m_fDepth        = 0.0f;
};

struct CColSphere : public CSphere {
    eSurfaceType m_nSurface = SURFACE_DEFAULT;
    uint8_t      m_nPiece   = 0;
    constexpr CColSphere() = default;
    constexpr CColSphere(const CVector& c, float r, eSurfaceType s = SURFACE_DEFAULT)
        : CSphere(c, r), m_nSurface(s) {}
};

struct CColBox : public CBox {
    eSurfaceType m_nSurface = SURFACE_DEFAULT;
    uint8_t      m_nPiece   = 0;
    constexpr CColBox() = default;
    constexpr CColBox(const CVector& mn, const CVector& mx, eSurfaceType s = SURFACE_DEFAULT)
        : CBox(mn, mx), m_nSurface(s) {}
};

struct CColLine {
    CVector m_vecStart;
    CVector m_vecEnd;
    constexpr CColLine() = default;
    constexpr CColLine(const CVector& s, const CVector& e) : m_vecStart(s), m_vecEnd(e) {}
};

struct CColModel {
    CBox              m_boundBox;
    CSphere           m_boundSphere;
    const CColBox*    m_pBoxes    = nullptr;
    const CColSphere* m_pSpheres  = nullptr;
    uint16_t          m_nNumBoxes   = 0;
    uint16_t          m_nNumSpheres = 0;
};

namespace CCollision {

/* Exact gta-reversed 0x411E70 */
bool TestSphereSphere(const CColSphere& s1, const CColSphere& s2);

/* Exact gta-reversed 0x4120C0 */
bool TestSphereBox(const CSphere& sph, const CBox& box);

/* Exact gta-reversed 0x412130 + CalculateColPointInsideBox 0x411EC0 */
bool ProcessSphereBox(const CColSphere& sph, const CColBox& box, CColPoint& colPoint, float& minDistSq);

/* Exact gta-reversed sphere-vs-sphere contact point + penetration depth */
bool ProcessSphereSphere(const CColSphere& s1, const CColSphere& s2, CColPoint& colPoint, float& minDistSq);

/* Ray/segment against AABB (used for suspension rays, ground snapping, camera pullback & weapons) */
bool ProcessLineBox(const CColLine& line, const CColBox& box, CColPoint& colPoint, float& minTouchDist);

/* Vertical line downward test against an entity's CColModel in world space */
bool ProcessVerticalLine(const CColLine& line, const CMatrix& entityMat, const CColModel& colModel,
                         CColPoint& colPoint, float& maxTouchDist);

/* General 3D segment test against an entity's CColModel in world space */
bool ProcessLineOfSight(const CColLine& line, const CMatrix& entityMat, const CColModel& colModel,
                        CColPoint& colPoint, float& maxTouchDist);

} // namespace CCollision
