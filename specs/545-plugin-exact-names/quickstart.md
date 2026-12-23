# Quickstart: checking the feature

## The rules and the build check (no window)

```text
python tools/check_plain_paths.py --self-test      all cases pass
python tools/check_plain_paths.py                  TOTAL: 0
build.cmd full                                     BUILD SUCCEEDED
build\tandemcommander\Debug_x64\saltests\saltests.exe      0 failed
```

Add `DeleteFileW(name);` to a source of a shipped plug-in: the build stops and names the line. Remove it again.

## The plug-ins (Windows Sandbox, builds before and after)

```text
pwsh specs/545-plugin-exact-names/probe/exact545_sbx.ps1 -Builds before=<Release before>,after=<Release after> -Out <folder>
```

Each row has the pair (`twin.` beside `twin`, or `dir.\x` beside `dir\x`) with different contents, or an ordinary control. Expected: the
neighbour is unchanged in every row of the build after; the controls are the same in both builds (SC-001, SC-005).
