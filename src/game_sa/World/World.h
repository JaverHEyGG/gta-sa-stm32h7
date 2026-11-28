#pragma once
/* ============================================================================
 * Ported from gta-reversed/source/game_sa/World.h
 * Grove Street (Ganton, Los Santos) World Pools, Spatial Queries & Rendering
 * ============================================================================ */
#include "game_sa/Core/Pool.h"
#include "game_sa/Entity/Entity.h"
#include "game_sa/Entity/Vehicle.h"
#include "game_sa/Entity/Ped.h"
#include "rwcore.h"

class CWorld {
public:
    static constexpr size_t MAX_BUILDINGS = 256;
    static constexpr size_t MAX_VEHICLES  = 12;
    static constexpr size_t MAX_PEDS      = 12;

    static void Initialise();
    static void BuildGroveStreetMap();
    static void Process();
    static void Render(const RwCamera& cam, const RwRenderLighting& lighting);

    static CBuilding* AddBuilding(uint16_t modelId, const CVector& pos, float headingRad,
                                  RwRGBA tint = {255,255,255,255}, bool useTint = false);
    static CBuilding* AddBuildingMatrix(uint16_t modelId, const CMatrix& mat);
    static CVehicle*  AddVehicle(eVehicleHandlingId handlingId, uint16_t modelId,
                                 const CVector& pos, float headingRad, RwRGBA primaryCol);
    static CPed*      AddPed(bool isPlayer, uint16_t modelId,
                             const CVector& pos, float headingRad, RwRGBA shirtCol);

    static CPed*      FindPlayerPed();
    static CVehicle*  FindPlayerVehicle();
    static CVehicle*  FindNearestVehicle(const CVector& pos, float maxRadius);

    /* Exact GTA:SA World collision queries */
    static float      FindGroundZForCoord(float x, float y);
    static void       ResolveEntityBuildingCollisions(CPhysical& phys, float radius);
    static CEntity*   ProcessLineOfSight(const CVector& start, const CVector& end,
                                         CColPoint& outCol, const CEntity* ignoreEnt = nullptr);

    /* Read-only access for HUD radar & telemetry */
    static const CPool<CBuilding, MAX_BUILDINGS>& GetBuildingPool();
    static const CPool<CVehicle,  MAX_VEHICLES>&  GetVehiclePool();
    static const CPool<CPed,      MAX_PEDS>&      GetPedPool();
    static const char* GetCurrentZoneName(const CVector& pos);
};
