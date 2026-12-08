# Builds a small ISO (IMAPI2FS, no admin) holding one file, to test what GetNamedSecurityInfoW
# answers for a file on a file system without security support (the I/O manager's fallback).
param([string]$Out)
$dir = Join-Path (Split-Path $Out) 'isosrc'
New-Item -ItemType Directory -Force $dir | Out-Null
Set-Content -Path (Join-Path $dir 'credentials.dat.new-0011223344556677') -Value 'x' -Encoding ascii
$fsi = New-Object -ComObject IMAPI2FS.MsftFileSystemImage
$fsi.FileSystemsToCreate = 3   # ISO9660 + Joliet
$fsi.VolumeName = 'R2TEST'
$fsi.Root.AddTree($dir, $false)
$res = $fsi.CreateResultImage()
$stream = $res.ImageStream
$cp = New-Object -TypeName System.CodeDom.Compiler.CompilerParameters
$code = @'
using System;
using System.IO;
using System.Runtime.InteropServices;
using System.Runtime.InteropServices.ComTypes;
public static class IsoWriter {
  public static void Save(object stream, string path, int blockSize, int blocks) {
    IStream s = (IStream)stream;
    using (FileStream fs = File.Create(path)) {
      byte[] buf = new byte[blockSize];
      IntPtr pRead = Marshal.AllocHGlobal(4);
      for (int i = 0; i < blocks; i++) {
        s.Read(buf, blockSize, pRead);
        int n = Marshal.ReadInt32(pRead);
        fs.Write(buf, 0, n);
      }
      Marshal.FreeHGlobal(pRead);
    }
  }
}
'@
Add-Type -TypeDefinition $code
[IsoWriter]::Save($stream, $Out, $res.BlockSize, $res.TotalBlocks)
"written $Out"
