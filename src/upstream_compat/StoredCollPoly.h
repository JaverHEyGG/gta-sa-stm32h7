#pragma once
#include "Vector.h"
#include "ColPoint.h"

struct CStoredCollPoly {
    CVector      verts[3];
    bool         valid;
    tColLighting ligthing;
};
