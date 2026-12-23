# Salamander Tools (uv Workflow)

## Prerequisites
- Install [uv](https://docs.astral.sh/uv/) so the Python utilities can manage their own environment.
  - Windows (PowerShell): `irm https://astral.sh/uv/install.ps1 | iex`
  - Linux / macOS (shell): `curl -Ls https://astral.sh/uv/install.sh | sh`
  - Alternatively: `pipx install uv`
- Verify the installation with `uv --version`.

## Initial Setup
1. `cd tools` inside the Salamander repository.
2. Run `uv sync` to create/update the local virtual environment and install the locked dependencies.
   - Repeat `uv sync` whenever `pyproject.toml` or `uv.lock` changes.

## Running Utilities
- Execute any script via `uv run`. Examples:
  - `uv run comment-translation-status --help`
  - `uv run comment-translation-status --project-root ..\src --no-recursion --name-filter dialogs*.cpp`
  - `uv run comment-translation-status --project-root ..\src`
  - `uv run comment-find-czech-words --project-root ..\src --output czech_words.txt`
  - `uv run comment-find-czech-words --project-root ..\src\plugins\ --exclude shared\ --output plugins_czech_words.txt`
  - `uv run comment-word-counter --project-root ..\src --output word_counts.txt`
  - `uv run comment-code-guard --base-repo-path \salamander_code_guard`  
  - `uv run comment-code-guard --base-repo-path \salamander_code_guard --sub-path src\plugins\zip`  
- `uv run` ensures the command uses the environment defined by `uv sync`.

## Pictures of a GUI Probe
- `probe_capture.ps1` (with `probe_capture.cs`) is the only way a probe takes a picture of a window (feature 543):
  what the window does not paint is grey, never the real screen of the person at the computer. How to use it:
  `Get-Help tools\probe_capture.ps1 -Detailed`; its own test is
  `specs/543-probe-capture-privacy/probe/capture543_probe.ps1`.
- `check_probe_captures.py` runs in every build and refuses a script that takes a picture another way; the older
  scripts are listed in `probe_captures.tsv` and their number can only fall. `--images <files or folders>` points out
  pictures whose edges look like a copy of a screen. Tests: `python tools/test_check_probe_captures.py`.

## Paths Given to Windows by the Plug-ins
- `check_plain_paths.py` runs in every build (feature 545): Windows reads `twin.` and `twin ` as `twin`, so a plug-in
  that gives a plain path to a Windows file function, the shell or another program can work on another file. A file
  function takes the exact form (`SplU8ToWExtAlloc`, `SalExactPathWAlloc`), the shell and programs are asked about
  with `SalPathWin32Alters` first; a plain path that is right carries `// plain path: <reason>`. `--list` prints every
  place with its judgement, `--self-test` checks the rules, `--help` says how to put a finding right.

## Managing Dependencies
- Add or update dependencies with `uv add <package>` and then commit the updated `pyproject.toml` and `uv.lock`.
- To remove a dependency use `uv remove <package>` followed by `uv sync`.

## Troubleshooting
- If activation fails after switching Python versions, rerun `uv sync`.
- Delete the `.venv` directory inside `tools/` and `uv sync` again to rebuild a broken environment.
