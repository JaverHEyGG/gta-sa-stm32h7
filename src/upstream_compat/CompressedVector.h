#pragma once
/* Upstream CompressedVector.h wrapper adding `inline` to non-PCH helper functions */
#include "extensions/FixedVector.hpp"

using CompressedVector      = FixedVector<int16, 128.0f>;
using CompressedLargeVector = FixedVector<int16, 8.0f>;
using CompressedUnitVector  = FixedVector<int16, 4096.0f>;
using CompressedFxVector    = FixedVector<int16, 32767.0f>;
using CompressedUnitFloat   = FixedFloat<int16, 4096.0f>;

inline auto CompressVector(const CVector& v)               { return CompressedVector{ v }; }
inline auto UncompressVector(const CompressedVector& v)    { return CVector{ v }; }
inline auto CompressLargeVector(const CVector& v)          { return CompressedLargeVector{ v }; }
inline auto UncompressLargeVector(const CompressedLargeVector& v) { return CVector{ v }; }
inline auto CompressUnitVector(const CVector& v)           { return CompressedUnitVector{ v }; }
inline auto UncompressUnitVector(const CompressedUnitVector& v)   { return CVector{ v }; }
inline auto CompressFxVector(const CVector& v)             { return CompressedFxVector{ v }; }
inline auto UncompressFxVector(const CompressedFxVector& v)       { return CVector{ v }; }
