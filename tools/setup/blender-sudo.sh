#!/usr/bin/env bash
# Blender optical bench dependencies for Ubuntu/Kubuntu 24.04.
# sudo bash tools/setup/blender-sudo.sh
# bash tools/setup/blender-sudo.sh --check  # no installation, run as your user
set -euo pipefail
trap 'echo "Blender setup failed at line $LINENO. Fix the reported error and rerun." >&2' ERR

setup_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
usage() {
    echo "Install: sudo bash $setup_dir/blender-sudo.sh"
    echo "Check only: bash $setup_dir/blender-sudo.sh --check"
}
if (( $# > 1 )); then usage >&2; exit 2; fi
case "${1:-}" in
    --help|-h) usage; exit 0 ;;
    --check)
        if (( EUID == 0 )); then
            echo "Run --check as your normal user, without sudo." >&2
            exit 1
        fi
        if [[ ! -x /usr/bin/blender ]]; then
            echo "Missing /usr/bin/blender. Run the install command first." >&2
            exit 1
        fi
        # A fresh scene and CPU rendering need neither an interactive display nor GPU drivers.
        exec /usr/bin/blender --background --factory-startup --threads 2 \
            --python-exit-code 1 --python "$setup_dir/blender-smoke.py"
        ;;
    '') ;;
    *) usage >&2; exit 2 ;;
esac

if (( EUID != 0 )); then usage >&2; exit 1; fi
setup_user="${SUDO_USER:-}"
if [[ -z "$setup_user" || "$setup_user" == root ]]; then
    echo "Run via sudo from your normal account so the render check runs as that user." >&2
    exit 1
fi
id "$setup_user" >/dev/null
source /etc/os-release
case " ${ID:-} ${ID_LIKE:-} " in
    *" ubuntu "*) ;;
    *) echo "This installer targets Ubuntu/Kubuntu 24.04." >&2; exit 1 ;;
esac
if [[ "${VERSION_ID:-}" != 24.04 ]]; then
    echo "This installer targets Ubuntu/Kubuntu 24.04; found ${VERSION_ID:-unknown}." >&2
    exit 1
fi
[[ -r "$setup_dir/blender-smoke.py" ]]

# Use the distribution's signed packages and their dependencies. Rerunnable;
# this does not perform a general system upgrade or install a separate Python environment.
apt-get update
apt-get install -y --no-install-recommends blender

# Only apt runs as root. The check writes to a new user-owned temporary directory.
runuser -u "$setup_user" -- bash "$setup_dir/blender-sudo.sh" --check
echo "Blender setup complete. Launch the GUI with /usr/bin/blender as your normal user."
