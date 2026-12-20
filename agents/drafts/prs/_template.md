# PR - [branch-name or short title]

## Title

[Concise PR title for GitHub]

## Summary

- Bullet list of high-level changes.
- Why the change was needed (ties back to issue if any).
- Any notable design decisions or follow-ups.

## Files Changed

- `src/foo.cpp`
- `src/foo.h`
- `README.md`
- `CHANGELOG.md`
- `agents/drafts/issues/active/gh-NNN-....md` (or `agents/drafts/prs/active/gh-NNN-....md`)
- ...

## Related

- Issue: (GitHub issue URL once filed)
- Compare / branch link (once pushed).
- Other drafts: `agents/drafts/issues/...`

## Test Plan

- [ ] Build native (Release) and the affected `tutNN_*_tests`.
- [ ] Run relevant tests (`tutNN_*_tests` or full via CTest).
- [ ] Manual verification steps for the feature / fix.
- [ ] (If WASM touched) Emscripten build and smoke in a WebGPU browser.
- [ ] Docs review for user-visible changes.
- [ ] (If user-visible) cross-check [agents/conventions/user-docs-sync.md](../../conventions/user-docs-sync.md).

## Notes

- Any caveats, follow-up issues/PRs, or context for reviewers.
- Unrelated files or workspace state.
- CI / platform specifics (Windows native, Emscripten, etc.).

## Post-merge (checklist for the author)

- [ ] Update any open issue drafts or related PRs.
- [ ] Close linked GitHub issue(s) if fully addressed.
- [ ] Move drafts to `archive/` when done.
- [ ] Consider adding to `CHANGELOG.md` `[Unreleased]` if not already done.
