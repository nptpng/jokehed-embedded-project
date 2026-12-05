import sys, numpy as np, matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from mpl_toolkits.mplot3d.art3d import Poly3DCollection
sys.path.insert(0, r"D:\cedt-things\project-embed\docs\enclosure")
import daydial_box as B
OUT = r"C:/Users/WWWW/AppData/Local/Temp/claude/d85c17a281d130f7/cfbbdef7-7ba0-400f-aa70-1beaa708f9a0/scratchpad/pdf/img/"
for name, fn in B.PARTS.items():
    m = fn()
    lo, hi = np.array(m.bounding_box()[:3]), np.array(m.bounding_box()[3:])
    span = (hi - lo).max()
    m = m.refine_to_length(max(1.5, span / 45))
    mesh = m.to_mesh(); v = np.asarray(mesh.vert_properties)[:, :3]; f = np.asarray(mesh.tri_verts); tri = v[f]
    n = np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0]); n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)
    light = np.array([-0.35, -0.55, 0.76]); s = 0.45 + 0.55 * np.clip(n @ light, 0, 1)
    base = np.array([0.36, 0.62, 0.55])
    cols = np.c_[np.clip(base[None] * s[:, None] + 0.12, 0, 1), np.ones(len(s))]
    fig = plt.figure(figsize=(5, 3.6), dpi=150); ax = fig.add_subplot(111, projection="3d")
    ax.add_collection3d(Poly3DCollection(tri, facecolors=cols, linewidths=0, zsort="average"))
    c = (lo + hi) / 2; r = span / 2 * 0.85
    ax.set_xlim(c[0] - r, c[0] + r); ax.set_ylim(c[1] - r, c[1] + r); ax.set_zlim(c[2] - r, c[2] + r)
    ax.set_box_aspect((1, 1, 1)); ax.view_init(elev=32, azim=-58); ax.set_axis_off()
    plt.subplots_adjust(0, 0, 1, 1); fig.savefig(OUT + name + ".png", facecolor="white"); plt.close(fig)
    print(name, len(f))
