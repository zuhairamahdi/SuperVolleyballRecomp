#!/bin/sh
set -eu

repo_dir=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
bin_dir="$repo_dir/build/bin"
executable="$bin_dir/SuperVolleyballRecomp"

if [ ! -x "$executable" ]; then
    printf 'Build SuperVolleyballRecomp before running this script.\n' >&2
    exit 1
fi
if [ ! -r "$repo_dir/game/game.bin" ]; then
    printf 'Missing cartridge ROM at %s/game/game.bin\n' "$repo_dir" >&2
    exit 1
fi

cd -- "$bin_dir"
exec "$executable" "$repo_dir/game/game.bin" --no-launcher "$@"
