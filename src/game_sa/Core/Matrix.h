#pragma once
/* ============================================================================
 * Ported from gta-reversed/source/game_sa/Core/Matrix.h
 * Exact GTA:SA 3x4 orthogonal matrix layout: right (X), forward (Y), up (Z), pos
 * ============================================================================ */
#include "Vector.h"

class CMatrix {
public:
    CVector  m_right   {1.0f, 0.0f, 0.0f};
    uint32_t flags     {0};
    CVector  m_forward {0.0f, 1.0f, 0.0f};
    uint32_t pad1      {0};
    CVector  m_up      {0.0f, 0.0f, 1.0f};
    uint32_t pad2      {0};
    CVector  m_pos     {0.0f, 0.0f, 0.0f};
    uint32_t pad3      {0};

    constexpr CMatrix() = default;
    constexpr CMatrix(const CVector& pos, const CVector& right, const CVector& fwd, const CVector& up)
        : m_right(right), m_forward(fwd), m_up(up), m_pos(pos) {}

    static CMatrix Unity() {
        CMatrix m;
        m.SetUnity();
        return m;
    }

    CVector&       GetRight()          { return m_right; }
    const CVector& GetRight() const    { return m_right; }
    CVector&       GetForward()        { return m_forward; }
    const CVector& GetForward() const  { return m_forward; }
    CVector&       GetUp()             { return m_up; }
    const CVector& GetUp() const       { return m_up; }
    CVector&       GetPosition()       { return m_pos; }
    const CVector& GetPosition() const { return m_pos; }

    void SetUnity() {
        m_right.Set(1.0f, 0.0f, 0.0f);
        m_forward.Set(0.0f, 1.0f, 0.0f);
        m_up.Set(0.0f, 0.0f, 1.0f);
        m_pos.Set(0.0f, 0.0f, 0.0f);
    }

    void ResetOrientation() {
        m_right.Set(1.0f, 0.0f, 0.0f);
        m_forward.Set(0.0f, 1.0f, 0.0f);
        m_up.Set(0.0f, 0.0f, 1.0f);
    }

    void SetTranslateOnly(const CVector& pos) { m_pos = pos; }
    void SetTranslate(const CVector& pos) { ResetOrientation(); m_pos = pos; }

    /* Exact GTA:SA right-handed Z rotation (0x59B120): Heading=0 => +Y, +PI/2 => -X */
    void SetRotateZOnly(float angle) {
        float c = cosf(angle), s = sinf(angle);
        m_right.Set(c, s, 0.0f);
        m_forward.Set(-s, c, 0.0f);
        m_up.Set(0.0f, 0.0f, 1.0f);
    }

    void SetRotateZ(float angle) {
        SetRotateZOnly(angle);
        m_pos.Reset();
    }

    void SetRotateXOnly(float angle) {
        float c = cosf(angle), s = sinf(angle);
        m_right.Set(1.0f, 0.0f, 0.0f);
        m_forward.Set(0.0f, c, s);
        m_up.Set(0.0f, -s, c);
    }

    void SetRotateYOnly(float angle) {
        float c = cosf(angle), s = sinf(angle);
        m_right.Set(c, 0.0f, -s);
        m_forward.Set(0.0f, 1.0f, 0.0f);
        m_up.Set(s, 0.0f, c);
    }

    void RotateZ(float angle) {
        float c = cosf(angle), s = sinf(angle);
        auto rotVec = [&](CVector& v) {
            float nx = v.x * c - v.y * s;
            float ny = v.x * s + v.y * c;
            v.x = nx; v.y = ny;
        };
        rotVec(m_right);
        rotVec(m_forward);
        rotVec(m_up);
    }

    /* Exact gta-reversed CMatrix::Reorthogonalise (0x59B6A0) */
    void Reorthogonalise() {
        CVector vecCross = CrossProduct(m_right, m_forward);
        vecCross.Normalise();
        CVector vecCross2 = CrossProduct(m_forward, vecCross);
        vecCross2.Normalise();
        CVector vecCross3 = CrossProduct(vecCross, vecCross2);
        m_right   = vecCross2;
        m_forward = vecCross3;
        m_up      = vecCross;
    }

    /* Exact gta-reversed CMatrix::ForceUpVector (0x59B7E0) */
    void ForceUpVector(const CVector& vecUp) {
        m_right   = CrossProduct(m_forward, vecUp).Normalized();
        m_forward = CrossProduct(vecUp, m_right).Normalized();
        m_up      = vecUp;
    }

    CVector TransformVector(const CVector& v) const {
        return v.x * m_right + v.y * m_forward + v.z * m_up;
    }

    CVector TransformPoint(const CVector& pt) const {
        return TransformVector(pt) + m_pos;
    }

    CVector InverseTransformVector(const CVector& v) const {
        return { m_right.Dot(v), m_forward.Dot(v), m_up.Dot(v) };
    }

    CVector InverseTransformPoint(const CVector& pt) const {
        return InverseTransformVector(pt - m_pos);
    }

    void CopyToRwMatrix(RwMatrix* rw) const {
        rw->right = m_right;
        rw->up    = m_forward;
        rw->at    = m_up;
        rw->pos   = m_pos;
    }
};
