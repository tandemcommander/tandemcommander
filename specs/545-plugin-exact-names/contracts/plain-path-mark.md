# Contract: the plain path check

`python tools/check_plain_paths.py` - run by `build.cmd` before anything is compiled.

## What it reads

Every source and header of the projects of the shipped plug-ins, their helper programs, the shell extension and `src/plugins/shared`
(the same set as `tools/check_cp_calls.py`). Vendored code is reported, not checked.

## What it checks

Each call of a listed Windows function that takes a path (file, folder, shell, module, process functions). The path argument passes when it is:

1. `NULL` / `nullptr` or a string literal,
2. a call of a known exact converter,
3. a variable of the same function that is filled only by 1 or 2.

A variable does not pass when it is a parameter or the variable of a loop, when it is moved (`w + 4`, `w += 4` - the text behind `\\?\` is the
plain path), or when it was given to a function that fills or may change it. Another name for such a function (its address, a function pointer) and files of the C++ library (`std::ofstream`, `std::filesystem::...`, also behind an alias or `using`)
always need a mark.

Shell and process functions never pass by 2 or 3: they need a mark that says why the path cannot be an altered name or how it was checked.

## The mark

```cpp
// plain path: <reason of at least three words>
```

on the line of the call or on the line before it (it may stand after other text of the comment). A mark without a reason, or one that guards no
finding, is a finding itself.

## Use

| Command | Result |
|---|---|
| (none) | findings with file, line, function and the ways to fix it; exit 1 when there is one |
| `--list` | every place with its judgement: exact, literal, or the reason of its mark |
| `--self-test` | the built-in examples, also ones that must be refused |
| `--help` | this text, exit 0 |
