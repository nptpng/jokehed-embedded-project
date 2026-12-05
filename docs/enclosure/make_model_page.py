"""Build docs/pages/clock-3d.html: inject the printed-part meshes (same shapes as stl/) into the 3D page template.

Run from this folder:  python make_model_page.py
"""
import base64
import json
import os

import numpy as np

import daydial_box as B

HERE = os.path.dirname(os.path.abspath(__file__))
PAGES = os.path.join(HERE, "..", "pages")


def pack(man, to_three=None):
    mesh = man.to_mesh()
    v = np.asarray(mesh.vert_properties)[:, :3].astype(np.float64)
    if to_three:
        v = to_three(v)
    f = np.asarray(mesh.tri_verts).astype(np.uint32)
    return {"p": base64.b64encode(v.astype(np.float32).tobytes()).decode(),
            "i": base64.b64encode(f.tobytes()).decode()}


def use_to_three(v):            # use coords (x right, y back, z up) -> three.js (x centred, y up, z toward viewer)
    return np.c_[v[:, 0] - B.W / 2, v[:, 2], -v[:, 1]]


body_use = B.body().translate([0, -B.H, 0]).rotate([-90, 0, 0])
lid_use = B.lid().rotate([90, 0, 0]).translate([0, B.D + B.LID_T, 0])

OX = 300.0                                  # bed1 scene offset (use x), must match the template
BOX0 = (OX - 4.5, 37.5)                     # bed1 box outer corner (x, y)
bed_box_use = B.bed_box().translate([BOX0[0], BOX0[1], 0])
bed_lid_use = B.bed_lid().rotate([180, 0, 0]).translate([BOX0[0], BOX0[1] + B.BW, B.BH + B.LID_T])
h032_use = B.ky032_holder().translate([OX + 195, 30, 0])
h002_use = B.ky002_holder().translate([OX + 195, 80, 0])

data = {
    "params": {"W": B.W, "H": B.H, "D": B.D, "T": B.T, "TF": B.TF, "SERVO": B.SERVO, "CAM": B.CAM, "LDR": B.LDR,
               "LED": B.LED, "HC_Z": B.HC_Z, "HC_PITCH": B.HC_PITCH, "BTN": B.BTN, "LID_T": B.LID_T,
               "SG90_SHAFT": B.SG90_SHAFT, "SG90_L": B.SG90_L, "NOTCH": B.CABLE_NOTCH,
               "OX": OX, "BOX0": BOX0, "BL": B.BL, "BW": B.BW, "BH": B.BH, "BED_BTN": B.BED_BTN},
    "bedBox": pack(bed_box_use, use_to_three),
    "bedLid": pack(bed_lid_use, use_to_three),
    "h032": pack(h032_use, use_to_three),
    "h002": pack(h002_use, use_to_three),
    "body": pack(body_use, use_to_three),
    "lid": pack(lid_use, use_to_three),
    "dial": pack(B.dial()),
    "needle": pack(B.needle()),
    "plug": pack(B.lens_plug()),
}

tpl = open(os.path.join(PAGES, "clock-3d.template.html"), encoding="utf-8").read()
out = tpl.replace("/*__DATA__*/null", json.dumps(data, separators=(",", ":")))
with open(os.path.join(PAGES, "clock-3d.html"), "w", encoding="utf-8", newline="\n") as fh:
    fh.write(out)
print("wrote clock-3d.html", len(out) // 1024, "KB")
