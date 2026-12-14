"""#1233 camera height probe: a flat 128-cell map with 49 single vertices raised by 512, 16 cells apart, every offset
to the 512-unit block grid covered; JASS sets the camera to each sample point in turn and Preloads
GetCameraTargetPositionZ 0.2 s later into camh.txt.

    python3 tools/parity/probes/camera-height-bump.py build/camh nodes|lines
    tools/oww.py retail build/camh/camh.w3x --result camh.txt --timeout 400 --fullscreen --size 800x600

nodes reads the 841 block centres within 8 cells of a bump (the weights a vertex has at each); lines reads 81
points a quarter cell apart across the bump at vertex (12, 12), on rows 14, 12 and 13 (what lies between centres).
1.29.2's answers are in games/warcraft-3/game/tests/t_camera_height.c and docs/games/warcraft-3/camera.md.
"""
import os, struct, subprocess, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
import oww

OUT, MODE = sys.argv[1], sys.argv[2]
MAPTOOL, MPQTOOL = (str(oww.ROOT / "build" / "bin" / (name + oww.EXE)) for name in ("maptool", "mpqtool"))
DATA = ["-data", str(oww.data_dir() / "War3.mpq"), "-data", str(oww.data_dir() / "War3x.mpq")]
CX = CY = -8192.0  # the resized map's first vertex
os.makedirs(os.path.join(OUT, "x"), exist_ok=True)
run = lambda *a: subprocess.run(a, check=True, capture_output=True, env=oww.tool_env())
cat = lambda mpq, name: run(MPQTOOL, "-mpq", mpq, "cat", name).stdout
path = lambda name: os.path.join(OUT, name)

run(MAPTOOL, "-newmap", *DATA, "-save", path("new.w3x"))
run(MAPTOOL, "-props", path("new.w3x"), "-resize", "32,32,32,32", *DATA, "-save", path("big.w3x"))
run(MAPTOOL, "-jassgen", path("big.w3x"), *DATA, "-save", path("gen.w3x"))
base = cat(path("gen.w3x"), "war3map.j").decode("latin-1").replace("\r\n", "\n")

w3e = bytearray(cat(path("big.w3x"), "war3map.w3e"))
W = H = 129
o = len(w3e) - 7 * W * H
for i in range(W * H):
    struct.pack_into("<h", w3e, o + 7 * i, 0x2000)
    w3e[o + 7 * i + 6] = (w3e[o + 7 * i + 6] & 0xF0) | 2
bumps = [(12 + 16 * p + p % 4, 12 + 16 * q + q % 4) for q in range(7) for p in range(7)]
for vx, vy in bumps:
    struct.pack_into("<h", w3e, o + 7 * (vy * W + vx), 0x2000 + 4 * 512)

if MODE == "nodes":
    pts = sorted({(CX + 128 * (4 * ((vx - 2) // 4 + i) + 2), CY + 128 * (4 * ((vy - 2) // 4 + j) + 2))
                  for vx, vy in bumps for i in range(-3, 4) for j in range(-3, 4)
                  if abs(4 * ((vx - 2) // 4 + i) + 2 - vx) <= 8 and abs(4 * ((vy - 2) // 4 + j) + 2 - vy) <= 8})
else:
    pts = [(CX + 128 * (2 + k * 0.25), CY + 128 * row) for row in (14, 12, 13) for k in range(81)]

def fn(name):
    j = base.find("function " + name + " takes")
    return base[j:base.find("endfunction", j) + 11] if j >= 0 else ""
fills = ["function Fill%d takes nothing returns nothing\n" % (c // 200) +
         "\n".join("    set PX[%d] = %r\n    set PY[%d] = %r" % (k, pts[k][0], k, pts[k][1]) for k in range(c, min(c + 200, len(pts)))) +
         "\nendfunction" for c in range(0, len(pts), 200)]
script = """globals
    real array PX
    real array PY
    string array ROW
    integer N = %d
    integer cur = -1
endglobals
function Started takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call Preload("started")
    call PreloadGenEnd("camh-start.txt")
endfunction
function Done takes nothing returns nothing
    local integer i = 0
    call PreloadGenClear()
    call PreloadGenStart()
    loop
        exitwhen i == N
        call Preload("CS " + I2S(i) + " " + ROW[i])
        set i = i + 1
    endloop
    call PreloadGenEnd("camh.txt")
endfunction
function Step takes nothing returns nothing
    if cur >= 0 and cur < N then
        set ROW[cur] = R2S(PX[cur]) + " " + R2S(PY[cur]) + " " + R2S(GetCameraTargetPositionZ())
    endif
    set cur = cur + 1
    if cur == N then
        call Done()
    elseif cur < N then
        call SetCameraPosition(PX[cur], PY[cur])
    endif
endfunction
function Begin takes nothing returns nothing
    call TimerStart(CreateTimer(), 0.2, true, function Step)
endfunction
%s
function main takes nothing returns nothing
    local rect w = GetWorldBounds()
    call SetCameraBounds(GetRectMinX(w), GetRectMinY(w), GetRectMaxX(w), GetRectMaxY(w), GetRectMinX(w), GetRectMaxY(w), GetRectMaxX(w), GetRectMinY(w))
%s
    call InitBlizzard()
    call TimerStart(CreateTimer(), 0.5, false, function Started)
    call TimerStart(CreateTimer(), 2, false, function Begin)
endfunction
""" % (len(pts), "\n".join(fills), "\n".join('    call ExecuteFunc("Fill%d")' % i for i in range(len(fills))))
script += "\n".join(fn(n) for n in ("InitCustomPlayerSlots", "InitCustomTeams", "InitAllyPriorities", "config") if fn(n)) + "\n"
open(path("camh.j"), "w", encoding="utf-8", newline="\n").write(script)

# The script goes in through maptool; the bumped war3map.w3e replaces the archive's, keeping the map's 512-byte header.
run(MAPTOOL, "-script", path("big.w3x"), *DATA, "-j", path("camh.j"), "-save", path("script.w3x"))
pack = []
for name in cat(path("script.w3x"), "(listfile)").decode().split():
    if name == "(listfile)": continue  # mpqtool pack writes its own
    data = bytes(w3e) if name == "war3map.w3e" else cat(path("script.w3x"), name)
    open(path("x/" + name), "wb").write(data)
    pack += [path("x/" + name), name]
run(MPQTOOL, "-mpq", path("body.mpq"), "pack", *pack)
with open(path("camh.w3x"), "wb") as f:
    f.write(open(path("script.w3x"), "rb").read(512) + open(path("body.mpq"), "rb").read())
print(path("camh.w3x"), len(pts), "points")
