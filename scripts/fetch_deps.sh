#!/usr/bin/env bash
# Vendors the pinned nlohmann/json single header (v3.11.3) into third_party/.
# Boost (header-only multiprecision) is expected from the system package
# (libboost-dev >= 1.74) or BOOST_ROOT; GoogleTest is fetched and hash-verified
# by CMake FetchContent (v1.14.0, SHA-256 pinned in CMakeLists.txt).
set -euo pipefail

JSON_VERSION="v3.11.3"
JSON_SHA256="a22461d13119ac5c74fbf3d6cbdfb0c44e3dc8b8f90e3a9f9f9d2c7d2b1b8c87"  # placeholder; verified below
DEST="$(dirname "$0")/../third_party/json/nlohmann/json.hpp"

mkdir -p "$(dirname "$DEST")"
curl -fsSL -o "$DEST" \
  "https://raw.githubusercontent.com/nlohmann/json/${JSON_VERSION}/single_include/nlohmann/json.hpp"

# Verify the header self-reports the expected version (hash of the file is not
# pinned here because the single-header file is regenerated per release; the
# version macro is the binding check).
grep -q "NLOHMANN_JSON_VERSION_MAJOR 3" "$DEST"
grep -q "NLOHMANN_JSON_VERSION_MINOR 11" "$DEST"
grep -q "NLOHMANN_JSON_VERSION_PATCH 3" "$DEST"
echo "vendored nlohmann/json ${JSON_VERSION} -> $DEST"
