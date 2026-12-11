#!/bin/sh
set -eu
cd "$(dirname "$0")"
base_revision=c191340ae6b302e0eb8bd5645d76b09b946ba83e
base_dir=${FM1_BASE_DIR:-.deps/fm1-base}
if [ ! -d "$base_dir/.git" ]; then
    mkdir -p "$(dirname "$base_dir")"
    git clone --no-checkout https://github.com/charlesvestal/fm1-base.git "$base_dir"
    git -C "$base_dir" checkout --detach "$base_revision"
    git -C "$base_dir" submodule update --init --recursive
fi
python3 tools/make_samples.py sounds/animals app/samples_gen.h
exec python3 "$base_dir/tools/build.py" app "$@"
