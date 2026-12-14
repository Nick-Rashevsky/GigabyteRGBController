#!/usr/bin/env bash
set -euo pipefail

target=$1
out=$(mkdir -p "$2" && realpath "$2")
root=$(git -C "$(dirname "$0")" rev-parse --show-toplevel)
case "$target" in
    debian13|appimage) image=debian:13 ;;
    ubuntu2604) image=ubuntu:26.04 ;;
    fedora44) image=fedora:44 ;;
    opensuse160) image=registry.opensuse.org/opensuse/leap:16.0 ;;
    arch) image=archlinux:base-devel ;;
    *) printf 'Unknown target %s\n' "$target" >&2; exit 1 ;;
esac
scratch=$(mktemp -d)
trap 'rm -rf "$scratch"' EXIT
version=$(git -C "$root" show HEAD:CMakeLists.txt | sed -nE 's/^ *VERSION ([0-9]+\.[0-9]+\.[0-9]+)$/\1/p')
test -n "$version"
git -C "$root" archive --prefix="GigabyteRGBController-$version/" HEAD \
    | gzip -n > "$scratch/GigabyteRGBController-$version.tar.gz"
cp "$root/packaging/ci/"{container,smoke}.sh "$scratch/"
flags=()
if [[ -n ${GRC_CONTAINER_CA:-} ]]; then
    flags+=(--mount "type=bind,src=$(realpath "$GRC_CONTAINER_CA"),dst=/run/grc-ca.pem,readonly")
fi
for phase in build verify; do
    docker run --rm --platform linux/amd64 "${flags[@]}" \
        --mount "type=bind,src=$scratch,dst=/input,readonly" \
        --mount "type=bind,src=$out,dst=/output" \
        -e CMAKE_BUILD_PARALLEL_LEVEL="${CMAKE_BUILD_PARALLEL_LEVEL:-4}" \
        "$image" bash /input/container.sh "$target" "$phase"
done
(cd "$out" && find . -maxdepth 1 -type f ! -name SHA256SUMS -printf '%f\0' \
    | sort -z | xargs -0 sha256sum > SHA256SUMS)
