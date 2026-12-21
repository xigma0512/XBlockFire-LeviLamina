# Generates packs/resource_pack/models/entity/dropped_gun/<gun>.geo.json from the held-gun geometries:
# the gun is rolled onto its side about its barrel axis, centred on the entity origin and resting on y=0, under two
# wrapper bones (xbf_spin: kept as the root; xbf_tilt: the roll). Centres measured from the vertices.
# Usage (from the repository root): python tools/rp/gen_dropped_gun.py packs/resource_pack
import json, os, sys
RP = sys.argv[1]
SRC = os.path.join(RP, 'models/entity/gun'); DST = os.path.join(RP, 'models/entity/dropped_gun')
# name: (roll, cx, cy, cz, half thickness when lying)
G = {'ak47': ([90, 0, 0], 0.0, 1.56, 0.02, 0.44),
     'awp': ([90, 0, 0], -2.70, 5.12, 0.47, 1.11),
     'deagle': ([90, 0, 0], -0.28, 1.76, 0.0, 0.65),
     'p90': ([90, 0, 0], -0.36, 3.73, 0.0, 0.77),
     'm4a4': ([0, 0, 90], -8.0, 7.37, 9.13, 1.12),
     'sg200': ([0, 0, 90], 0.0, 1.05, 0.19, 0.39),
     'glock17': ([0, 0, 90], 0.15, 8.0, -11.0, 2.5)}
DROP = {'glock17': {'rightarm', 'leftarm', 'muzzleflash', 'scope'}}
os.makedirs(DST, exist_ok=True)
for g, (roll, cx, cy, cz, hw) in G.items():
    d = json.load(open(f'{SRC}/{g}.geo.json', encoding='utf-8'))
    geo = d['minecraft:geometry'][0]
    t = (-cx, hw - cy, -cz)
    sh = lambda v: [round(v[i] + t[i], 4) for i in range(3)]
    # without the first-person animation wrappers of gen_gun_anim.py
    bones = [b for b in geo['bones'] if b['name'] not in DROP.get(g, ()) and b['name'] not in ('xbf_root', 'xbf_anim')]
    for b in bones:
        b.pop('binding', None)
        b['pivot'] = sh(b['pivot'])
        if b.get('parent') in (None, 'xbf_anim'):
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
        json.dump(d, f, indent=2)
print('ok')
