import os, re
root = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "upstream", "gta-reversed", "source", "game_sa")
candidates = [
    "Core/Vector.cpp", "Core/Vector2D.cpp", "Core/Matrix.cpp", "Core/Rect.cpp",
    "Core/KeyGen.cpp", "Core/Quaternion.cpp", "General.cpp", "Clock.cpp", "Timer.cpp",
    "cTransmission.cpp", "Collision/Box.cpp", "Collision/Sphere.cpp",
    "Collision/BoundingBox.cpp", "Collision/ColSphere.cpp", "Collision/ColBox.cpp",
    "Collision/ColLine.cpp", "Collision/ColPoint.cpp", "Collision/ColTriangle.cpp",
    "Collision/ColTrianglePlane.cpp", "TimeCycle.cpp", "Weather.cpp", "ColourSet.cpp",
    "Core/OctTreeBase.cpp", "SurfaceInfos_c.cpp", "Curves.cpp", "CompressedVector.cpp",
    "CompressedVector2D.cpp", "FixedFloat.cpp", "FixedVector.cpp"
]
for rel in candidates:
    p = os.path.join(root, rel)
    if not os.path.isfile(p):
        continue
    txt = open(p, "r", encoding="utf-8", errors="ignore").read()
    lines = txt.count("\n") + 1
    x86 = len(re.findall(r"plugin::Call|__thiscall|__cdecl|__stdcall", txt))
    srefs = len(re.findall(r"StaticRef<", txt))
    print(f"{rel:34s} lines={lines:4d} x86_calls={x86:2d} StaticRefs={srefs:2d}")
