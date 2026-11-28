/* ============================================================================
 * Ported from gta-reversed/source/game_sa/World.cpp
 * Grove Street (Ganton, Los Santos) layout, physics orchestration & rendering
 * ============================================================================ */
#include "World.h"
#include "ModelInfo.h"
#include "TimeCycle.h"
#include "rw_rasterizer.h"
#include "stm32h7_hal.h"

/* Place expanded building pool in 64 MB SDRAM, dynamic vehicles/peds in fast D1 AXI SRAM */
GTA_SDRAM  static CPool<CBuilding, CWorld::MAX_BUILDINGS> s_buildings;
GTA_RAM_D1 static CPool<CVehicle,  CWorld::MAX_VEHICLES>  s_vehicles;
GTA_RAM_D1 static CPool<CPed,      CWorld::MAX_PEDS>      s_peds;
static CPed* s_playerPed = nullptr;

void CWorld::Initialise() {
    s_buildings.Clear();
    s_vehicles.Clear();
    s_peds.Clear();
    s_playerPed = nullptr;
    BuildGroveStreetMap();
}

CBuilding* CWorld::AddBuilding(uint16_t modelId, const CVector& pos, float headingRad,
                               RwRGBA tint, bool useTint) {
    CBuilding* b = s_buildings.New();
    if (!b) return nullptr;
    b->m_nType = ENTITY_TYPE_BUILDING;
    b->m_nModelIndex = modelId;
    b->m_matrix.SetRotateZ(headingRad);
    b->m_matrix.SetTranslateOnly(pos);
    b->m_colorTint = tint;
    b->m_bUseTint = useTint;
    return b;
}

CBuilding* CWorld::AddBuildingMatrix(uint16_t modelId, const CMatrix& mat) {
    CBuilding* b = s_buildings.New();
    if (!b) return nullptr;
    b->m_nType = ENTITY_TYPE_BUILDING;
    b->m_nModelIndex = modelId;
    b->m_matrix = mat;
    b->m_colorTint = {255, 255, 255, 255};
    b->m_bUseTint = false;
    return b;
}

CVehicle* CWorld::AddVehicle(eVehicleHandlingId handlingId, uint16_t modelId,
                             const CVector& pos, float headingRad, RwRGBA primaryCol) {
    CVehicle* v = s_vehicles.New();
    if (!v) return nullptr;
    v->Init(handlingId, modelId, pos, headingRad, primaryCol);
    return v;
}

CPed* CWorld::AddPed(bool isPlayer, uint16_t modelId,
                     const CVector& pos, float headingRad, RwRGBA shirtCol) {
    CPed* p = s_peds.New();
    if (!p) return nullptr;
    p->Init(isPlayer, modelId, pos, headingRad, shirtCol);
    if (isPlayer) s_playerPed = p;
    return p;
}

/* ============================================================================
 * Authentic Grove Street Cul-de-Sac (Ganton, Los Santos) Scene Layout
 * Origin (0,0,0) = center of Grove Street cul-de-sac ring
 * ============================================================================ */
void CWorld::BuildGroveStreetMap() {
    /* 1. Ground terrain: grass base + Grove St cul-de-sac ring + avenue heading West (-X) */
    AddBuilding(MODEL_GROUND_GRASS,    {0.0f, 0.0f, 0.0f}, 0.0f);
    AddBuilding(MODEL_GROUND_SIDEWALK, {0.0f, 0.0f, 0.0f}, 0.0f);
    /* Grove Street main boulevard running continuously West from cul-de-sac under Ganton Bridge! */
    AddBuilding(MODEL_GROUND_ROAD,     {-45.0f, 0.0f, 0.0f}, GTA_HALF_PI);
    /* Cross street (Ganton Ave) under the overpass bridge */
    AddBuilding(MODEL_GROUND_ROAD,     {-42.0f, 15.0f, 0.0f}, 0.0f);
    /* Concrete driveway into CJ's Johnson House save-garage! */
    AddBuilding(MODEL_DRIVEWAY,        {7.8f, 19.5f, 0.0f}, 0.0f);

    /* 2. Iconic Houses around the Grove Street Cul-de-Sac */
    /* CJ's Johnson House (North side of cul-de-sac, facing South toward the ring!) */
    AddBuilding(MODEL_JOHNSON_HOUSE, { 0.0f,  25.5f, 0.0f}, 0.0f);
    /* Sweet's House (West-North beside Johnson House, warm mint/tan siding) */
    AddBuilding(MODEL_GROVE_HOUSE,   {-15.5f, 22.0f, 0.0f}, 0.35f, {205, 224, 198, 255}, true);
    /* Ryder's House (East-North beside Johnson House, cream/ochre siding) */
    AddBuilding(MODEL_GROVE_HOUSE,   { 16.0f, 20.5f, 0.0f}, -0.45f, {235, 212, 178, 255}, true);
    /* East cul-de-sac house */
    AddBuilding(MODEL_GROVE_HOUSE,   { 25.0f,  2.0f, 0.0f}, -GTA_HALF_PI, {218, 196, 176, 255}, true);
    /* South-East cul-de-sac house (Denise/OG Loc side) */
    AddBuilding(MODEL_GROVE_HOUSE,   { 17.0f, -19.5f, 0.0f}, -2.4f, {226, 206, 185, 255}, true);
    /* South cul-de-sac house */
    AddBuilding(MODEL_GROVE_HOUSE,   { -2.0f, -24.5f, 0.0f}, GTA_PI, {212, 200, 182, 255}, true);
    /* South-West bungalow along Grove Street */
    AddBuilding(MODEL_GROVE_HOUSE,   {-22.0f, -15.5f, 0.0f}, GTA_PI, {232, 202, 174, 255}, true);

    /* 3. Iconic Ganton Concrete Overpass Bridge spanning Grove Street to the West */
    AddBuilding(MODEL_BRIDGE_OVERPASS, {-31.0f, 0.0f, 0.0f}, GTA_HALF_PI);

    /* 4. Ganton Cinderblock Garden Walls */
    AddBuilding(MODEL_GARDEN_WALL, {-9.5f,  19.5f, 0.0f}, 0.25f);
    AddBuilding(MODEL_GARDEN_WALL, { 11.5f, 18.0f, 0.0f}, -0.35f);
    AddBuilding(MODEL_GARDEN_WALL, { 21.5f, -9.5f, 0.0f}, -1.95f);

    /* 5. Tall Los Santos California Palm Trees framing the cul-de-sac & skyline! */
    AddBuilding(MODEL_PALM_TREE, { -5.2f,  2.2f, 0.1f}, 0.0f);   /* Cul-de-sac island palm (framed left!) */
    AddBuilding(MODEL_PALM_TREE, { -9.5f, 15.5f, 0.0f}, 0.8f);
    AddBuilding(MODEL_PALM_TREE, { 12.2f, 14.0f, 0.0f}, 1.7f);
    AddBuilding(MODEL_PALM_TREE, { 19.8f, -5.5f, 0.0f}, 2.4f);
    AddBuilding(MODEL_PALM_TREE, {  7.5f,-18.8f, 0.0f}, 0.4f);
    AddBuilding(MODEL_PALM_TREE, {-17.0f,-11.0f, 0.0f}, 1.2f);
    AddBuilding(MODEL_PALM_TREE, {-22.0f, 12.0f, 0.0f}, 2.1f);
    AddBuilding(MODEL_PALM_TREE, {-48.0f, 11.5f, 0.0f}, 0.5f);
    AddBuilding(MODEL_PALM_TREE, {-48.0f,-11.5f, 0.0f}, 1.9f);

    /* 6. Los Santos Street Lamps */
    AddBuilding(MODEL_STREET_LAMP, {  0.0f, 17.5f, 0.0f}, -GTA_HALF_PI);
    AddBuilding(MODEL_STREET_LAMP, { 17.5f,  0.0f, 0.0f}, GTA_PI);
    AddBuilding(MODEL_STREET_LAMP, {-18.0f,  6.2f, 0.0f}, -GTA_HALF_PI);
    AddBuilding(MODEL_STREET_LAMP, {-18.0f, -6.2f, 0.0f},  GTA_HALF_PI);

    /* 7. Spawn CJ (Player) right at Grove Street cul-de-sac facing Johnson House & Sweet's Greenwood! */
    AddPed(true, MODEL_PED_CJ, {0.0f, -8.5f, 1.05f}, 0.0f, {245, 245, 245, 255});
}

void CWorld::Process() {
    /* 1. Process Peds (Player + Grove Street NPCs) */
    for (size_t i = 0; i < s_peds.GetSize(); ++i) {
        CPed* ped = s_peds.GetAt(i);
        if (!ped) continue;
        if (ped->m_bIsPlayer) ped->ProcessPlayerControl();
        else                  ped->ProcessNpcAI();
        ped->ProcessPhysics();
    }

    /* 2. Process Vehicles (4-wheel suspension + transmission + AI traffic) */
    for (size_t i = 0; i < s_vehicles.GetSize(); ++i) {
        CVehicle* v = s_vehicles.GetAt(i);
        if (!v) continue;
        v->ProcessControl();
        v->ProcessPhysics();
    }

    /* 3. Vehicle-vs-Vehicle elastic collision resolution */
    for (size_t i = 0; i < s_vehicles.GetSize(); ++i) {
        CVehicle* a = s_vehicles.GetAt(i);
        if (!a) continue;
        for (size_t j = i + 1; j < s_vehicles.GetSize(); ++j) {
            CVehicle* b = s_vehicles.GetAt(j);
            if (!b) continue;
            CColPoint cp{};
            float minDistSq = 1e9f;
            CColSphere sA(a->GetPosition(), 1.65f, SURFACE_METAL);
            CColSphere sB(b->GetPosition(), 1.65f, SURFACE_METAL);
            if (CCollision::ProcessSphereSphere(sA, sB, cp, minDistSq)) {
                CVector push = cp.m_vecNormal * (cp.m_fDepth * 0.52f);
                a->GetPosition() += push;
                b->GetPosition() -= push;
                float dmg = 0.0f;
                a->ApplyCollision(b, cp, dmg);
                cp.m_vecNormal = -cp.m_vecNormal;
                b->ApplyCollision(a, cp, dmg);
            }
        }
    }
}

void CWorld::Render(const RwCamera& cam, const RwRenderLighting& lighting) {
    RwMatrix rwMat{};

    /* 1. Render Buildings & Terrain */
    for (size_t i = 0; i < s_buildings.GetSize(); ++i) {
        const CBuilding* b = s_buildings.GetAt(i);
        if (!b || !b->m_bIsVisible) continue;
        const CBaseModelInfo* mi = CModelInfo::GetModelInfo(b->m_nModelIndex);
        if (!mi) continue;
        b->GetMatrix().CopyToRwMatrix(&rwMat);
        rw::RenderGeometry(mi->geometry, rwMat, cam, lighting, b->m_bUseTint ? &b->m_colorTint : nullptr);
    }

    /* 2. Render Vehicles + Ground Drop Shadows */
    for (size_t i = 0; i < s_vehicles.GetSize(); ++i) {
        const CVehicle* v = s_vehicles.GetAt(i);
        if (!v || !v->m_bIsVisible) continue;
        const CBaseModelInfo* mi = CModelInfo::GetModelInfo(v->m_nModelIndex);
        if (!mi) continue;
        /* Soft dark drop shadow quad underneath vehicle */
        float gz = FindGroundZForCoord(v->GetPosition().x, v->GetPosition().y) + 0.13f;
        CVector c = v->GetPosition(); c.z = gz;
        CVector r = v->GetRight() * 1.05f;
        CVector f = v->GetForward() * 2.35f;
        rw::RenderWorldQuad(c - r - f, c + r - f, c + r + f, c - r + f, {20, 22, 24, 255}, cam, lighting, false);

        v->GetMatrix().CopyToRwMatrix(&rwMat);
        rw::RenderGeometry(mi->geometry, rwMat, cam, lighting, &v->m_primaryColor);
    }

    /* 3. Render Peds (skip rendering CJ mesh if inside car or 1st-person) */
    for (size_t i = 0; i < s_peds.GetSize(); ++i) {
        const CPed* p = s_peds.GetAt(i);
        if (!p || !p->m_bIsVisible || p->m_bInVehicle) continue;
        const CBaseModelInfo* mi = CModelInfo::GetModelInfo(p->m_nModelIndex);
        if (!mi) continue;
        CMatrix animMat = p->GetMatrix();
        /* Subtle vertical walk bobbing like GTA:SA */
        if (p->m_fMovingSpeed > 0.01f) {
            animMat.GetPosition().z += fabsf(sinf(p->m_fWalkAnimPhase)) * 0.06f;
        }
        animMat.CopyToRwMatrix(&rwMat);
        rw::RenderGeometry(mi->geometry, rwMat, cam, lighting, &p->m_colorTint);
    }
}

CPed* CWorld::FindPlayerPed() { return s_playerPed; }
CVehicle* CWorld::FindPlayerVehicle() {
    return (s_playerPed && s_playerPed->m_bInVehicle) ? s_playerPed->m_pVehicle : nullptr;
}

CVehicle* CWorld::FindNearestVehicle(const CVector& pos, float maxRadius) {
    CVehicle* best = nullptr;
    float bestDistSq = maxRadius * maxRadius;
    for (size_t i = 0; i < s_vehicles.GetSize(); ++i) {
        CVehicle* v = s_vehicles.GetAt(i);
        if (!v) continue;
        float d2 = DistanceBetweenPointsSquared2D(pos, v->GetPosition());
        if (d2 < bestDistSq) {
            bestDistSq = d2;
            best = v;
        }
    }
    return best;
}

float CWorld::FindGroundZForCoord(float x, float y) {
    /* Raised grass center island of Grove Street cul-de-sac (r < 6.4m) */
    float r2 = x * x + y * y;
    if (r2 < 6.4f * 6.4f) return 0.12f;
    if (r2 >= 16.5f * 16.5f && r2 <= 19.6f * 19.6f) return 0.09f;
    return 0.03f;
}

void CWorld::ResolveEntityBuildingCollisions(CPhysical& phys, float radius) {
    CColSphere sph(phys.GetPosition(), radius, SURFACE_DEFAULT);
    for (size_t i = 0; i < s_buildings.GetSize(); ++i) {
        const CBuilding* b = s_buildings.GetAt(i);
        if (!b || !b->m_bUsesCollision) continue;
        const CBaseModelInfo* mi = CModelInfo::GetModelInfo(b->m_nModelIndex);
        if (!mi || mi->colModel.m_nNumBoxes == 0) continue;

        /* Coarse sphere reject */
        float maxD = mi->colModel.m_boundSphere.m_fRadius + radius + 1.0f;
        if ((phys.GetPosition() - b->GetPosition()).SquaredMagnitude() > maxD * maxD) continue;

        /* Transform sphere center into building local space */
        CColSphere localSph(b->GetMatrix().InverseTransformPoint(phys.GetPosition()), radius);
        for (uint16_t k = 0; k < mi->colModel.m_nNumBoxes; ++k) {
            CColPoint cp{};
            float minDistSq = 1e9f;
            if (CCollision::ProcessSphereBox(localSph, mi->colModel.m_pBoxes[k], cp, minDistSq)) {
                cp.m_vecNormal = b->GetMatrix().TransformVector(cp.m_vecNormal).Normalized();
                cp.m_vecPoint  = b->GetMatrix().TransformPoint(cp.m_vecPoint);
                /* Push entity out of penetration & apply GTA:SA collision impulse */
                phys.GetPosition() += cp.m_vecNormal * (cp.m_fDepth + 0.01f);
                phys.m_bHasHitWall = true;
                float dmg = 0.0f;
                phys.ApplyCollision(const_cast<CBuilding*>(b), cp, dmg);
                localSph.m_vecCenter = b->GetMatrix().InverseTransformPoint(phys.GetPosition());
            }
        }
    }

    /* Keep entities within Ganton streaming neighborhood bounds [-75..+50] */
    phys.GetPosition().x = gtaClamp(phys.GetPosition().x, -72.0f, 45.0f);
    phys.GetPosition().y = gtaClamp(phys.GetPosition().y, -56.0f, 56.0f);
}

CEntity* CWorld::ProcessLineOfSight(const CVector& start, const CVector& end,
                                    CColPoint& outCol, const CEntity* ignoreEnt) {
    CColLine line(start, end);
    float bestT = 1.0f;
    CEntity* hitEntity = nullptr;

    auto testEntity = [&](CEntity* ent) {
        if (!ent || ent == ignoreEnt || !ent->m_bUsesCollision) return;
        const CBaseModelInfo* mi = CModelInfo::GetModelInfo(ent->m_nModelIndex);
        if (!mi || mi->colModel.m_nNumBoxes == 0) return;
        CColPoint cp{};
        if (CCollision::ProcessLineOfSight(line, ent->GetMatrix(), mi->colModel, cp, bestT)) {
            outCol = cp;
            hitEntity = ent;
        }
    };

    for (size_t i = 0; i < s_buildings.GetSize(); ++i) testEntity(s_buildings.GetAt(i));
    for (size_t i = 0; i < s_vehicles.GetSize(); ++i)  testEntity(s_vehicles.GetAt(i));
    for (size_t i = 0; i < s_peds.GetSize(); ++i) {
        CPed* p = s_peds.GetAt(i);
        if (p && !p->m_bInVehicle) testEntity(p);
    }
    return hitEntity;
}

const CPool<CBuilding, CWorld::MAX_BUILDINGS>& CWorld::GetBuildingPool() { return s_buildings; }
const CPool<CVehicle,  CWorld::MAX_VEHICLES>&  CWorld::GetVehiclePool()  { return s_vehicles; }
const CPool<CPed,      CWorld::MAX_PEDS>&      CWorld::GetPedPool()      { return s_peds; }

const char* CWorld::GetCurrentZoneName(const CVector& pos) {
    if (pos.x > -24.0f && pos.y > -28.0f && pos.y < 32.0f) return "GROVE STREET";
    if (pos.x <= -24.0f && pos.x > -42.0f) return "GANTON BRIDGE";
    return "GANTON";
}
