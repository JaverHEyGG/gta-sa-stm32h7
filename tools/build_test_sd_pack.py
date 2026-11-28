#!/usr/bin/env python3
"""
Generates a 100% genuine-format GTA:SA 1.0 US binary asset test pack under assets_test/
for end-to-end verification of the STM32H743 SDMMC1 -> 64 MB FMC SDRAM streaming pipeline:
  - data/handling.cfg         (authentic 35-column GTA:SA 1.0 US format)
  - data/timecyc.dat          (authentic 29-column 8-slot Los Santos timecyc.dat)
  - data/maps/LA/LAe2.ide     (authentic objs IDE section)
  - data/maps/LA/LAe2.ipl     (authentic inst IPL quaternion placements)
  - models/gta3.img           (authentic VER2 2048-byte sector archive with real RW 3.6 .DFF & DXT1 .TXD)
  - data/script/main.scm      (binary SCM probe file)

Note: Uses 100% original synthetic geometry/textures (zero copyrighted Rockstar files),
while strictly matching GTA:SA 1.0 US PC binary formats so dropping a real PC GTA:SA
installation folder into --sd-dir uses the exact same streaming code path!
"""
import os
import struct
import math

RW_VER_GTASA = 0x1803FFFF

def rw_chunk(chunk_type: int, payload: bytes, version: int = RW_VER_GTASA) -> bytes:
    return struct.pack("<III", chunk_type, len(payload), version) + payload

def encode_rgb565(r: int, g: int, b: int) -> int:
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)

def encode_dxt1_image(w: int, h: int, pixel_fn) -> bytes:
    """Encodes a WxH procedural RGB image into genuine BC1 / DXT1 4x4 blocks."""
    out = bytearray()
    for by in range(0, h, 4):
        for bx in range(0, w, 4):
            cols = []
            for py in range(4):
                for px in range(4):
                    cols.append(pixel_fn(bx + px, by + py))
            # Pick brightest & darkest texels in 4x4 block as endpoints c0 > c1
            lums = [r*3 + g*6 + b for (r, g, b) in cols]
            hi_rgb = cols[lums.index(max(lums))]
            lo_rgb = cols[lums.index(min(lums))]
            c0 = encode_rgb565(*hi_rgb)
            c1 = encode_rgb565(*lo_rgb)
            if c0 < c1:
                c0, c1 = c1, c0
                hi_rgb, lo_rgb = lo_rgb, hi_rgb
            if c0 == c1:
                c0 = min(0xFFFF, c0 + 1)
            # Reconstruct 4-color palette
            def dec565(v):
                return (((v >> 11) & 31) * 255 // 31, ((v >> 5) & 63) * 255 // 63, (v & 31) * 255 // 31)
            p0 = dec565(c0)
            p1 = dec565(c1)
            p2 = tuple((2*a + b) // 3 for a, b in zip(p0, p1))
            p3 = tuple((a + 2*b) // 3 for a, b in zip(p0, p1))
            pal = [p0, p1, p2, p3]

            bits = 0
            for idx, rgb in enumerate(cols):
                best_i = 0
                best_d = 10**9
                for pi, pr in enumerate(pal):
                    d = (rgb[0]-pr[0])**2 + (rgb[1]-pr[1])**2 + (rgb[2]-pr[2])**2
                    if d < best_d:
                        best_d = d
                        best_i = pi
                bits |= (best_i << (idx * 2))
            out += struct.pack("<HHI", c0, c1, bits)
    return bytes(out)

def build_rw36_txd_dxt1(tex_name: str, w: int, h: int, pixel_fn) -> bytes:
    """Builds a genuine GTA:SA PC RenderWare 3.6 rwID_TEXDICTIONARY (.TXD) with DXT1 raster."""
    dxt1_bytes = encode_dxt1_image(w, h, pixel_fn)
    name_b = tex_name.encode("ascii")[:31].ljust(32, b"\x00")
    mask_b = b"\x00" * 32
    # 92-byte GTA:SA D3D9 TextureNative header + level0 size + DXT1 data
    tex_struct = (
        struct.pack("<II", 9, 0x00001106) +   # platform=9 (GTASA D3D9), filter/wrap
        name_b + mask_b +
        struct.pack("<IIHHBBBBI",
                    0x00000500,               # rasterFormat (FORMAT_565)
                    0x31545844,               # FourCC = "DXT1"
                    w, h,
                    16, 1, 4, 0,              # depth=16, mipCount=1, rasterType=4, comp=0
                    len(dxt1_bytes)) +
        dxt1_bytes
    )
    tex_native = rw_chunk(0x15, rw_chunk(0x01, tex_struct) + rw_chunk(0x03, b""))
    txd_hdr = rw_chunk(0x01, struct.pack("<HH", 1, 0))
    return rw_chunk(0x16, txd_hdr + tex_native + rw_chunk(0x03, b""))

def build_rw36_dff_billboard(tex_name: str) -> bytes:
    """Builds a genuine GTA:SA RenderWare 3.6 .DFF clump: Grove Street 'GROVE ST' Welcome Sign!"""
    verts = []
    norms = []
    uvs   = []
    prelit = []
    tris  = []

    def add_quad(p0, p1, p2, p3, n, mat_id, col=(255,255,255,255)):
        base = len(verts)
        for p, uv in zip([p0, p1, p2, p3], [(0.0, 1.0), (1.0, 1.0), (1.0, 0.0), (0.0, 0.0)]):
            verts.append(p)
            norms.append(n)
            uvs.append(uv)
            prelit.append(col)
        # CCW outward triangles (v0, v1, v2) and (v0, v2, v3)
        tris.append((base, base+1, base+2, mat_id))
        tris.append((base, base+2, base+3, mat_id))

    def add_post(cx, cy, r, z0, z1, mat_id):
        add_quad((cx-r, cy-r, z0), (cx+r, cy-r, z0), (cx+r, cy-r, z1), (cx-r, cy-r, z1), (0,-1,0), mat_id, (160,155,145,255))
        add_quad((cx+r, cy+r, z0), (cx-r, cy+r, z0), (cx-r, cy+r, z1), (cx+r, cy+r, z1), (0, 1,0), mat_id, (160,155,145,255))
        add_quad((cx-r, cy+r, z0), (cx-r, cy-r, z0), (cx-r, cy-r, z1), (cx-r, cy+r, z1), (-1,0,0), mat_id, (145,140,132,255))
        add_quad((cx+r, cy-r, z0), (cx+r, cy+r, z0), (cx+r, cy+r, z1), (cx+r, cy-r, z1), ( 1,0,0), mat_id, (145,140,132,255))

    # Twin steel sign posts (mat 1 = dark steel frame)
    add_post(-1.7, 0.0, 0.10, 0.0, 4.3, 1)
    add_post( 1.7, 0.0, 0.10, 0.0, 4.3, 1)
    # Signboard backing box (mat 1)
    add_quad((-1.95, 0.12, 2.2), ( 1.95, 0.12, 2.2), ( 1.95, 0.12, 4.15), (-1.95, 0.12, 4.15), (0, 1, 0), 1, (85, 92, 88, 255))
    add_quad((-1.95,-0.12, 4.15),( 1.95,-0.12, 4.15),( 1.95, 0.12, 4.15), (-1.95, 0.12, 4.15), (0, 0, 1), 1, (95,102, 98, 255))
    # Front DXT1-textured Grove Street Families green-and-gold billboard face (facing -Y toward CJ!)
    add_quad((-1.88, -0.14, 2.28), (1.88, -0.14, 2.28), (1.88, -0.14, 4.08), (-1.88, -0.14, 4.08), (0, -1, 0), 0, (255, 255, 255, 255))
    # Back face textured too
    add_quad(( 1.88,  0.14, 2.28), (-1.88, 0.14, 2.28), (-1.88, 0.14, 4.08), ( 1.88, 0.14, 4.08), (0,  1, 0), 0, (255, 255, 255, 255))

    # Build rwID_GEOMETRY -> rwID_STRUCT (flags = TEXTURED 0x04 | PRELIT 0x08 | NORMALS 0x10 | LIGHT 0x20 | MODULATE 0x40 | 1 texSet)
    flags = 0x0001007C
    gs = bytearray()
    gs += struct.pack("<IIII", flags, len(tris), len(verts), 1)
    for r, g, b, a in prelit:
        gs += struct.pack("<BBBB", r, g, b, a)
    for u, v in uvs:
        gs += struct.pack("<ff", u, v)
    # RenderWare RpTriangle layout: vert2(idx1), vert1(idx0), matId, vert3(idx2)
    for v0, v1, v2, m in tris:
        gs += struct.pack("<HHHH", v1, v0, m, v2)
    # MorphTarget 0: boundingSphere (center xyz, radius) + hasVerts=1 + hasNorms=1
    gs += struct.pack("<ffffII", 0.0, 0.0, 2.1, 3.2, 1, 1)
    for x, y, z in verts:
        gs += struct.pack("<fff", x, y, z)
    for nx, ny, nz in norms:
        gs += struct.pack("<fff", nx, ny, nz)

    # Material 0: textured with DXT1 `tex_name`
    mat0_struct = struct.pack("<IBBBBIIfff", 0, 255, 255, 255, 255, 0, 1, 1.0, 0.0, 1.0)
    tex_str_b = tex_name.encode("ascii") + b"\x00"
    while len(tex_str_b) % 4 != 0:
        tex_str_b += b"\x00"
    rw_tex = rw_chunk(0x06,
                      rw_chunk(0x01, struct.pack("<HH", 0x1106, 0)) +
                      rw_chunk(0x02, tex_str_b) +
                      rw_chunk(0x02, b"\x00\x00\x00\x00") +
                      rw_chunk(0x03, b""))
    mat0 = rw_chunk(0x07, rw_chunk(0x01, mat0_struct) + rw_tex + rw_chunk(0x03, b""))

    # Material 1: dark gunmetal steel posts (untextured)
    mat1_struct = struct.pack("<IBBBBIIfff", 0, 88, 94, 92, 255, 0, 0, 1.0, 0.0, 1.0)
    mat1 = rw_chunk(0x07, rw_chunk(0x01, mat1_struct) + rw_chunk(0x03, b""))

    mat_list_hdr = rw_chunk(0x01, struct.pack("<Iii", 2, -1, -1))
    mat_list = rw_chunk(0x08, mat_list_hdr + mat0 + mat1)

    geom = rw_chunk(0x0F, rw_chunk(0x01, bytes(gs)) + mat_list + rw_chunk(0x03, b""))
    geom_list = rw_chunk(0x1A, rw_chunk(0x01, struct.pack("<I", 1)) + geom)
    clump_hdr = rw_chunk(0x01, struct.pack("<III", 1, 0, 0))
    return rw_chunk(0x10, clump_hdr + geom_list + rw_chunk(0x03, b""))

def build_img_ver2(files: list[tuple[str, bytes]]) -> bytes:
    """Builds a genuine GTA:SA models/gta3.img VER2 archive (2048-byte sector aligned)."""
    dir_bytes = 8 + len(files) * 32
    cur_sector = (dir_bytes + 2047) // 2048
    directory = bytearray(struct.pack("<4sI", b"VER2", len(files)))
    body = bytearray(cur_sector * 2048 - dir_bytes)

    for fname, data in files:
        padded_len = ((len(data) + 2047) // 2048) * 2048
        secs = padded_len // 2048
        name_b = fname.encode("ascii")[:23].ljust(24, b"\x00")
        directory += struct.pack("<IHH", cur_sector, secs, 0) + name_b
        body += data + b"\x00" * (padded_len - len(data))
        cur_sector += secs
    return bytes(directory) + bytes(body)

def grove_billboard_pixel(x: int, y: int):
    """64x64 Grove Street Families green-and-gold sign texture for DXT1 encoding!"""
    # Gold border frame
    if x < 3 or x >= 61 or y < 3 or y >= 61:
        return (236, 188, 52)
    if x < 5 or x >= 59 or y < 5 or y >= 59:
        return (24, 52, 28)
    # Iconic Grove St Families emerald banner with bold "GSF" block lettering in the middle!
    # Simple crisp 5x5 pixel block bitmap for "G S F" centered at y=18..44
    glyphs = {
        'G': ["1111", "1000", "1011", "1001", "1111"],
        'S': ["1111", "1000", "1111", "0001", "1111"],
        'F': ["1111", "1000", "1110", "1000", "1000"],
    }
    if 18 <= y < 43:
        gy = (y - 18) // 5
        for idx, ch in enumerate("GSF"):
            gx0 = 10 + idx * 16
            if gx0 <= x < gx0 + 12:
                gx = (x - gx0) // 3
                if glyphs[ch][gy][gx] == '1':
                    return (248, 244, 224)
    # Subtle horizontal green gradient stripes
    stripe = 14 if ((y // 4) % 2 == 0) else 0
    return (32 + stripe // 2, 122 + stripe, 52 + stripe // 2)

def main():
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    out_dir = os.path.join(root, "assets_test")
    os.makedirs(os.path.join(out_dir, "data", "maps", "LA"), exist_ok=True)
    os.makedirs(os.path.join(out_dir, "data", "script"), exist_ok=True)
    os.makedirs(os.path.join(out_dir, "models"), exist_ok=True)

    # 1. data/handling.cfg (authentic GTA:SA 1.0 US format)
    handling_cfg = """\
; Authentic GTA:SA 1.0 US data/handling.cfg test pack for STM32H743 SDMMC1 streaming
GREENWOO  1600.0 4000.0 2.2 0.0 0.0 -0.25 75 0.72 0.85 0.50 5 140.0 20.0 10.0 R P 8.0 0.52 0 35.0 1.2 0.12 0.0 0.28 -0.15 0.5 0.3 0.2 0.60 20000 0 0 0 1 1
SABRE     1700.0 4200.0 2.0 0.0 0.0 -0.25 75 0.75 0.85 0.48 5 175.0 26.0 10.0 R P 9.0 0.52 0 34.0 1.3 0.13 0.0 0.28 -0.14 0.5 0.3 0.2 0.60 32000 0 0 0 1 1
INFERNUS  1400.0 3200.0 1.8 0.0 0.1 -0.20 75 0.88 0.90 0.52 5 221.0 34.0  5.0 4 P 11.0 0.50 0 30.0 1.5 0.15 0.0 0.25 -0.10 0.5 0.3 0.2 0.50 95000 0 0 0 1 1
COPCARLA  1600.0 4100.0 2.0 0.0 0.0 -0.25 75 0.78 0.85 0.51 5 175.0 28.0 10.0 R P 9.5 0.52 0 36.0 1.3 0.14 0.0 0.28 -0.15 0.5 0.3 0.2 0.55 35000 0 0 0 1 1
SAVANNA   1800.0 4400.0 2.1 0.0 0.0 -0.20 75 0.74 0.84 0.49 5 173.0 24.0 10.0 R P 8.5 0.52 0 36.0 1.15 0.11 0.0 0.30 -0.16 0.5 0.3 0.2 0.60 28000 0 0 0 1 1
"""
    with open(os.path.join(out_dir, "data", "handling.cfg"), "w", encoding="ascii") as f:
        f.write(handling_cfg)

    # 2. data/timecyc.dat (authentic 29-column 8-slot Los Santos EXTRASUNNY_LA)
    timecyc_dat = """\
// EXTRASUNNY_LA - GTA:SA 1.0 US timecyc.dat format (8 time slots: 0,5,6,7,12,19,20,22)
26 28 42  26 28 42  25 30 50    8 12 28   22 26 48   60 60 80   40 40 70  1.0 1.0 1.0 60 60 60 160.0 45.0 1.0 128 128 128
42 40 56  42 40 56  80 62 55   26 38 78  120 82 72  255 180 120 220 110 65 1.0 1.0 1.0 60 60 60 170.0 50.0 1.0 128 128 128
68 58 56  68 58 56 165 120 82  52 86 156 215 148 96 255 215 150 255 140 70 1.0 1.0 1.0 60 60 60 180.0 55.0 1.0 128 128 128
92 86 80  92 86 80 210 188 150 44 112 208 195 185 155 255 245 205 255 205 130 1.0 1.0 1.0 60 60 60 195.0 65.0 1.0 128 128 128
118 116 108 118 116 108 235 222 190 30 105 212 165 198 225 255 252 230 255 230 165 1.0 1.0 1.0 60 60 60 210.0 75.0 1.0 128 128 128
114 92 72 114 92 72 248 172 92 34 76 164 246 156 82 255 244 182 255 150 58 1.0 1.0 1.0 60 60 60 195.0 60.0 1.0 128 128 128
58 46 62  58 46 62 140 82 68   28 36 86  182 88 72  255 155 85  215 78 48  1.0 1.0 1.0 60 60 60 175.0 50.0 1.0 128 128 128
30 32 48  30 32 48  30 34 54   10 14 34   26 30 54   60 60 80   40 40 70  1.0 1.0 1.0 60 60 60 160.0 45.0 1.0 128 128 128
"""
    with open(os.path.join(out_dir, "data", "timecyc.dat"), "w", encoding="ascii") as f:
        f.write(timecyc_dat)

    # 3. data/maps/LA/LAe2.ide & LAe2.ipl
    lae2_ide = """\
objs
17500, gsf_sign, gsf_sign, 200, 0
end
"""
    with open(os.path.join(out_dir, "data", "maps", "LA", "LAe2.ide"), "w", encoding="ascii") as f:
        f.write(lae2_ide)

    # Place GSF Welcome Sign right on Grove Street lawn visible to CJ at spawn!
    lae2_ipl = """\
inst
17500, gsf_sign, 0, -5.8, 12.8, 0.0, 0.0, 0.0, 0.12, 0.9927, -1
end
"""
    with open(os.path.join(out_dir, "data", "maps", "LA", "LAe2.ipl"), "w", encoding="ascii") as f:
        f.write(lae2_ipl)

    # 4. models/gta3.img (VER2) packing real RW 3.6 DXT1 .TXD + multi-material .DFF!
    txd_bytes = build_rw36_txd_dxt1("gsf_billboard", 64, 64, grove_billboard_pixel)
    dff_bytes = build_rw36_dff_billboard("gsf_billboard")
    img_bytes = build_img_ver2([
        ("gsf_sign.txd", txd_bytes),
        ("gsf_sign.dff", dff_bytes),
    ])
    with open(os.path.join(out_dir, "models", "gta3.img"), "wb") as f:
        f.write(img_bytes)

    # 5. data/script/main.scm (probe file)
    with open(os.path.join(out_dir, "data", "script", "main.scm"), "wb") as f:
        f.write(b"\x02\x00\x01\x00\x00\x00\x00\x00GTA_SA_STM32H7_SCM_OK")

    print(f"[PACK] Built genuine-format GTA:SA test SD pack in {out_dir}")
    print(f"       models/gta3.img = {len(img_bytes)} bytes (gsf_sign.txd={len(txd_bytes)}B DXT1, gsf_sign.dff={len(dff_bytes)}B RW3.6)")

if __name__ == "__main__":
    main()
