#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
STUB="$ROOT/tests/host_stubs"
FW="$ROOT/Firmware/STARBOY"
CXX="${CXX:-g++}"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
"$CXX" -std=c++17 -fsanitize=address,undefined -I"$STUB" -I"$FW" "$ROOT/tests/host_morph_test.cpp" -o "$TMP/morph"
"$TMP/morph"
"$CXX" -std=c++17 -I"$STUB" -I"$FW" "$ROOT/tests/host_face_test.cpp" -o "$TMP/face"
"$TMP/face"
"$CXX" -std=c++17 -I"$STUB" -I"$FW" "$ROOT/tests/host_behavior_test.cpp" "$FW/StarboyBehavior.cpp" -o "$TMP/behavior"
"$TMP/behavior"
"$CXX" -std=c++17 -x c++ -I"$STUB" -I"$FW" -c "$FW/STARBOY.ino" -o "$TMP/main.o"
"$CXX" -std=c++17 -I"$STUB" -I"$FW" -c "$FW/XiaoZhiBridge.cpp" -o "$TMP/xiaozhi.o"
python3 -m py_compile "$ROOT/STARBOY_Studio/pixel_converter/pixel_to_geometry.py" "$ROOT/STARBOY_Studio/pixel_converter/geometry_studio.py" "$ROOT/STARBOY_Studio/starboy_studio.py"
echo "PASS: host geometry, morph interruption, behavior, sketch syntax and converter checks"
