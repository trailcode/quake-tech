#!/usr/bin/env python3
"""Extract load_viewer_prefs / save_viewer_prefs from src/main.cpp into viewer_glue.cpp tail."""
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
main = (ROOT / "src/main.cpp").read_text(encoding="utf-8")
load_start = main.index("bool load_viewer_prefs_(const std::filesystem::path& path, Viewer_prefs& prefs)\n{")
load_end = main.index("bool save_viewer_prefs_", load_start)
save_end = main.index("#endif\n} // namespace", load_end)

load_fn = main[load_start:load_end]
save_fn = main[load_end:save_end]

for old, new in [
    ("bool load_viewer_prefs_", "bool load_viewer_prefs"),
    ("bool save_viewer_prefs_", "bool save_viewer_prefs"),
    ("Viewer_prefs& prefs)", "Viewer_prefs& prefs)"),
]:
    load_fn = load_fn.replace(old, new)
    save_fn = save_fn.replace(old, new)

tail = "\n#ifndef __EMSCRIPTEN__\n" + load_fn + save_fn + "#endif\n"
cpp = ROOT / "quake-tech-lib/src/viewer_glue.cpp"
body = cpp.read_text(encoding="utf-8")
marker = "// VIEWER_PREFS_EXTRACT"
if marker in body:
    pre = body.split(marker, 1)[0]
    cpp.write_text(pre + marker + "\n" + tail, encoding="utf-8", newline="\n")
else:
    cpp.write_text(body + "\n" + marker + "\n" + tail, encoding="utf-8", newline="\n")
print("appended prefs", len(tail))