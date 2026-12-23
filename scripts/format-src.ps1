# Format C/C++ sources under src/, tests/, tutorials/, and quake-tech-lib/ with clang-format.
#
# Usage (from repo root):
#   .\scripts\format-src.ps1
#   powershell -ExecutionPolicy Bypass -File .\scripts\format-src.ps1
#
# Requires LLVM clang-format (e.g. "C:\Program Files\LLVM\bin\clang-format.exe")
# or clang-format on PATH. Style comes from the repo-root .clang-format.
#
# ---------------------------------------------------------------------------
# Discouraged for multi-person or mature projects
# ---------------------------------------------------------------------------
# Bulk reformatting rewrites many files at once and produces noisy diffs that
# fight merges, reviews, and blame history. Prefer this script only early in a
# project's life (e.g. solo template work) or when intentionally adopting a
# style on a dedicated cleanup branch agreed by the team.
#
# For day-to-day changes on a shared or mature codebase: format only the files
# you touch (editor on-save / clang-format -i path), or skip auto-format and
# match the surrounding file by hand per docs/code_style.md.
# ---------------------------------------------------------------------------

$ErrorActionPreference = "Stop"

$clang = "C:\Program Files\LLVM\bin\clang-format.exe"
if (-not (Test-Path $clang)) {
  $clang = "clang-format"
}

# Script lives at <repo>/scripts/format-src.ps1; repo root is one level above scripts/
$root = Split-Path -Parent $PSScriptRoot
$styleFile = Join-Path $root ".clang-format"
if (-not (Test-Path $styleFile)) {
  throw "Missing $styleFile (clang-format style file)."
}

# Resolve clang-format early so a missing tool fails before rewriting anything.
try {
  $null = & $clang --version 2>&1
  if ($LASTEXITCODE -ne 0 -and $LASTEXITCODE -ne $null) {
    throw "clang-format exited with code $LASTEXITCODE"
  }
} catch {
  throw "clang-format not found. Install LLVM or add clang-format to PATH. ($_)"
}

$dirs = @(
  (Join-Path $root "src"),
  (Join-Path $root "tests"),
  (Join-Path $root "tutorials"),
  (Join-Path $root "quake-tech-lib")
)

$files = @()
foreach ($dir in $dirs) {
  if (-not (Test-Path $dir)) { continue }
  $files += Get-ChildItem -Path $dir -Include *.cpp, *.h, *.hpp, *.inl -Recurse -File
}

if ($files.Count -eq 0) {
  Write-Host "No C/C++ sources found under src/, tests/, tutorials/, or quake-tech-lib/."
  exit 0
}

Write-Host "Formatting $($files.Count) file(s) with $clang ..."
foreach ($f in $files) {
  & $clang -i $f.FullName
  if ($LASTEXITCODE -ne 0 -and $LASTEXITCODE -ne $null) {
    throw "clang-format failed on $($f.FullName) (exit $LASTEXITCODE)"
  }
  Write-Host $f.Name
}
Write-Host "Done."
