#pragma once
/* ============================================================================
 * Ported from gta-reversed/source/game_sa/Entity/Placeable.h & Entity.h
 * ============================================================================ */
#include "game_sa/Core/Matrix.h"
#include "game_sa/Collision/Collision.h"

enum eEntityType : uint8_t {
    ENTITY_TYPE_NOTHING  = 0,
    ENTITY_TYPE_BUILDING = 1,
    ENTITY_TYPE_VEHICLE  = 2,
    ENTITY_TYPE_PED      = 3,
    ENTITY_TYPE_OBJECT   = 4,
    ENTITY_TYPE_DUMMY    = 5
};

enum eEntityStatus : uint8_t {
    STATUS_PLAYER               = 0,
    STATUS_PLAYER_PLAYBACKFROMBUFFER = 1,
    STATUS_SIMPLE               = 2,
    STATUS_PHYSICS              = 3,
    STATUS_ABANDONED            = 4,
    STATUS_WRECKED              = 5,
    STATUS_TRAIN_MOVING         = 6,
    STATUS_PLAYER_DISABLED      = 10,
    STATUS_GHOST                = 11
};

class CEntity {
public:
    CMatrix       m_matrix;
    uint16_t      m_nModelIndex = 0;
    eEntityType   m_nType       = ENTITY_TYPE_NOTHING;
    eEntityStatus m_nStatus     = STATUS_SIMPLE;
    bool          m_bUsesCollision = true;
    bool          m_bIsVisible     = true;
    bool          m_bHasHitWall    = false;
    bool          m_bIsInSafePos   = true;
    RwRGBA        m_colorTint   {255, 255, 255, 255};
    bool          m_bUseTint    = false;

    CMatrix&       GetMatrix()             { return m_matrix; }
    const CMatrix& GetMatrix() const       { return m_matrix; }
    CVector&       GetPosition()           { return m_matrix.GetPosition(); }
    const CVector& GetPosition() const     { return m_matrix.GetPosition(); }
    CVector&       GetRight()              { return m_matrix.GetRight(); }
    const CVector& GetRight() const        { return m_matrix.GetRight(); }
    CVector&       GetForward()            { return m_matrix.GetForward(); }
    const CVector& GetForward() const      { return m_matrix.GetForward(); }
    CVector&       GetUp()                 { return m_matrix.GetUp(); }
    const CVector& GetUp() const           { return m_matrix.GetUp(); }

    float GetHeading() const { return m_matrix.GetForward().Heading(); }
    void  SetHeading(float rad) { m_matrix.SetRotateZOnly(rad); }
    void  SetPosn(const CVector& pos) { m_matrix.SetTranslateOnly(pos); }

    bool GetIsTypeBuilding() const { return m_nType == ENTITY_TYPE_BUILDING; }
    bool GetIsTypeVehicle()  const { return m_nType == ENTITY_TYPE_VEHICLE; }
    bool GetIsTypePed()      const { return m_nType == ENTITY_TYPE_PED; }
    bool GetIsTypeObject()   const { return m_nType == ENTITY_TYPE_OBJECT; }
};

class CBuilding : public CEntity {
public:
    CBuilding() {
        m_nType = ENTITY_TYPE_BUILDING;
        m_nStatus = STATUS_SIMPLE;
    }
};
