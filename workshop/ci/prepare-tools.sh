#!/usr/bin/env bash
# Prepare one relocatable bundle. No package installation happens on consumers.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
profile=${1:?apt or quick}
archive=$(realpath -m "${2:?output archive}")
mkdir -p "$(dirname "$archive")"
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
root="$tmp/tools"; mkdir -p "$root"/{xtensa,python,bin} "$tmp/debs"
case "$profile" in
  apt)
    if [[ -n "${TLFS_APT_PACKAGE_DIR:-}" ]]; then
      # For offline/local parity tests using the same set of downloaded debs.
      cp "$TLFS_APT_PACKAGE_DIR"/*.deb "$tmp/debs/"
    else
      sudo apt-get -o Acquire::Retries=3 -o Acquire::http::Timeout=30 -o Acquire::https::Timeout=30 update
      (cd "$tmp/debs"; apt-get -o Acquire::Retries=3 -o Acquire::http::Timeout=30 -o Acquire::https::Timeout=30 download \
        gcc-xtensa-lx106 binutils-xtensa-lx106 picolibc-xtensa-lx106-elf)
    fi
    for pkg in "$tmp/debs/"*.deb; do
      dpkg-deb -x "$pkg" "$root/xtensa"
      dpkg-deb -f "$pkg" Package Version >>"$root/package-versions.txt"
    done
    ;;
  quick)
    url=https://github.com/earlephilhower/esp-quick-toolchain/releases/download/3.2.0-gcc10.3/x86_64-linux-gnu.xtensa-lx106-elf-c791b74.230224.tar.gz
    curl --fail --location --retry 3 --connect-timeout 15 "$url" -o "$tmp/xtensa.tar.gz"
    tar -xzf "$tmp/xtensa.tar.gz" -C "$root/xtensa"
    printf '%s\n' "$url" > "$root/package-versions.txt"
    ;;
  *) echo "Unknown toolchain profile: $profile" >&2; exit 2;;
esac
compiler=$(find "$root/xtensa" -type f -name xtensa-lx106-elf-gcc -print -quit)
# Some toolchain distributions use a symlink for the driver.
if [[ -z "$compiler" ]]; then compiler=$(find "$root/xtensa" -name xtensa-lx106-elf-gcc -print -quit); fi
[[ -n "$compiler" && -x "$compiler" ]]
dirname "${compiler#"$root/"}" >"$root/compiler-path"
python -c 'import sys; print(".".join(map(str,sys.version_info[:2])))' >"$root/python-abi"
python -m pip --disable-pip-version-check install --retries 3 --timeout 30 --target "$root/python" -r "$here/requirements.txt"
cat >"$root/bin/esptool" <<'SH'
#!/usr/bin/env bash
exec python -m esptool "$@"
SH
chmod +x "$root/bin/esptool"
ln -s esptool "$root/bin/esptool.py"
# Validate from the same environment consumers will use; record versions.
# Don't publish setup's temporary paths into subsequent CI steps.
unset GITHUB_PATH GITHUB_ENV
source "$here/tool-env.sh"
tlfs_activate_tools "$root"
tlfs_check_tools
python -m pip list --path "$root/python" --format=freeze >>"$root/package-versions.txt"
# Archive modes and symlinks, not loose artifact files (which lose +x).
tar -czf "$archive" -C "$root" .
(cd "$(dirname "$archive")"; sha256sum "$(basename "$archive")" >"$(basename "$archive").sha256")
du -h "$archive"
