#!/usr/bin/env bash
# Deploy XBlockFire (plugin + packs, the world on request) to a local LeviLamina BDS.
# Everything is checked first and copied next to its target as <name>.deploy-new; only when all of it is there are the
# old versions replaced. A run that fails or is interrupted leaves the server as it was.
set -euo pipefail

usage() {
  cat <<'TEXT'
Usage: scripts/deploy.sh [--update-world] [server_dir]     (default D:/MELON/Projects/MCBE/server)

  --update-world  replace the world with WORLD_SRC; the old one is kept as worlds/xblockfire.backup-<time>

WORLD_SRC: worlds/xblockfire of the extracted release zip. Needed with --update-world and when the server has no
world yet; otherwise the world is not touched, apart from its packs.
TEXT
}

fail() { echo "error: $*" >&2; exit 1; }

SERVER=""
UPDATE_WORLD=""
for arg in "$@"; do
  case "$arg" in
    --update-world) UPDATE_WORLD=1 ;;
    -h | --help) usage; exit 0 ;;
    -*) usage >&2; fail "unknown option $arg" ;;
    "") fail "the server directory is empty" ;;
    *) [ -z "$SERVER" ] || fail "more than one server directory: $SERVER, $arg"; SERVER="${arg%/}" ;;
  esac
done
SERVER="${SERVER:-D:/MELON/Projects/MCBE/server}"

ROOT="${XBF_ROOT:-$(cd "$(dirname "$0")/.." && pwd)}"
WORLD_NAME="xblockfire"
WORLD_SRC="${WORLD_SRC:-}"
WORLD_SRC="${WORLD_SRC%/}"
WORLD_DIR="$SERVER/worlds/$WORLD_NAME"
BIN="$ROOT/bin/xblockfire"
PROPERTIES="$SERVER/server.properties"
# not .new / .old: someone may have a backup with such a name
NEW=".deploy-new"
OLD=".deploy-old"

# ---- checks: nothing is changed before all of them have passed ----

# a world whose copy was interrupted misses one of these
is_world() { [ -s "$1/level.dat" ] && [ -s "$1/db/CURRENT" ]; }

# the version in the header of a pack manifest, on any number of lines
pack_version() {
  tr -d '\r\n' < "$ROOT/packs/$1/manifest.json" \
    | sed -nE 's/.*"header"[^{]*\{([^}]*)\}.*/\1/p' \
    | sed -nE 's/.*"version"[[:space:]]*:[[:space:]]*(\[[[:space:]]*[0-9]+[[:space:]]*,[[:space:]]*[0-9]+[[:space:]]*,[[:space:]]*[0-9]+[[:space:]]*\]).*/\1/p' \
    | tr -d '[:space:]'
}

[ -d "$SERVER" ] || fail "server directory not found: $SERVER"
[ -f "$PROPERTIES" ] || [ -f "$PROPERTIES$OLD" ] || fail "$PROPERTIES not found: is this the directory of a Bedrock Dedicated Server?"

for file in xblockfire.dll manifest.json; do
  [ -s "$BIN/$file" ] || fail "$BIN/$file not found: run xmake first"
done

for pack in behavior_pack resource_pack; do
  [ -f "$ROOT/packs/$pack/manifest.json" ] || fail "$ROOT/packs/$pack/manifest.json not found"
done
BP_VERSION="$(pack_version behavior_pack)"
RP_VERSION="$(pack_version resource_pack)"
[ -n "$BP_VERSION" ] || fail "no readable header version in packs/behavior_pack/manifest.json"
[ -n "$RP_VERSION" ] || fail "no readable header version in packs/resource_pack/manifest.json"

COPY_WORLD="$UPDATE_WORLD"
if [ ! -e "$WORLD_DIR" ]; then
  COPY_WORLD=1
elif [ -z "$UPDATE_WORLD" ] && ! is_world "$WORLD_DIR"; then
  fail "$WORLD_DIR is incomplete: replace it with --update-world and WORLD_SRC"
fi
if [ -n "$COPY_WORLD" ]; then
  [ -n "$WORLD_SRC" ] || fail "a world is needed: set WORLD_SRC to worlds/xblockfire of the extracted release zip"
  is_world "$WORLD_SRC" || fail "WORLD_SRC is not a complete world: $WORLD_SRC"
  [ ! "$WORLD_SRC" -ef "$WORLD_DIR" ] || fail "WORLD_SRC is the world of the server itself"
fi

# LeviLamina >= 26.60 loads from mods/, older versions from plugins/
MODS="$SERVER/mods"
if [ ! -d "$MODS" ] && [ -d "$SERVER/plugins" ]; then MODS="$SERVER/plugins"; fi
MOD_DIR="$MODS/xblockfire"

# Windows does not let anyone write to these files while a server runs; opening them does not change them
for file in "$SERVER"/bedrock_server*.exe "$MOD_DIR/xblockfire.dll" "$WORLD_DIR/db/LOCK"; do
  [ ! -e "$file" ] || { : >> "$file"; } 2> /dev/null || fail "$file is in use or read-only: stop the server first"
done

# ---- copy next to the targets, then swap ----

TARGETS=() # what gets replaced
KEPT=()    # where the old version of each target goes
EXISTED=() # whether there was one
CREATED=() # directories that were missing
SWAPPING=""
DONE=""

add_target() { # add_target <path> [<name for the old version>]
  TARGETS+=("$1")
  KEPT+=("${2:-$1$OLD}")
  if [ -e "$1" ]; then EXISTED+=(1); else EXISTED+=(""); fi
}

make_dir() {
  [ ! -d "$1" ] || return 0
  CREATED+=("$1")
  mkdir "$1"
}

# a virus scanner may hold new files for a moment
move() {
  local try
  for try in 1 2 3 4; do
    if mv -T "$1" "$2" 2> /dev/null; then return 0; fi
    sleep 0.5
  done
  mv -T "$1" "$2"
}

finish() {
  local status=$? restored=1 i target
  trap - EXIT
  trap '' HUP INT TERM
  set +e
  if [ -z "$DONE" ]; then
    for ((i = ${#TARGETS[@]} - 1; i >= 0; i--)); do
      target="${TARGETS[i]}"
      if [ -n "$SWAPPING" ]; then
        if [ -e "${KEPT[i]}" ]; then
          rm -rf "$target"
          move "${KEPT[i]}" "$target" || { restored=""; echo "error: could not put $target back, it is now ${KEPT[i]}" >&2; }
        elif [ -z "${EXISTED[i]}" ]; then
          rm -rf "$target"
        fi
      fi
      rm -rf "$target$NEW"
    done
    if [ -n "$COPY_WORLD" ]; then rm -rf "$WORLD_DIR$NEW"; fi
    for ((i = ${#CREATED[@]} - 1; i >= 0; i--)); do rmdir "${CREATED[i]}" 2> /dev/null; done
    [ -z "$restored" ] || echo "error: not deployed, $SERVER is as it was" >&2
  fi
  exit "$status"
}

BACKUP="$WORLD_DIR.backup-$(date +%Y%m%d-%H%M%S)"
[ ! -e "$BACKUP" ] || fail "$BACKUP exists already"

# what a killed run has left behind; an old version whose target is missing goes back
stale=("$PROPERTIES" "$WORLD_DIR"/{behavior,resource}_packs/xblockfire "$WORLD_DIR"/world_{behavior,resource}_packs.json)
for file in "$BIN"/*; do stale+=("$MOD_DIR/${file##*/}"); done
for target in "${stale[@]}"; do
  if [ -e "$target$OLD" ] && [ ! -e "$target" ]; then move "$target$OLD" "$target"; fi
  rm -rf "$target$NEW" "$target$OLD"
done
rm -rf "$WORLD_DIR$NEW"

trap finish EXIT
trap 'exit 129' HUP
trap 'exit 130' INT
trap 'exit 143' TERM

# world and packs
if [ -n "$COPY_WORLD" ]; then
  echo "copying the world ..."
  make_dir "$SERVER/worlds"
  add_target "$WORLD_DIR" "$BACKUP"
  cp -r "$WORLD_SRC" "$WORLD_DIR$NEW"
  # the packs go into the new world before it takes its place
  WORLD="$WORLD_DIR$NEW"
  suffix=""
  rm -rf "$WORLD"/{behavior,resource}_packs/xblockfire
  mkdir -p "$WORLD"/{behavior,resource}_packs
else
  WORLD="$WORLD_DIR"
  suffix="$NEW"
  for kind in behavior resource; do
    make_dir "$WORLD/${kind}_packs"
    add_target "$WORLD/${kind}_packs/xblockfire"
    add_target "$WORLD/world_${kind}_packs.json"
  done
fi
cp -r "$ROOT/packs/behavior_pack" "$WORLD/behavior_packs/xblockfire$suffix"
cp -r "$ROOT/packs/resource_pack" "$WORLD/resource_packs/xblockfire$suffix"
cat > "$WORLD/world_behavior_packs.json$suffix" <<JSON
[
  { "pack_id": "3adbd2b2-161a-40f3-95e5-cecd2c636643", "version": $BP_VERSION }
]
JSON
cat > "$WORLD/world_resource_packs.json$suffix" <<JSON
[
  { "pack_id": "c0b3637a-e214-4d7e-881b-6b2ecf9b209b", "version": $RP_VERSION }
]
JSON

# plugin, file by file: config/ in the same directory stays
make_dir "$MODS"
make_dir "$MOD_DIR"
for file in "$BIN"/*; do
  add_target "$MOD_DIR/${file##*/}"
  cp -r "$file" "$MOD_DIR/${file##*/}$NEW"
done

# server.properties: replaces the value of a key, or adds the key
set_prop() {
  if grep -q "^[[:space:]]*$1[[:space:]]*=" "$PROPERTIES$NEW"; then
    sed -i "s/^[[:space:]]*$1[[:space:]]*=.*/$1=$2/" "$PROPERTIES$NEW"
  else
    echo "$1=$2" >> "$PROPERTIES$NEW"
  fi
}
add_target "$PROPERTIES"
# with plain line endings, also after the last line
{ tr -d '\r' < "$PROPERTIES" && echo; } | sed -e '$ { /^$/d }' > "$PROPERTIES$NEW"
set_prop level-name "$WORLD_NAME"
set_prop texturepack-required true
set_prop transport nethernet
# the maps are up to 128 blocks wide; more only delays the chunks around a player who is teleported to another map
set_prop view-distance 12
# chunks: a grenade further away from every player stops in the air; thrown in a run and a jump it flies 80 blocks
set_prop tick-distance 6
set_prop content-log-console-output-enabled true

SWAPPING=1
for i in "${!TARGETS[@]}"; do
  if [ -n "${EXISTED[i]}" ]; then move "${TARGETS[i]}" "${KEPT[i]}"; fi
  move "${TARGETS[i]}$NEW" "${TARGETS[i]}"
done
DONE=1

for old in "${KEPT[@]}"; do
  [ "$old" != "$BACKUP" ] || continue
  rm -rf "$old" || echo "warning: could not delete $old" >&2
done

echo "deployed to $SERVER (behavior pack $BP_VERSION, resource pack $RP_VERSION)"
if [ -e "$BACKUP" ]; then
  echo "world: replaced, the old one is $BACKUP"
elif [ -n "$COPY_WORLD" ]; then
  echo "world: installed"
elif [ -n "$WORLD_SRC" ]; then
  echo "warning: WORLD_SRC was not used, the world exists already: add --update-world to replace it" >&2
else
  echo "world: not changed; to install the maps of a new release use --update-world with WORLD_SRC"
fi
