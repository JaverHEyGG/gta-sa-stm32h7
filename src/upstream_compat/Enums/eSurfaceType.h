#pragma once
#include <stdint.h>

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
