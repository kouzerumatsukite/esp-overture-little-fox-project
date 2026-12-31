#!/usr/bin/env bash
# Source this with the extracted bundle path. The consumer uses setup-python
# with the same major/minor and runs on the same Ubuntu image/architecture.
tlfs_activate_tools() {
  local root compiler
  root=$(realpath "$1")
  compiler=$(<"$root/compiler-path")
  [[ "$compiler" != /* && "$compiler" != *..* && -x "$root/$compiler/xtensa-lx106-elf-gcc" ]] || {
    echo "Invalid cached compiler path" >&2; return 1;
  }
  [[ "$(python -c 'import sys; print(".".join(map(str,sys.version_info[:2])))')" == "$(<"$root/python-abi")" ]] || {
    echo "Python ABI differs from tool bundle" >&2; return 1;
  }
  export PATH="$root/bin:$root/$compiler:$PATH"
  export PYTHONPATH="$root/python${PYTHONPATH:+:$PYTHONPATH}"
  if [[ -n "${GITHUB_PATH:-}" ]]; then
    printf '%s\n' "$root/$compiler" "$root/bin" >> "$GITHUB_PATH"
    printf 'PYTHONPATH=%s\n' "$PYTHONPATH" >> "$GITHUB_ENV"
  fi
}
tlfs_check_tools() {
  local tmp
  tmp=$(mktemp -d)
  if ! printf '#include <stdint.h>\n#include <string.h>\nuint32_t check(uint32_t a) { return a+1; }\n' |
    xtensa-lx106-elf-gcc -ffreestanding -x c -c -o "$tmp/check.o" - ||
    ! xtensa-lx106-elf-readelf -h "$tmp/check.o" | grep -qi Xtensa; then
    rm -rf "$tmp"; return 1
  fi
  rm -rf "$tmp"
  python -c 'import numpy, cv2, cairocffi, matplotlib; print("Python tools:", numpy.__version__, cv2.__version__, cairocffi.__version__, matplotlib.__version__)'
  xtensa-lx106-elf-gcc --version | head -1
  esptool version
}
