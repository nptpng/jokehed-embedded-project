"""DayDial clock enclosure -> STL files for a Bambu Lab A1 (bed 256 x 256 x 256 mm).

Run:  python daydial_box.py      (needs:  pip install manifold3d numpy)
Output: stl/*.stl, already turned to the best print direction (no supports needed).

All sizes are in mm. Change a number in PARAMETERS, run again, and slice the new STL.
Use coordinates (box standing on the desk): x = left->right, y = front->back, z = up.
"""
import os
import struct

import manifold3d as m3
import numpy as np

M = m3.Manifold

# ---------------- PARAMETERS ----------------
W, H, D = 180.0, 160.0, 90.0    # outer box: width, height, depth (lighter version, 30 Nov)
T = 1.6                          # side / top / bottom wall
TF = 2.0                         # front panel
LID_T, LIP_H, LIP_W, LID_GAP = 1.6, 6.0, 1.6, 0.3

# Front panel layout (x, z on the front face, from the bottom-left corner)
SERVO = (90.0, 90.0)             # servo SHAFT centre = dial centre
SG90_W, SG90_L, SG90_SHAFT = 12.8, 23.2, 6.3   # window width, length, shaft centre from top end (extra clearance: no test print)
CAM = (90.0, 150.0, 12.4)        # ESP32-CAM lens hole (x, z, diameter)
LDR = (40.0, 150.0, 5.8)         # KY-018 LDR (5 mm) hole
LED = (140.0, 150.0, 5.4)        # 5 mm RGB LED, press fit
HC_Z, HC_PITCH, HC_D = 38.0, 26.0, 17.6   # HC-SR04 transducers (16 mm cans)
BTN = (150.0, 38.0, 13.0)        # privacy button (12 mm button)

DIAL_R, DIAL_T = 52.0, 1.6
NEEDLE_L = 48.0
CABLE_NOTCH = (24.0, 12.0)       # USB cable notch in the lid (width, height), bottom centre

# bed1 box (holds the 830 breadboard 165 x 55 with the ESP32 on it; open top, lid on top)
BL, BW, BH = 174.0, 64.0, 44.0   # outer length (x), width (y), height (z)
BED_USB_SLOT = (14.0, 12.0, 18.0)   # left end wall: width, height, bottom z (ESP32 USB cable)
BED_WIRE_SLOT = (20.0, 12.0, 16.0)  # right end wall: width, height, bottom z (wires to KY-002 / KY-032)
BED_BTN = (140.0, 13.0)          # shower button hole in the lid: x from the left end, diameter
# sensor holders (board channel length, width + clearance)
KY032_BOARD = (48.0, 15.1)
KY002_BOARD = (19.0, 16.1)
SEG = 96
# --------------------------------------------


def box(x0, y0, z0, x1, y1, z1):
    return M.cube([x1 - x0, y1 - y0, z1 - z0]).translate([x0, y0, z0])


def cyl_y(cx, cz, d, y0, y1):          # cylinder along y (hole through the front panel)
    return M.cylinder(y1 - y0, d / 2, d / 2, SEG).rotate([-90, 0, 0]).translate([cx, y0, cz])


def cyl_z(cx, cy, d, z0, z1):
    return M.cylinder(z1 - z0, d / 2, d / 2, SEG).translate([cx, cy, z0])


def union(parts):
    out = parts[0]
    for p in parts[1:]:
        out = out + p
    return out


def servo_window(cx, cz, y0, y1):
    """Rectangular window for the SG90 body. Long side vertical, shaft near the top end."""
    top = cz + SG90_SHAFT
    return box(cx - SG90_W / 2, y0, top - SG90_L, cx + SG90_W / 2, y1, top)


def servo_ribs(cx, cz, y0, depth=8.0):
    """Two guide ribs behind the window that hold the servo body straight (add hot glue)."""
    top = cz + SG90_SHAFT
    a = box(cx - SG90_W / 2 - 2, y0, top - SG90_L, cx - SG90_W / 2, y0 + depth, top)
    b = box(cx + SG90_W / 2, y0, top - SG90_L, cx + SG90_W / 2 + 2, y0 + depth, top)
    return a + b


def body():
    shell = box(0, 0, 0, W, D, H) - box(T, TF, T, W - T, D + 1, H - T)
    shell = shell + servo_ribs(*SERVO, TF)
    holes = [servo_window(*SERVO, -1, TF + 1),
             cyl_y(CAM[0], CAM[1], CAM[2], -1, TF + 1),
             cyl_y(LDR[0], LDR[1], LDR[2], -1, TF + 1),
             cyl_y(LED[0], LED[1], LED[2], -1, TF + 1),
             cyl_y(W / 2 - HC_PITCH / 2, HC_Z, HC_D, -1, TF + 1),
             cyl_y(W / 2 + HC_PITCH / 2, HC_Z, HC_D, -1, TF + 1),
             cyl_y(BTN[0], BTN[1], BTN[2], -1, TF + 1)]
    shell = shell - union(holes)
    # print direction: front face on the bed, open back up
    return shell.rotate([90, 0, 0]).translate([0, H, 0])


def lid():
    g = LID_GAP
    plate = box(0, 0, 0, W, H, LID_T)
    lip = (box(T + g, T + g, LID_T, W - T - g, H - T - g, LID_T + LIP_H)
           - box(T + g + LIP_W, T + g + LIP_W, LID_T - 1, W - T - g - LIP_W, H - T - g - LIP_W, LID_T + LIP_H + 1))
    part = plate + lip
    vents = [box(50, H - 62 + i * 8, -1, 130, H - 59 + i * 8, LID_T + 1) for i in range(6)]
    nw, nh = CABLE_NOTCH
    notch = box(W / 2 - nw / 2, -1, -1, W / 2 + nw / 2, nh, LID_T + LIP_H + 1)
    return part - union(vents) - notch


def dial():
    disc = M.cylinder(DIAL_T, DIAL_R, DIAL_R, 192) ^ box(-DIAL_R - 1, 0, -1, DIAL_R + 1, DIAL_R + 1, DIAL_T + 1)
    cut = box(-SG90_W / 2 - 0.1, -1, -1, SG90_W / 2 + 0.1, SG90_SHAFT + 0.1, DIAL_T + 1)
    grooves = [box(18, -0.5, DIAL_T - 0.6, DIAL_R + 1, 0.5, DIAL_T + 1).rotate([0, 0, a]) for a in (30, 60, 90, 120, 150)]
    marks = [cyl_z(46 * np.cos(np.radians(a)), 46 * np.sin(np.radians(a)), 3.0, DIAL_T - 0.6, DIAL_T + 1)
             for a in (15, 45, 75, 105, 135, 165)]
    return disc - cut - union(grooves) - union(marks)


def needle():
    arm = M.batch_hull([cyl_z(0, 0, 4.5, 0, 1.6), cyl_z(NEEDLE_L, 0, 1.4, 0, 1.6)])
    hub = cyl_z(0, 0, 9.0, 0, 1.6)
    return (arm + hub) - cyl_z(0, 0, 2.2, -1, 3)


def lens_plug():
    cap = cyl_z(0, 0, 18.0, 0, 1.6)
    plug = cyl_z(0, 0, CAM[2] - 0.3, 1.6, 1.6 + TF - 0.2)
    tab = box(7, -3, 0, 14, 3, 1.6)
    return cap + plug + tab


def bed_box():
    """bed1 box: floor + 4 walls, open top. Prints in this direction (floor on the bed)."""
    shell = box(0, 0, 0, BL, BW, BH) - box(T, T, T, BL - T, BW - T, BH + 1)
    uw, uh, uz = BED_USB_SLOT
    ww, wh, wz = BED_WIRE_SLOT
    shell = shell - box(-1, BW / 2 - uw / 2, uz, T + 1, BW / 2 + uw / 2, uz + uh)
    shell = shell - box(BL - T - 1, BW / 2 - ww / 2, wz, BL + 1, BW / 2 + ww / 2, wz + wh)
    return shell


def bed_lid():
    """bed1 lid: plate + lip that goes into the box. Shower button hole + vents."""
    g = LID_GAP
    plate = box(0, 0, 0, BL, BW, LID_T)
    lip = (box(T + g, T + g, LID_T, BL - T - g, BW - T - g, LID_T + 5)
           - box(T + g + LIP_W, T + g + LIP_W, LID_T - 1, BL - T - g - LIP_W, BW - T - g - LIP_W, LID_T + 6))
    part = plate + lip
    vents = [box(30 + i * 8, 16, -1, 33 + i * 8, BW - 16, LID_T + 1) for i in range(8)]
    return part - union(vents) - cyl_z(BED_BTN[0], BW / 2, BED_BTN[1], -1, LID_T + 1)


def sensor_holder(board):
    """Flat cradle: a channel for the module board, an end stop, and 2 slots for a zip tie (or use double-sided tape)."""
    L, Wb = board
    base = box(0, 0, 0, L + 4, Wb + 6, 2)
    rails = box(0, 0, 2, L + 4, 3, 6) + box(0, Wb + 3, 2, L + 4, Wb + 6, 6) + box(0, 0, 2, 2, Wb + 6, 6)
    slots = box(L * 0.25, 4.5, -1, L * 0.25 + 3, Wb + 1.5, 3) + box(L * 0.75, 4.5, -1, L * 0.75 + 3, Wb + 1.5, 3)
    return base + rails - slots


def ky032_holder():
    return sensor_holder(KY032_BOARD)


def ky002_holder():
    return sensor_holder(KY002_BOARD)


def test_fit():
    """Small plate with the same holes as the front panel. Print this first (about 20-30 min)."""
    p = box(0, 0, 0, 130, 60, TF)
    sx, sy = 20.2, 25.0     # servo shaft position on this plate
    top = sy + SG90_SHAFT
    p = p + box(sx - SG90_W / 2 - 2, top - SG90_L, TF, sx - SG90_W / 2, top, TF + 8) \
          + box(sx + SG90_W / 2, top - SG90_L, TF, sx + SG90_W / 2 + 2, top, TF + 8)
    holes = [box(sx - SG90_W / 2, top - SG90_L, -1, sx + SG90_W / 2, top, TF + 1),
             cyl_z(45, 45, CAM[2], -1, TF + 1), cyl_z(42, 20, LED[2], -1, TF + 1), cyl_z(55, 20, LDR[2], -1, TF + 1),
             cyl_z(88 - HC_PITCH / 2, 40, HC_D, -1, TF + 1), cyl_z(88 + HC_PITCH / 2, 40, HC_D, -1, TF + 1),
             cyl_z(118, 15, BTN[2], -1, TF + 1)]
    return p - union(holes)


def write_stl(man, path):
    mesh = man.to_mesh()
    v = np.asarray(mesh.vert_properties)[:, :3].astype(np.float32)
    f = np.asarray(mesh.tri_verts)
    tri = v[f]
    n = np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0])
    n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)
    rec = np.zeros(len(f), dtype=[("n", "<f4", 3), ("v", "<f4", (3, 3)), ("a", "<u2")])
    rec["n"], rec["v"] = n, tri
    with open(path, "wb") as fh:
        fh.write(b"DayDial enclosure".ljust(80, b" "))
        fh.write(struct.pack("<I", len(f)))
        fh.write(rec.tobytes())
    return v.min(axis=0), v.max(axis=0), len(f)


PARTS = {
    "0_test-fit": test_fit,
    "1_box-body": body,
    "2_back-lid": lid,
    "3_dial": dial,
    "4_needle": needle,
    "5_lens-plug": lens_plug,
    "6_bed1-box": bed_box,
    "7_bed1-lid": bed_lid,
    "8_ky032-holder": ky032_holder,
    "9_ky002-holder": ky002_holder,
}

if __name__ == "__main__":
    here = os.path.dirname(os.path.abspath(__file__))
    out = os.path.join(here, "stl")
    os.makedirs(out, exist_ok=True)
    for name, fn in PARTS.items():
        man = fn()
        lo, hi = write_stl(man, os.path.join(out, name + ".stl"))[:2]
        size = hi - lo
        grams = man.volume() / 1000 * 1.24     # solid PLA; the real print is lighter (infill)
        print(f"{name:12s} size {size[0]:6.1f} x {size[1]:6.1f} x {size[2]:6.1f} mm   "
              f"solid {grams:5.0f} g   ok={man.status() == m3.Error.NoError}")
