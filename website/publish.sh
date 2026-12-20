#!/usr/bin/env bash
# Publishes endrts.com: builds the site (build_site.py), uploads the release files, checks their SHA-256 on the
# server, then uploads the pages. Runs from any machine with ssh access to the server as the user that owns the
# site's folder (no sudo).
#
#   website/publish.sh --version 0.1.0 --release <dist> --map "<.../Straight to Hormuz.endmap>" [--dry-run]
#   website/publish.sh --version 0.1.6 --release <dist> --map "<.../Straight to Hormuz.endmap>" --map "<.../Pripyat V3.endmap>" \
#       --map "<.../Bay of Pigs.endmap>"
#   website/publish.sh --version 0.1.0                      # pages only, every download "Coming soon"
#
# <dist> is the folder of scripts/release/package_release.py: END-<version>-*.zip/.dmg/.tar.gz and SHA256SUMS.txt.
# The maps are the release's own: the .endmap files inside its EndMaps.big (Maps\<name>\<name>.endmap), unchanged, so the
# site's files have the same SHA-256 as the copies the game ships with (the game then uses its own copy for a map link).
# Environment: END_SITE_HOST (ssh host, default "generals"), END_SITE_ROOT (default /var/www/endrts),
# END_SITE_URL (default https://endrts.com, only for the check at the end).
#
# Order: the files go first and are checked with sha256sum on the server; only then the pages, so a page never
# links to a file that is not there or not whole. The pages are synced with --delete; download/files/ is never
# deleted from (older versions stay downloadable).
#
# Map pages (map/<owner>/<map>/, build_site.py): the --map file goes onto its page too, as <map>.endmap with map.json,
# which the game reads for endrts://map/<owner>/<map>. Those files are checked against map.json on the server after
# the upload. Publishing without --map turns the map pages to "Coming soon" and removes their files.
# A --map file whose name is no page.json's "source" (e.g. "Straight-to-Hormuz.endmap" for
# "Straight to Hormuz.endmap") stops build_site.py before anything is uploaded.
set -euo pipefail

HERE="$(cd "$(dirname "$0")" && pwd)"
HOST="${END_SITE_HOST:-generals}"
ROOT="${END_SITE_ROOT:-/var/www/endrts}"
URL="${END_SITE_URL:-https://endrts.com}"
VERSION=""
RELEASE=""
MAPS=()
DRY_RUN=0

while [ $# -gt 0 ]; do
	case "$1" in
		--version) VERSION="$2"; shift 2 ;;
		--release) RELEASE="$2"; shift 2 ;;
		--map) MAPS+=("$2"); shift 2 ;;
		--dry-run) DRY_RUN=1; shift ;;
		-h|--help) sed -n '2,20p' "$0"; exit 0 ;;
		*) echo "publish.sh: unknown argument $1" >&2; exit 2 ;;
	esac
done
[ -n "$VERSION" ] || { echo "publish.sh: --version is required" >&2; exit 2; }

STAGE="$(mktemp -d "${TMPDIR:-/tmp}/endrts-site.XXXXXX")"
trap 'rm -rf "$STAGE"' EXIT

BUILD_ARGS=(--version "$VERSION" --out "$STAGE/site")
[ -n "$RELEASE" ] && BUILD_ARGS+=(--release "$RELEASE")
# Every --map goes to the build (since 16/12/2026 two: Hormuz and Pripyat V3; before, a second --map replaced the first
# and the guard below stopped the publish because Hormuz was missing).
for map in ${MAPS[@]+"${MAPS[@]}"}; do
	BUILD_ARGS+=(--map "$map")
done
python3 -I "$HERE/build_site.py" "${BUILD_ARGS[@]}"

SUMS="END-${VERSION}-SHA256SUMS.txt"
FILES="$STAGE/site/download/files"

# The server's folder must exist and be ours (the owner creates it once as root, see end-server docs/deploy.md).
if ! ssh "$HOST" "test -d '$ROOT' && test -w '$ROOT'"; then
	echo "publish.sh: $HOST:$ROOT is missing or not writable; it is created once as root (end-server docs/deploy.md)" >&2
	exit 1
fi

# Every file the server already lists for this version must be in this build too, or the pages would show
# it as "Coming soon" again: pass the same --release and --map every time (unchanged files are not re-sent).
REMOTE_NAMES="$(ssh "$HOST" "cat '$ROOT/download/files/$SUMS' 2>/dev/null" | sed -E 's/^[0-9a-f]{64} [ *]//' || true)"
if [ -n "$REMOTE_NAMES" ]; then
	while IFS= read -r name; do
		if [ ! -f "$FILES/$name" ]; then
			echo "publish.sh: $HOST already has '$name' of END $VERSION; pass it again (--release/--map)" >&2
			exit 1
		fi
	done <<< "$REMOTE_NAMES"
fi

RSYNC=(rsync -rtp --chmod=D755,F644 --human-readable --itemize-changes)
[ "$DRY_RUN" = 1 ] && RSYNC+=(--dry-run)

# 1. The release files, without --delete; partial uploads are kept aside until whole.
if [ -d "$FILES" ]; then
	ssh "$HOST" "mkdir -p '$ROOT/download/files'"
	"${RSYNC[@]}" --partial-dir=.rsync-partial "$FILES/" "$HOST:$ROOT/download/files/"
	if [ "$DRY_RUN" = 0 ]; then
		echo "Checking SHA-256 on $HOST:"
		ssh "$HOST" "cd '$ROOT/download/files' && sha256sum --check --strict '$SUMS'"
	fi
fi

# 2. The pages. download/files/ is excluded from both the copy and the delete.
"${RSYNC[@]}" --delete --exclude=/download/files/ "$STAGE/site/" "$HOST:$ROOT/"

[ "$DRY_RUN" = 1 ] && { echo "Dry run: nothing changed on $HOST."; exit 0; }

# 2b. The map pages' files on the server against their map.json (the game checks them the same way).
for manifest in "$STAGE"/site/map/*/*/map.json; do
	[ -f "$manifest" ] || continue
	folder="${manifest#"$STAGE/site/"}"
	folder="${folder%/map.json}"
	expected="$(python3 -I -c 'import json, sys; m = json.load(open(sys.argv[1])); print(m["sha256"] + "  " + m["file"])' "$manifest")"
	if ! ssh "$HOST" "cd '$ROOT/$folder' && echo '$expected' | sha256sum --check --strict --quiet"; then
		echo "publish.sh: $HOST:$ROOT/$folder does not match its map.json" >&2
		exit 1
	fi
	echo "$folder: the map file matches map.json."
done

# 3. What the world sees (works once Caddy serves the folder; a warning, not an error, before that).
if [ -d "$FILES" ]; then
	if curl -fsS "$URL/download/files/$SUMS" | cmp -s - "$FILES/$SUMS"; then
		echo "$URL/download/files/$SUMS matches."
	else
		echo "warning: $URL/download/files/$SUMS is not served yet or differs (is the new Caddyfile installed?)" >&2
	fi
fi
if curl -fsS "$URL/" | grep -q "Download END $VERSION"; then
	echo "$URL/ shows END $VERSION."
else
	echo "warning: $URL/ does not show END $VERSION yet (is the new Caddyfile installed?)" >&2
fi
echo "Published END $VERSION to $HOST:$ROOT."
