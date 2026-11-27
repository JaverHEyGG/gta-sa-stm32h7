"""
Capture real RGB565 240x160 frames rendered by the emulated STM32H743 Cortex-M7 CPU
running gta_sa_stm32h7.elf inside JaverHEyGG/stm32h7-emulator, and save as PNG images.
"""
import os
import re
import struct
import subprocess
import sys
import zlib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ELF  = os.path.join(ROOT, "build", "gta_sa_stm32h7.elf")
OUT_DIR = os.path.join(ROOT, "screenshots")

def find_emulator():
    parent = os.path.dirname(ROOT)
    for name in ("стм32 емулятор", "stm32h7-emulator"):
        cand = os.path.join(parent, name, "build", "stm32h7_emu.exe")
        if os.path.isfile(cand):
            return cand
    raise FileNotFoundError("stm32h7_emu.exe not found")

def write_png(path, width, height, rgb_bytes, scale=3):
    """Pure-Python PNG writer (upscaled by integer factor for crisp retro 3D visibility)."""
    sw, sh = width * scale, height * scale
    raw = bytearray()
    for y in range(height):
        row = bytearray()
        row.append(0) # PNG filter type 0
        src_off = y * width * 3
        for x in range(width):
            px = rgb_bytes[src_off + x*3 : src_off + x*3 + 3]
            row.extend(px * scale)
        for _ in range(scale):
            raw.extend(row)

    def chunk(tag, data):
        crc = zlib.crc32(tag + data) & 0xFFFFFFFF
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", crc)

    ihdr = struct.pack(">IIBBBBB", sw, sh, 8, 2, 0, 0, 0)
    png = b"\x89PNG\r\n\x1a\n"
    png += chunk(b"IHDR", ihdr)
    png += chunk(b"IDAT", zlib.compress(bytes(raw), level=6))
    png += chunk(b"IEND", b"")
    with open(path, "wb") as f:
        f.write(png)

def main():
    os.makedirs(OUT_DIR, exist_ok=True)
    emu = find_emulator()

    # Choreographed real-time STM32H7 playtest over USART3 RX:
    # 1) Settle 3 frames -> 'm' dump Grove Street on-foot arrival shot!
    # 2) Press 'f' to board Sweet's Greenwood right in front of CJ (triggers SCM MISSION PASSED! +$250 -> $600!)
    # 3) Accelerate ('w') & drive west down Grove Street toward Ganton Bridge -> 'm' dump 3rd-person driving shot!
    # 4) Advance time +3 hours ('ttt' -> 20:16 Los Santos dusk!) + 1st-person hood cam ('c') -> 'm' dump dusk driving shot!
    # 5) Quit cleanly ('q')
    script = (
        "...m"                                          # Frame 1: Grove St on-foot (Johnson House + Greenwood + Sabre + Infernus)
        + "f"                                           # Board Sweet's Greenwood!
        + "wwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwm"   # Accelerate west down Grove St toward Ganton Bridge -> Frame 2!
        + "ttt..wwwwwwwwwwwwwwm"                        # Advance to 20:16 dusk driving under Ganton Bridge -> Frame 3!
        + "q"
    )

    cmd = [emu, ELF, "--fast", "--ms", "10000", "--uart-in", script]
    print(f"[CAPTURE] Running: {' '.join(cmd)}")
    proc = subprocess.run(cmd, capture_output=True, text=True, encoding="utf-8", errors="replace")
    out = proc.stdout

    # Print telemetry lines (excluding huge hex dump lines)
    in_dump = False
    for line in out.splitlines():
        if "<<<GTASA_FB_BEGIN:" in line:
            in_dump = True
            print(line)
            continue
        if "<<<GTASA_FB_END>>>" in line:
            in_dump = False
            print(line)
            continue
        if not in_dump:
            print(line)

    # Extract all RGB565 frames
    pattern = re.compile(r"<<<GTASA_FB_BEGIN:([^:>]+):(\d+)x(\d+)>>>\s*(.*?)\s*<<<GTASA_FB_END>>>", re.S)
    matches = list(pattern.finditer(out))
    print(f"\n[CAPTURE] Extracted {len(matches)} RGB565 frames from STM32H743 emulator.")

    names = ["01_grove_street_onfoot.png", "02_driving_greenwood.png", "03_dusk_ganton_bridge.png"]
    for idx, m in enumerate(matches):
        tag, w_s, h_s, hex_body = m.group(1), m.group(2), m.group(3), m.group(4)
        w, h = int(w_s), int(h_s)
        hex_clean = re.sub(r"[^0-9A-Fa-f]", "", hex_body)
        expected = w * h * 4
        if len(hex_clean) != expected:
            print(f"  [WARN] Frame {idx} hex length {len(hex_clean)} != {expected}")
            continue
        rgb = bytearray(w * h * 3)
        for p in range(w * h):
            v = int(hex_clean[p*4 : p*4 + 4], 16)
            r = ((v >> 11) & 0x1F) * 255 // 31
            g = ((v >> 5)  & 0x3F) * 255 // 63
            b = (v & 0x1F) * 255 // 31
            rgb[p*3 + 0] = r
            rgb[p*3 + 1] = g
            rgb[p*3 + 2] = b
        fname = names[idx] if idx < len(names) else f"frame_{idx:02d}_{tag}.png"
        fpath = os.path.join(OUT_DIR, fname)
        write_png(fpath, w, h, rgb, scale=2)
        print(f"  [SAVED] {fpath} ({w*2}x{h*2})")

    if proc.returncode != 0 or len(matches) == 0:
        sys.exit(1)

if __name__ == "__main__":
    main()
