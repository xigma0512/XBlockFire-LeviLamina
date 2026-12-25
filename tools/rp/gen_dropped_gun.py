# Generates packs/resource_pack/models/entity/dropped_gun/<gun>.geo.json from the held-gun geometries:
# the gun is rolled onto its side about its barrel axis, centred on the entity origin and resting on y=0, under two
# wrapper bones (xbf_spin: kept as the root; xbf_tilt: the roll). Centres measured from the vertices.
# The guns of gen_guns.py get theirs from that script. Also writes the texture / geometry / scale lists of the entity.
# Usage (from the repository root): python tools/rp/gen_dropped_gun.py [resource_pack_dir]
import json, os, sys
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
# order = xblockfire:gun_index 1..14, kGunOrder in DroppedWeapons.cpp; value: size on the ground
ORDER = {'glock17': 0.35, 'deagle': 1.1, 'ak47': 1.2, 'm4a4': 0.55, 'awp': 0.7, 'p90': 1.1, 'sg200': 1.2,
         'ump45': 1.1, 'skorpion': 1.1, 'mdr': 1.1, 'm249': 1.1, 'ssg08': 1.1, 'sawed_off': 1.1, 'usp_s': 1.1}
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
    geo['description'].update(identifier=f'geometry.dropped_{g}', visible_bounds_width=3,
                              visible_bounds_height=2, visible_bounds_offset=[0, 0.5, 0])
    with open(f'{DST}/{g}.geo.json', 'w', encoding='utf-8', newline='\n') as f:
        json.dump(d, f, separators=(',', ':'))
INDEX = "q.property('xblockfire:gun_index')"
path = os.path.join(RP, 'entity/weapons/dropped_gun.entity.json')
doc = json.load(open(path, encoding='utf-8'))
desc = doc['minecraft:client_entity']['description']
desc['textures'] = {g: f'textures/models/gun/{g}' for g in ORDER}
desc['geometry'] = {g: f'geometry.dropped_{g}' for g in ORDER}
scale = '1.1'
for i, s in reversed(list(enumerate(ORDER.values(), 1))):
    scale = scale if str(s) == '1.1' else f'({INDEX} == {i} ? {s} : {scale})'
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
