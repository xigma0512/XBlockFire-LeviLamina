# Generates packs/resource_pack/models/entity/dropped_gun/<gun>.geo.json from the held-gun geometries:
# the gun is rolled onto its side about its barrel axis, centred on the entity origin and resting on y=0, under two
# wrapper bones (xbf_spin: kept as the root; xbf_tilt: the roll). Centres measured from the vertices.
# The guns of gen_guns.py get theirs from that script. Also writes the texture / geometry / scale lists of the entity.
# For all 14 guns: visible bounds large enough for the size on the ground. Run after gen_guns.py.
# Usage (from the repository root): python tools/rp/gen_dropped_gun.py [resource_pack_dir]
import json, math, os, sys
import numpy as np
import muzzle_flash
RP = sys.argv[1] if len(sys.argv) > 1 else 'packs/resource_pack'
SRC = os.path.join(RP, 'models/entity/gun'); DST = os.path.join(RP, 'models/entity/dropped_gun')
# name: (roll, cx, cy, cz, half thickness when lying)
G = {'ak47': ([90, 0, 0], 0.0, 1.56, 0.02, 0.44),
     'awp': ([90, 0, 0], -2.70, 5.12, 0.47, 1.11),
     'm4a4': ([0, 0, 90], -8.0, 7.37, 9.13, 1.12),
     'sg200': ([0, 0, 90], 0.0, 1.05, 0.19, 0.39),
     'glock17': ([0, 0, 90], 0.15, 8.0, -11.0, 2.5)}
DROP = {'glock17': {'rightarm', 'leftarm', 'muzzleflash', 'scope'}}
# order = xblockfire:gun_index 1..14, kGunOrder in DroppedWeapons.cpp; value: size on the ground, before LYING
ORDER = {'glock17': 0.35, 'deagle': 1.1, 'ak47': 1.2, 'm4a4': 0.55, 'awp': 0.7, 'p90': 1.1, 'sg200': 1.2,
         'ump45': 1.1, 'skorpion': 1.1, 'mdr': 1.1, 'm249': 1.1, 'ssg08': 1.1, 'sawed_off': 1.1, 'usp_s': 1.1}
LYING = 1.5 # every gun on the ground is this much larger than its value above
SIZE = {g: round(s * LYING, 4) for g, s in ORDER.items()}
os.makedirs(DST, exist_ok=True)
for g, (roll, cx, cy, cz, hw) in G.items():
    d = json.load(open(f'{SRC}/{g}.geo.json', encoding='utf-8'))
    geo = d['minecraft:geometry'][0]
    muzzle_flash.without_flash(geo)
    t = (-cx, hw - cy, -cz)
    sh = lambda v: [round(v[i] + t[i], 4) for i in range(3)]
    # without what gen_gun_anim.py adds: the wrappers of the first-person animations
    bones = [b for b in geo['bones'] if b['name'] not in DROP.get(g, ()) and b['name'] not in ('xbf_root', 'xbf_anim', 'xbf_size')]
    for b in bones:
        b.pop('binding', None)
        b['pivot'] = sh(b['pivot'])
        if b.get('parent') in (None, 'xbf_anim', 'xbf_size'):
            b['parent'] = 'xbf_tilt'
        if 'poly_mesh' in b:
            b['poly_mesh']['positions'] = [sh(p) for p in b['poly_mesh']['positions']]
        for c in b.get('cubes', []):
            c['origin'] = sh(c['origin'])
            if 'pivot' in c:
                c['pivot'] = sh(c['pivot'])
    geo['bones'] = [{'name': 'xbf_spin', 'pivot': [0, 0, 0]},
                    {'name': 'xbf_tilt', 'parent': 'xbf_spin', 'pivot': [0, hw, 0], 'rotation': roll}] + bones
    geo['description'].update(identifier=f'geometry.dropped_{g}')
    with open(f'{DST}/{g}.geo.json', 'w', encoding='utf-8', newline='\n') as f:
        json.dump(d, f, separators=(',', ':'))
# ---- visible bounds of all guns (gen_guns.py has written the others) ----


def matrix(rotation):
    """Rotation of a bone or cube of a geometry file (its x is mirrored), as Blockbench reads it."""
    x, y, z = (math.radians(a) for a in (-rotation[0], rotation[1], -rotation[2]))
    rx = np.array([[1, 0, 0], [0, math.cos(x), -math.sin(x)], [0, math.sin(x), math.cos(x)]])
    ry = np.array([[math.cos(y), 0, math.sin(y)], [0, 1, 0], [-math.sin(y), 0, math.cos(y)]])
    rz = np.array([[math.cos(z), -math.sin(z), 0], [math.sin(z), math.cos(z), 0], [0, 0, 1]])
    return rz @ ry @ rx


def chain(bones, name):
    """The bone and its parents."""
    by_name = {b['name']: b for b in bones}
    out = []
    while name:
        out.append(by_name[name])
        name = by_name[name].get('parent')
    return out


def turned(points, part):
    """A bone or cube turned about its pivot, if it is turned."""
    if 'rotation' not in part:
        return points
    pivot = np.array(part['pivot'], float)
    return (points - pivot) @ matrix(part['rotation']).T + pivot


def placed(bones, name, points):
    """Points in the space of a bone -> model space."""
    points = np.asarray(points, float)
    for bone in chain(bones, name):
        points = turned(points, bone)
    return points


def cube_triangles(cube):
    low, size = np.array(cube['origin'], float), np.array(cube['size'], float)
    points = turned(np.array([low + size * [i >> 2 & 1, i >> 1 & 1, i & 1] for i in range(8)]), cube)
    faces = ([0, 1, 3, 2], [4, 5, 7, 6], [0, 1, 5, 4], [2, 3, 7, 6], [0, 2, 6, 4], [1, 3, 7, 5])
    return [points[[f[0], f[i], f[i + 1]]] for f in faces for i in (1, 2)]


def surface(bone):
    """The triangles of a bone, in its own space."""
    out = []
    if 'poly_mesh' in bone:
        points = np.array(bone['poly_mesh']['positions'], float)
        for poly in bone['poly_mesh']['polys']:
            ids = [c[0] for c in poly]
            out += [points[[ids[0], ids[i], ids[i + 1]]] for i in range(1, len(ids) - 1)]
    for cube in bone.get('cubes', []):
        out += cube_triangles(cube)
    return out


def extent(bones):
    """Every corner of the model, in model space."""
    return np.concatenate([placed(bones, b['name'], np.concatenate(surface(b))) for b in bones if surface(b)])


def write(path, value):
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        json.dump(value, f, separators=(',', ':'))


for g, size in SIZE.items():
    path = f'{DST}/{g}.geo.json'
    with open(path, encoding='utf-8') as f:
        d = json.load(f)
    geo = d['minecraft:geometry'][0]
    points = extent(geo['bones'])
    # in blocks, as large as the model is drawn or written, whichever is more
    reach = float(np.hypot(points[:, 0], points[:, 2]).max()) / 16 * max(size, 1)
    top = float(points[:, 1].max()) / 16 * max(size, 1)
    geo['description'].update(visible_bounds_width=math.ceil(2 * reach + 0.5),
                              visible_bounds_height=max(2, math.ceil(2 * top + 1)), visible_bounds_offset=[0, 0.5, 0])
    write(path, d)

INDEX = "q.property('xblockfire:gun_index')"
path = os.path.join(RP, 'entity/weapons/dropped_gun.entity.json')
doc = json.load(open(path, encoding='utf-8'))
desc = doc['minecraft:client_entity']['description']
desc['textures'] = {g: f'textures/models/gun/{g}' for g in ORDER}
desc['geometry'] = {g: f'geometry.dropped_{g}' for g in ORDER}
common = round(1.1 * LYING, 4) # the value of most guns
scale = str(common)
for i, s in reversed(list(enumerate(SIZE.values(), 1))):
    scale = scale if s == common else f'({INDEX} == {i} ? {s} : {scale})'
desc['scripts']['scale'] = scale
with open(path, 'w', encoding='utf-8', newline='\n') as f:
    f.write(json.dumps(doc, indent=2) + '\n')
path = os.path.join(RP, 'render_controllers/xbf_dropped_gun.render_controllers.json')
doc = json.load(open(path, encoding='utf-8'))
arrays = doc['render_controllers']['controller.render.xbf_dropped_gun']['arrays']
arrays['geometries']['Array.geos'] = [f'Geometry.{g}' for g in ORDER]
arrays['textures']['Array.texs'] = [f'Texture.{g}' for g in ORDER]
with open(path, 'w', encoding='utf-8', newline='\n') as f:
    f.write(json.dumps(doc, indent=2) + '\n')
print('ok')
