<#
.SYNOPSIS
    Feature 430 (review 1, NOTE): what the watch's open folder handle blocks. Opens a folder the
    way the viewer's watch does (FILE_LIST_DIRECTORY, share read/write/delete, backup semantics)
    and tries: rename the folder itself, rename its parent, delete a file in it, delete the folder.
    No product involved; fixture under %TEMP%\tc430h. Prints one line per action.
#>
$ErrorActionPreference = 'Stop'
if (-not ('Dh430' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class Dh430
{
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    public static extern IntPtr CreateFileW(string name, uint access, uint share, IntPtr sa, uint disp, uint flags, IntPtr tmpl);
    [DllImport("kernel32.dll")] public static extern bool CloseHandle(IntPtr h);
}
'@
}
$root = Join-Path ([IO.Path]::GetFullPath($env:TEMP)) 'tc430h'
if (Test-Path -LiteralPath $root) { Remove-Item -LiteralPath $root -Recurse -Force }
function Try-Act([string]$what, [scriptblock]$act) {
    try { & $act; "{0}: allowed" -f $what } catch { "{0}: refused ({1})" -f $what, $_.Exception.Message.Trim() }
}
foreach ($case in @('rename-folder', 'rename-parent', 'delete-file', 'delete-folder')) {
    $parent = Join-Path $root 'parent'; $dir = Join-Path $parent 'docs'
    [void][IO.Directory]::CreateDirectory($dir)
    [IO.File]::WriteAllText((Join-Path $dir 'a.md'), 'x')
    $h = [Dh430]::CreateFileW($dir, 0x1, 0x7, [IntPtr]::Zero, 3, 0x02000000 -bor 0x40000000, [IntPtr]::Zero)
    if ($h -eq [IntPtr]-1) { "open failed"; break }
    switch ($case) {
        'rename-folder' { Try-Act 'rename the watched folder' { [IO.Directory]::Move($dir, (Join-Path $parent 'docs2')) } }
        'rename-parent' { Try-Act 'rename its parent' { [IO.Directory]::Move($parent, (Join-Path $root 'parent2')) } }
        'delete-file' { Try-Act 'delete a file in it' { [IO.File]::Delete((Join-Path $dir 'a.md')) } }
        'delete-folder' { Try-Act 'delete the folder (recursive)' { [IO.Directory]::Delete($dir, $true) } }
    }
    [void][Dh430]::CloseHandle($h)
    Remove-Item -LiteralPath $root -Recurse -Force -ErrorAction SilentlyContinue
}
