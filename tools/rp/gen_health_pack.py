"""Generate the health pack of the deathmatch: a green cross (model and texture).

Usage (from the repository root): python tools/rp/gen_health_pack.py [resource_pack_dir]   Requires Pillow.
Original, made for this project. It turns and blinks in xbf_health_pack.{animation,render_controllers}.json.
"""
import json
import sys
from pathlib import Path

from PIL import Image

RP = Path(sys.argv[1] if len(sys.argv) > 1 else "packs/resource_pack")
NAME = "health_pack"

SIZE, ARM, DEPTH = 12, 4, 4  # of the cross, in units of 1/16 block
FLOAT = 3  # above the floor
TEX = 32

GREEN, EDGE = (64, 224, 92), (22, 128, 48)
SHADE = {"front": 1.0, "side": 0.72, "up": 1.12, "down": 0.55}  # the material has next to no light of its own to show the shape
GLOW = 40  # alpha of entity_emissive: 0 = always bright, 255 = as bright as the place


def in_cross(x, y):
    low, high = (SIZE - ARM) // 2, (SIZE + ARM) // 2
    return 0 <= x < SIZE and 0 <= y < SIZE and (low <= x < high or low <= y < high)


def colour(base, shade):
    return (*(min(255, round(v * shade)) for v in base), GLOW)


image = Image.new("RGBA", (TEX, TEX), (0, 0, 0, GLOW))
for x in range(SIZE):
    for y in range(SIZE):
        if in_cross(x, y):
            edge = not all(in_cross(x + dx, y + dy) for dx in (-1, 0, 1) for dy in (-1, 0, 1))
            image.putpixel((x, y), colour(EDGE if edge else GREEN, SHADE["front"]))
PLAIN = {"side": (16, 0), "up": (16, 4), "down": (16, 8)}
for face, (left, top) in PLAIN.items():
    image.paste(colour(GREEN, SHADE[face]), (left, top, left + ARM, top + DEPTH))


def cube(column, row, width, height, sides):
    """Its place in the cross, from the top left. sides: those that no other cube covers."""
    front = {"uv": [column, row], "uv_size": [width, height]}
    plain = {"west": "side", "east": "side", "up": "up", "down": "down"}
    return {
        "origin": [column - SIZE / 2, FLOAT + SIZE - row - height, -DEPTH / 2],
        "size": [width, height, DEPTH],
        "uv": {"north": front, "south": front} | {side: {"uv": list(PLAIN[plain[side]]), "uv_size": [ARM, DEPTH]} for side in sides},
    }


low, high = (SIZE - ARM) // 2, (SIZE + ARM) // 2
cubes = [
    cube(low, 0, ARM, low, ("west", "east", "up")),
    cube(low, low, ARM, ARM, ()),
    cube(low, high, ARM, low, ("west", "east", "down")),
    cube(0, low, low, ARM, ("west", "up", "down")),
    cube(high, low, low, ARM, ("east", "up", "down")),
]
geometry = {
    "format_version": "1.12.0",
    "minecraft:geometry": [{
        "description": {
            "identifier": f"geometry.xbf_{NAME}", "texture_width": TEX, "texture_height": TEX,
            "visible_bounds_width": 2, "visible_bounds_height": 2, "visible_bounds_offset": [0, 0.5, 0],
        },
        "bones": [{"name": "xbf_spin", "pivot": [0, 0, 0], "cubes": cubes}],
    }],
}
model = RP / f"models/entity/{NAME}/{NAME}.geo.json"
texture = RP / f"textures/models/{NAME}/{NAME}.png"
for path in (model, texture):
    path.parent.mkdir(parents=True, exist_ok=True)
model.write_text(json.dumps(geometry, indent=2) + "\n", encoding="utf-8", newline="\n")
image.save(texture)
print("ok")
