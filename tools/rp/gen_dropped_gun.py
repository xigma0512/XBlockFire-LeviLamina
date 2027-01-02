# Generates packs/resource_pack/models/entity/dropped_gun/<gun>.geo.json from the held-gun geometries:
# the gun is rolled onto its side about its barrel axis, centred on the entity origin and resting on y=0, under two
# wrapper bones (xbf_spin: kept as the root; xbf_tilt: the roll). Centres measured from the vertices.
# The guns of gen_guns.py get theirs from that script. Also writes the texture / geometry / scale lists of the entity.
# For all 14 guns: visible bounds large enough for the size on the ground, the white outline (<gun>_outline.geo.json, its
# textures and render controllers). Run after gen_guns.py.
# Usage (from the repository root): python tools/rp/gen_dropped_gun.py [resource_pack_dir]
import json, math, os, sys
import numpy as np
from PIL import Image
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
# order = xblockfire:gun_index 1..14, kGunOrder in GunConfigs.h; value: size on the ground, before LYING
ORDER = {'glock17': 0.35, 'deagle': 1.1, 'ak47': 1.2, 'm4a4': 0.55, 'awp': 0.7, 'p90': 1.1, 'sg200': 1.2,
         'ump45': 1.1, 'skorpion': 1.1, 'mdr': 1.1, 'm249': 1.1, 'ssg08': 1.1, 'sawed_off': 1.1, 'usp_s': 1.1}
LYING = 1.5 # every gun on the ground but the Glock is this much larger than its value above
SIZE = {g: round(s * (1 if g == 'glock17' else LYING), 4) for g, s in ORDER.items()}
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
# ---- visible bounds and outline, of all guns (gen_guns.py has written the others) ----
# The outline is a second geometry of which only the back faces are drawn (materials xbf_outline and xbf_outline_fade), so
# that it shows as a white rim where the gun itself is visible. It is not the gun's own surface pushed outwards: the models are
# made of many parts, and every joint between two of them would get a rim as well. It is the outline of the whole gun as seen
# from its side (the side that lies on top), widened by the rim: walls around it, a rim wider than the gun is thick there,
# and a flat rim at the lower edge of the gun. Its width is fixed in blocks and gets thinner on the screen with distance, so
# there is one geometry for each range of distances.
WIDTHS = [0.007, 0.018, 0.045] # blocks: about 1.4 to 3.5 pixels at 1080p (field of view 70) in its range
NEAR = [4, 10]                 # distance at which the next width takes over
FADE_FROM, GONE_AT, FADE_ALPHA = 16, 24, [204, 153, 102, 51] # one texture for each step of the fading
FLOOR = 0.002                  # blocks: the flat rim lies at least this far above the floor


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


def profile(triangles, width, cell):
    """The triangles (rows of u, v, height) seen along the height axis, on a grid: the distance of each point of the grid to
    them, and the lowest and highest height near it."""
    low = triangles[:, :, :2].min(axis=(0, 1)) - width - 3 * cell
    high = triangles[:, :, :2].max(axis=(0, 1)) + width + 3 * cell
    u, v = (np.arange(low[i], high[i] + cell, cell) for i in (0, 1))
    distance = np.full((len(u), len(v)), 1e9)
    bottom, top = np.full_like(distance, 1e9), np.full_like(distance, -1e9)
    reach = width + 2 * cell
    for t in triangles:
        first = np.searchsorted(u, t[:, 0].min() - reach), np.searchsorted(v, t[:, 1].min() - reach)
        last = np.searchsorted(u, t[:, 0].max() + reach), np.searchsorted(v, t[:, 1].max() + reach)
        here = (slice(first[0], last[0]), slice(first[1], last[1]))
        p = np.stack(np.meshgrid(u[here[0]], v[here[1]], indexing='ij'), axis=-1)
        nearest, sides = np.full(p.shape[:2], 1e9), []
        for a, b in ((t[0, :2], t[1, :2]), (t[1, :2], t[2, :2]), (t[2, :2], t[0, :2])):
            edge, off = b - a, p - a
            along = np.clip(off @ edge / max(edge @ edge, 1e-12), 0, 1)
            nearest = np.minimum(nearest, np.linalg.norm(off - along[..., None] * edge, axis=-1))
            sides.append(edge[0] * off[..., 1] - edge[1] * off[..., 0])
        a, b = t[1, :2] - t[0, :2], t[2, :2] - t[0, :2]
        if abs(a[0] * b[1] - a[1] * b[0]) > 1e-9: # not seen edge-on
            sides = np.array(sides)
            nearest[(sides >= 0).all(axis=0) | (sides <= 0).all(axis=0)] = 0
        distance[here] = np.minimum(distance[here], nearest)
        bottom[here] = np.where(nearest <= reach, np.minimum(bottom[here], t[:, 2].min()), bottom[here])
        top[here] = np.where(nearest <= reach, np.maximum(top[here], t[:, 2].max()), top[here])
    return u, v, distance, bottom, top


def contours(u, v, field):
    """The closed lines where the field is 0, each with the negative side on its right."""
    # the edges of a cell, counter-clockwise from the one below, and from which to which the line goes
    lines = {1: [(3, 0)], 2: [(0, 1)], 3: [(3, 1)], 4: [(1, 2)], 6: [(0, 2)], 7: [(3, 2)], 8: [(2, 3)], 9: [(2, 0)],
             11: [(2, 1)], 12: [(1, 3)], 13: [(1, 0)], 14: [(0, 3)]}
    following, points = {}, {}
    inside = field < 0
    case = inside[:-1, :-1] + 2 * inside[1:, :-1] + 4 * inside[1:, 1:] + 8 * inside[:-1, 1:]
    for i, j in zip(*np.nonzero((case > 0) & (case < 15))):
        corner = [(i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1)]
        kind = int(case[i, j])
        if kind in (5, 10): # two opposite corners: joined when the middle of the cell is inside too
            joined = sum(field[c] for c in corner) < 0
            segments = ([(3, 2), (1, 0)] if joined else [(3, 0), (1, 2)]) if kind == 5 else \
                       ([(0, 3), (2, 1)] if joined else [(0, 1), (2, 3)])
        else:
            segments = lines[kind]
        for segment in segments:
            keys = []
            for side in segment:
                a, b = sorted((corner[side], corner[(side + 1) % 4]))
                s = field[a] / (field[a] - field[b])
                points[a, b] = np.array([u[a[0]] + s * (u[b[0]] - u[a[0]]), v[a[1]] + s * (v[b[1]] - v[a[1]])])
                keys.append((a, b))
            following[keys[0]] = keys[1]
    while following:
        key, loop = next(iter(following)), []
        while key in following:
            loop.append(points[key])
            key = following.pop(key)
        yield np.array(loop)


def simplified(loop, tolerance):
    """Ramer-Douglas-Peucker for a closed line."""
    def part(line):
        if len(line) < 3:
            return line[:-1]
        edge, off = line[-1] - line[0], line - line[0]
        along = np.clip(off @ edge / max(edge @ edge, 1e-12), 0, 1)
        away = np.linalg.norm(off - along[:, None] * edge, axis=1)
        i = int(away.argmax())
        if away[i] <= tolerance:
            return line[:1]
        return np.concatenate([part(line[:i + 1]), part(line[i:])])
    far = int(np.linalg.norm(loop - loop[0], axis=1).argmax())
    return np.concatenate([part(loop[:far + 1]), part(np.concatenate([loop[far:], loop[:1]]))])


def outline(bones, name, width, floor):
    """The geometry of the outline, `width` and `floor` in model units. It has the bones of the gun, so that it turns with them,
    and its mesh is in the space of the first bone that has a part of the gun."""
    parts = [b for b in bones if 'poly_mesh' in b or 'cubes' in b]
    turns = lambda b: [p['rotation'] for p in chain(bones, b['name']) if 'rotation' in p]
    assert all(turns(b) == turns(parts[0]) for b in parts), f'{name}: parts that are turned differently'
    triangles = np.array([t for b in parts for t in surface(b)])
    # the axis of this space that points up (or down) once the gun lies on its side
    origin = placed(bones, parts[0]['name'], np.zeros(3))
    up = int(np.argmax([abs(placed(bones, parts[0]['name'], e)[1] - origin[1]) for e in np.eye(3)]))
    a, b = [i for i in range(3) if i != up]
    middle = (triangles[:, :, up].min() + triangles[:, :, up].max()) / 2
    thick = (triangles[:, :, up].max() - triangles[:, :, up].min()) / 2
    flat = np.stack([triangles[:, :, a], triangles[:, :, b], triangles[:, :, up] - middle], axis=-1)
    cell = width / 3
    u, v, distance, bottom, top = profile(flat, width, cell)

    positions, seen, polys = [], {}, []
    def corner(point, h):
        p = [0.0] * 3
        p[a], p[b], p[up] = point[0], point[1], middle + h
        p = tuple(round(float(c), 3) + 0.0 for c in p)
        if p not in seen:
            seen[p] = len(positions)
            positions.append(list(p))
        return seen[p]
    def quad(ids, outwards):
        """Wound so that the cross product points inwards, as the guns are (the file is mirrored)."""
        p = np.array([positions[i] for i in ids])
        if sum(np.cross(p[i], p[(i + 1) % 4]) for i in range(4)) @ outwards > 0:
            ids = ids[::-1]
        polys.append([[i, 0, 0] for i in ids])
    def direction(flat_direction, h=0.0):
        p = np.zeros(3)
        p[a], p[b], p[up] = flat_direction[0], flat_direction[1], h
        return p

    for loop in contours(u, v, distance - width):
        loop = simplified(loop, width / 4)
        if len(loop) < 3:
            continue
        x, y = loop[:, 0], loop[:, 1]
        if x @ np.roll(y, -1) - y @ np.roll(x, -1) > 0:
            continue # around a hole of the gun, whose walls would fill it
        along = np.roll(loop, -1, axis=0) - loop
        along /= np.maximum(np.linalg.norm(along, axis=1), 1e-9)[:, None]
        out = np.stack([-along[:, 1], along[:, 0]], axis=1) # away from what is inside, of each segment
        mean = out + np.roll(out, 1, axis=0)                # of each point
        mean /= np.maximum(np.linalg.norm(mean, axis=1), 1e-9)[:, None]
        inner = loop - mean * 2 * width
        at = [(np.abs(u - p[0]).argmin(), np.abs(v - p[1]).argmin()) for p in loop]
        low, high = [float(bottom[i]) for i in at], [float(top[i]) for i in at]
        for i in range(len(loop)):
            j = (i + 1) % len(loop)
            wall = [corner(loop[i], low[i] - width), corner(loop[j], low[j] - width), corner(loop[j], high[j] + width),
                    corner(loop[i], high[i] + width)]
            quad(wall, direction(out[i]))
            for side, edge in ((-1, low), (1, high)): # the flat rim; the upper one is never seen, whichever way up the gun lies
                hi, hj = (max(floor - thick, min(edge[k], thick - floor)) for k in (i, j))
                quad([corner(loop[i], hi), corner(loop[j], hj), corner(inner[j], hj), corner(inner[i], hi)], direction((0, 0), side))

    own = [{k: v for k, v in p.items() if k not in ('poly_mesh', 'cubes')} for p in reversed(chain(bones, parts[0]['name']))]
    own[-1]['poly_mesh'] = {'normalized_uvs': True, 'positions': positions, 'normals': [[0, 1, 0]], 'uvs': [[0.5, 0.5]],
                            'polys': polys}
    return {'description': {'identifier': name, 'texture_width': 16, 'texture_height': 16}, 'bones': own}


def write(path, value):
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        json.dump(value, f, separators=(',', ':'))


for g, size in SIZE.items():
    path = f'{DST}/{g}.geo.json'
    with open(path, encoding='utf-8') as f:
        d = json.load(f)
    geo = d['minecraft:geometry'][0]
    bones = geo['bones']
    points = extent(bones)
    # in blocks, as large as the model is drawn or written, whichever is more, and the widest outline
    reach = float(np.hypot(points[:, 0], points[:, 2]).max()) / 16 * max(size, 1) + 2 * WIDTHS[-1]
    top = float(points[:, 1].max()) / 16 * max(size, 1) + 2 * WIDTHS[-1]
    bounds = {'visible_bounds_width': math.ceil(2 * reach + 0.5), 'visible_bounds_height': max(2, math.ceil(2 * top + 1)),
              'visible_bounds_offset': [0, 0.5, 0]}
    geo['description'].update(bounds)
    write(path, d)
    hulls = [outline(bones, f'geometry.dropped_{g}_outline{i}', w * 16 / size, FLOOR * 16 / size)
             for i, w in enumerate(WIDTHS)]
    for hull in hulls:
        hull['description'].update(bounds)
    write(f'{DST}/{g}_outline.geo.json', {'format_version': '1.16.0', 'minecraft:geometry': hulls})

TEXTURES = 'textures/entity/xbf_gun_outline'
os.makedirs(os.path.join(RP, TEXTURES), exist_ok=True)
for i, alpha in enumerate([255] + FADE_ALPHA):
    Image.new('RGBA', (16, 16), (255, 255, 255, alpha)).save(os.path.join(RP, TEXTURES, f'level_{i}.png'))

INDEX = "q.property('xblockfire:gun_index')"
path = os.path.join(RP, 'entity/weapons/dropped_gun.entity.json')
doc = json.load(open(path, encoding='utf-8'))
desc = doc['minecraft:client_entity']['description']
desc['materials'] = {'default': 'entity_alphatest', 'outline': 'xbf_outline', 'outline_fade': 'xbf_outline_fade'}
levels = [f'outline_{i}' for i in range(len(FADE_ALPHA) + 1)]
desc['textures'] = {g: f'textures/models/gun/{g}' for g in ORDER}
desc['textures'].update({name: f'{TEXTURES}/level_{i}' for i, name in enumerate(levels)})
desc['geometry'] = {g: f'geometry.dropped_{g}' for g in ORDER}
desc['geometry'].update({f'{g}_outline{i}': f'geometry.dropped_{g}_outline{i}' for g in ORDER for i in range(len(WIDTHS))})
common = round(1.1 * LYING, 4) # the value of most guns
scale = str(common)
for i, s in reversed(list(enumerate(SIZE.values(), 1))):
    scale = scale if s == common else f'({INDEX} == {i} ? {s} : {scale})'
desc['scripts']['scale'] = scale
DISTANCE = 'q.distance_from_camera'
desc['render_controllers'] = [
    {'controller.render.xbf_dropped_gun': f"{INDEX} > 0"},
    {'controller.render.xbf_dropped_gun_outline': f"{INDEX} > 0 && {DISTANCE} < {FADE_FROM}"},
    {'controller.render.xbf_dropped_gun_outline_fade': f"{INDEX} > 0 && {DISTANCE} >= {FADE_FROM} && {DISTANCE} < {GONE_AT}"},
]
with open(path, 'w', encoding='utf-8', newline='\n') as f:
    f.write(json.dumps(doc, indent=2) + '\n')
path = os.path.join(RP, 'render_controllers/xbf_dropped_gun.render_controllers.json')
doc = json.load(open(path, encoding='utf-8'))
controllers = doc['render_controllers']
arrays = controllers['controller.render.xbf_dropped_gun']['arrays']
arrays['geometries']['Array.geos'] = [f'Geometry.{g}' for g in ORDER]
arrays['textures']['Array.texs'] = [f'Texture.{g}' for g in ORDER]
first = f"({INDEX} - 1) * {len(WIDTHS)}" # of this gun
width = f'{DISTANCE} < {NEAR[0]} ? 0 : ({DISTANCE} < {NEAR[1]} ? 1 : 2)'
hulls = [f'Geometry.{g}_outline{i}' for g in ORDER for i in range(len(WIDTHS))]
white = {'ignore_lighting': True}
controllers['controller.render.xbf_dropped_gun_outline'] = {
    'arrays': {'geometries': {'Array.hulls': hulls}},
    'geometry': f'Array.hulls[{first} + ({width})]',
    'materials': [{'*': 'Material.outline'}],
    'textures': ['Texture.outline_0'],
    **white,
}
step = (GONE_AT - FADE_FROM) / len(FADE_ALPHA)
controllers['controller.render.xbf_dropped_gun_outline_fade'] = {
    'arrays': {'geometries': {'Array.hulls': hulls}, 'textures': {'Array.levels': [f'Texture.{n}' for n in levels[1:]]}},
    'geometry': f'Array.hulls[{first} + {len(WIDTHS) - 1}]',
    'materials': [{'*': 'Material.outline_fade'}],
    'textures': [f'Array.levels[math.floor(math.clamp(({DISTANCE} - {FADE_FROM}) / {step}, 0, {len(FADE_ALPHA) - 1}))]'],
    **white,
}
with open(path, 'w', encoding='utf-8', newline='\n') as f:
    f.write(json.dumps(doc, indent=2) + '\n')
print('ok')
