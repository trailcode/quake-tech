# Format C/C++ with clang-format via scripts/format_cpp.py.
#
# Usage (from repo root):
#   .\scripts\format-src.ps1
#   .\scripts\format-src.ps1 src\main.cpp quake-tech-lib\src\mesh.cpp
#   powershell -ExecutionPolicy Bypass -File .\scripts\format-src.ps1
#
# See agents/conventions/cpp-format.md and the header in scripts/format_cpp.py.

$ErrorActionPreference = "Stop"

$python = "python"
$script = Join-Path $PSScriptRoot "format_cpp.py"
if (-not (Test-Path $script)) {
    throw "Missing $script"
}

& $python $script @args
if ($LASTEXITCODE -ne 0) {
    exit $LASTEXITCODE
}