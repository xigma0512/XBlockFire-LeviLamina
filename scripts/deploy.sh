#!/usr/bin/env bash
# Deploy XBlockFire (plugin + packs + world) to a local LeviLamina BDS.
# Usage: scripts/deploy.sh [server_dir]   (default D:/MELON/Projects/MCBE/server)
set -euo pipefail
ROOT="${XBF_ROOT:-$(cd "$(dirname "$0")/.." && pwd)}"
SERVER="${1:-D:/MELON/Projects/MCBE/server}"
WORLD_NAME="xblockfire"
WORLD_SRC="${WORLD_SRC:-}"
WORLD_DIR="$SERVER/worlds/$WORLD_NAME"

if [ ! -d "$WORLD_DIR" ]; then
  if [ -z "$WORLD_SRC" ]; then echo "world missing: set WORLD_SRC to worlds/xblockfire of the extracted release zip" >&2; exit 1; fi
  mkdir -p "$SERVER/worlds"
  cp -r "$WORLD_SRC" "$WORLD_DIR"
fi

# mod first: a running server locks the DLL, and the script then stops before it changes anything else
# (LeviLamina >= 26.60 loads from mods/, older versions from plugins/)
MOD_DIR="mods"
if [ ! -d "$SERVER/mods" ] && [ -d "$SERVER/plugins" ]; then MOD_DIR="plugins"; fi
if [ -d "$ROOT/bin/xblockfire" ]; then
  mkdir -p "$SERVER/$MOD_DIR/xblockfire"
  cp -r "$ROOT/bin/xblockfire/." "$SERVER/$MOD_DIR/xblockfire/"
else
  echo "warning: bin/xblockfire not found, run xmake first" >&2
fi

# packs (world-scoped); the versions come from the manifests
pack_version() { sed -n 's/.*"version": *\(\[[^]]*\]\).*/\1/p' "$ROOT/packs/$1/manifest.json" | head -n 1; }
rm -rf "$WORLD_DIR/behavior_packs/xblockfire" "$WORLD_DIR/resource_packs/xblockfire"
mkdir -p "$WORLD_DIR/behavior_packs" "$WORLD_DIR/resource_packs"
cp -r "$ROOT/packs/behavior_pack" "$WORLD_DIR/behavior_packs/xblockfire"
cp -r "$ROOT/packs/resource_pack" "$WORLD_DIR/resource_packs/xblockfire"
cat > "$WORLD_DIR/world_behavior_packs.json" <<JSON
[
  { "pack_id": "3adbd2b2-161a-40f3-95e5-cecd2c636643", "version": $(pack_version behavior_pack) }
]
JSON
cat > "$WORLD_DIR/world_resource_packs.json" <<JSON
[
  { "pack_id": "c0b3637a-e214-4d7e-881b-6b2ecf9b209b", "version": $(pack_version resource_pack) }
]
JSON

# server.properties
P="$SERVER/server.properties"
sed -i "s/^level-name=.*/level-name=$WORLD_NAME/" "$P"
sed -i "s/^texturepack-required=.*/texturepack-required=true/" "$P"
# the maps are up to 128 blocks wide; more only delays the chunks around a player who is teleported to another map
sed -i "s/^view-distance=.*/view-distance=12/" "$P"
sed -i "s/^content-log-console-output-enabled=.*/content-log-console-output-enabled=true/" "$P"

echo "deployed to $SERVER"
