# Report any non-ASCII characters (codepoint > U+007F) in C/C++ sources under src/, tests/, tutorials/, and quake-tech-lib/.
# Exits 0 if clean, 1 if any non-ASCII is found (suitable for CI).
#
# Usage (from repo root):
#   .\scripts\check-nonascii-src.ps1
#   .\scripts\check-nonascii-src.cmd

$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot
$dirs = @(
  (Join-Path $root "src"),
  (Join-Path $root "tests"),
  (Join-Path $root "tutorials"),
  (Join-Path $root "quake-tech-lib")
)

$extensions = @("*.cpp", "*.h", "*.hpp", "*.inl")
$files = @()
foreach ($dir in $dirs) {
  if (-not (Test-Path -LiteralPath $dir)) { continue }
  foreach ($pat in $extensions) {
    $files += Get-ChildItem -LiteralPath $dir -Filter $pat -Recurse -File -ErrorAction SilentlyContinue
  }
}
$files = $files | Sort-Object FullName -Unique

if ($files.Count -eq 0) {
  Write-Host "No C/C++ sources found under src/, tests/, or tutorials/."
  exit 0
}

$found = 0

foreach ($file in $files) {
  $text = [System.IO.File]::ReadAllText($file.FullName)
  $lineNum = 1
  $lines = $text -split "`r`n|`n|`r", [System.StringSplitOptions]::None
  foreach ($line in $lines) {
    for ($col = 0; $col -lt $line.Length; $col++) {
      $cp = [int][char]$line[$col]
      if ($cp -gt 0x7F) {
        $ch = $line[$col]
        $u = "U+{0:X4}" -f $cp
        $full = $file.FullName
        if ($full.StartsWith($root, [System.StringComparison]::OrdinalIgnoreCase)) {
          $rel = $full.Substring($root.Length).TrimStart([char]'\', [char]'/')
        } else {
          $rel = $full
        }
        Write-Host ("{0}:{1}:{2}: non-ASCII {3} ({4})" -f $rel, $lineNum, ($col + 1), $u, $ch)
        $found++
      }
    }
    $lineNum++
  }
}

if ($found -gt 0) {
  Write-Host ""
  Write-Host "Total non-ASCII character occurrences: $found"
  exit 1
}

Write-Host "No non-ASCII characters in src/tests ($($files.Count) files checked)."
exit 0
