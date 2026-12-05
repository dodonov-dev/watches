#!/usr/bin/env bash
# Official Blender 4.0.2 build for hosts whose distro Blender is not 4.0.x (e.g. Ubuntu 26.04 -> 5.0.1).
# The optical bench (tools/optics/scene.py) is validated on the 4.0 API only.
# sudo bash tools/setup/blender-official-sudo.sh
# Installs /opt/blender-4.0.2 and links /usr/bin/blender to it (only if that path is free or already ours),
# so every documented command (blender-sudo.sh --check, compare.py's default) works unchanged.
set -euo pipefail
trap 'echo "Blender setup failed at line $LINENO. Fix the reported error and rerun." >&2' ERR

version=4.0.2
archive="blender-$version-linux-x64.tar.xz"
sha256=5583a5588736da8858c522ef17fff5d73be59c47a6fe91ad29c6f3263e22086a  # official blender-4.0.2.sha256
mirrors=(
    "https://download.blender.org/release/Blender4.0"
    "https://mirrors.dotsrc.org/blender/release/Blender4.0"
    "https://ftp.nluug.nl/pub/graphics/blender/release/Blender4.0"
)
prefix=/opt/blender-$version
link=/usr/bin/blender
setup_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"

if (( EUID != 0 )); then echo "Run: sudo bash $setup_dir/blender-official-sudo.sh" >&2; exit 1; fi
setup_user="${SUDO_USER:-}"
if [[ -z "$setup_user" || "$setup_user" == root ]]; then
    echo "Run via sudo from your normal account so the render check runs as that user." >&2
    exit 1
fi
[[ "$(uname -m)" == x86_64 ]] || { echo "Official build is x86_64 only." >&2; exit 1; }
if dpkg -S "$link" >/dev/null 2>&1; then
    echo "$link belongs to a package ($(dpkg -S "$link" | cut -d: -f1)); remove it (apt remove blender) first." >&2
    exit 1
fi

# Runtime libraries of the official build (X11/Wayland/GL); headless rendering needs them loadable too.
apt-get update
apt-get install -y --no-install-recommends ca-certificates curl xz-utils \
    libx11-6 libxi6 libxxf86vm1 libxfixes3 libxrender1 libxext6 libxkbcommon0 \
    libsm6 libice6 libgl1 libegl1 libwayland-client0 libdecor-0-0

if [[ ! -x "$prefix/blender" ]]; then
    work="$(mktemp -d)"
    trap 'rm -rf "$work"' EXIT
    got=
    for m in "${mirrors[@]}"; do
        echo "Downloading $m/$archive"
        if curl -fL --retry 3 -A "Mozilla/5.0" -o "$work/$archive" "$m/$archive" &&
           echo "$sha256  $work/$archive" | sha256sum -c --quiet -; then
            got=1; break
        fi
        echo "Failed or checksum mismatch from $m; trying next mirror." >&2
        rm -f "$work/$archive"
    done
    [[ -n "$got" ]] || { echo "Could not fetch a verified $archive." >&2; exit 1; }
    tar -xJf "$work/$archive" -C "$work"
    rm -rf "$prefix.partial"
    mv "$work/blender-$version-linux-x64" "$prefix.partial"
    chown -R root:root "$prefix.partial"
    mv "$prefix.partial" "$prefix"
fi

if [[ -e "$link" && "$(readlink -f "$link")" != "$prefix/blender" ]]; then
    echo "$link exists and is not $prefix/blender; leaving it. Use --blender $prefix/blender." >&2
    exit 1
fi
ln -sfn "$prefix/blender" "$link"

runuser -u "$setup_user" -- "$link" --version | head -1
runuser -u "$setup_user" -- bash "$setup_dir/blender-sudo.sh" --check
echo "Blender $version installed in $prefix, linked as $link."
