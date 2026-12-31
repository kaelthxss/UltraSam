#!/bin/bash
# Build UltraSam.dll (a Serious Sam Classics Patch plugin) with the Visual Studio 2022 build tools: ../BUILDING.md.
# Usage: ./build.sh            -> dist/Release_TSE107/UltraSam.dll
# $SUPERPROJECT:  Classics Patch's SDK (by default ../../SuperProject)
# $SERIOUSBRIDGE: SeriousBridge (by default this repository's submodule: git submodule update --init)
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
SP_POSIX="$(cd "${SUPERPROJECT:-$HERE/../../SuperProject}" && pwd)"
SP="$(cygpath -w "$SP_POSIX")\\"
SB_POSIX="$(cd "${SERIOUSBRIDGE:-$HERE/../SeriousBridge}" && pwd)"
SB="$(cygpath -w "$SB_POSIX")\\"
MSB="${MSBUILD:-/c/Program Files (x86)/Microsoft Visual Studio/2022/BuildTools/MSBuild/Current/Bin/MSBuild.exe}"
CFG="Release_TSE107"
# the import library of ClassicsCore.dll where the linker looks for it (a pragma in Core/Core.h)
mkdir -p "$SP_POSIX/Bin/$CFG"
cp -n "$SP_POSIX/API/lib/classicscore.lib" "$SP_POSIX/Bin/$CFG/ClassicsCore.lib" 2>/dev/null || true
"$MSB" "$(cygpath -w "$HERE/UltraSam.vcxproj")" -p:Configuration="$CFG" -p:Platform=Win32 \
  -p:PlatformToolset=v143 -p:SuperProjectDir="$SP" -p:SolutionDir="$SP" -p:SeriousBridgeDir="$SB" -m -v:m -nologo
echo "== built: $HERE/dist/$CFG/UltraSam.dll"
