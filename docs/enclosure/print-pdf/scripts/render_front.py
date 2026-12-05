import sys, numpy as np, matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from mpl_toolkits.mplot3d.art3d import Poly3DCollection
from PIL import Image
sys.path.insert(0, r"D:\cedt-things\project-embed\docs\enclosure")
import daydial_box as B
S = r"C:/Users/WWWW/AppData/Local/Temp/claude/d85c17a281d130f7/cfbbdef7-7ba0-400f-aa70-1beaa708f9a0/scratchpad/pdf/img/"
m = B.body().translate([0, -B.H, 0]).rotate([-90, 0, 0])
m = m + B.dial().rotate([90, 0, 0]).translate([B.SERVO[0], 0, B.SERVO[1]])
m = m.refine_to_length(4)
mesh = m.to_mesh(); v = np.asarray(mesh.vert_properties)[:, :3]; f = np.asarray(mesh.tri_verts); tri = v[f]
n = np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0]); n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)
s = 0.45 + 0.55 * np.clip(n @ np.array([-0.3, -0.8, 0.5]), 0, 1)
cols = np.c_[np.clip(np.array([0.36, 0.62, 0.55])[None] * s[:, None] + 0.12, 0, 1), np.ones(len(s))]
fig = plt.figure(figsize=(5, 4), dpi=150); ax = fig.add_subplot(111, projection="3d")
ax.add_collection3d(Poly3DCollection(tri, facecolors=cols, linewidths=0, zsort="average"))
ax.set_xlim(0, 180); ax.set_ylim(-40, 140); ax.set_zlim(-5, 175); ax.set_box_aspect((1, 1, 1))
ax.view_init(elev=12, azim=-72); ax.set_axis_off(); plt.subplots_adjust(0, 0, 1, 1)
fig.savefig(S + "1_box-body_front.png", facecolor="white"); plt.close(fig)
src = r"C:\Users\WWWW\.claude\projects\D--cedt-things-project-embed\cfbbdef7-7ba0-400f-aa70-1beaa708f9a0\tool-results\mcp-Claude_Browser-blob-1795891865710-10kyjh.jpg"
im = Image.open(src); im.crop((8, 40, 578, 452)).save(S + "assembled.png")
print("ok")
