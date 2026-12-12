# Quickstart - validate 467

1. `.\build.cmd full` -> BUILD SUCCEEDED.
2. `& build\tandemcommander\Debug_x64\saltests\saltests.exe` -> `saltests: <n> checks, 0 failed`.
3. Probe, plain program (ACP 1250):
   `powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\467-master-password-letters\probe\result_after_plain.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\467-master-password-letters\probe\mp467_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Label after_plain"`
   Expected: mp-cyr and mp-bestfit refused with the new message (nothing set), mp-ascii / mp-cz set and
   removed with the same text, mp-old-cyr (set `??????1`, removed by typing `Пароль1`) accepted,
   mp-retype-cyr OK disabled.
4. Probe, UTF-8 copy (`-Acp UTF-8`): mp-cyr set and removed with the same text; mp-cyr-q (removal with
   `??????1`) refused as a wrong password.
5. Negative control: the probe on the build of `main` fails mp-cyr, mp-bestfit and mp-retype-cyr.
