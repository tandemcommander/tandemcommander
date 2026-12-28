# the rows of wpd562_probe.ps1 (dot-sourced by it)
$Slow = 'delay.enum=20;delay.props=20;delay.bulk=20'

# ---- listing
function List-Row([string]$c, [int]$n, [string]$control, [int]$limit) {
    Run562 $c { param($d) Many "$d\F" $n } {
        param($id) Down $id 1; Control $control; [W562]::Start((Get-Main $id)); PostKey $id 0x0D
        $s = Settle $id $limit; $g = [W562]::Stop(); $i = Items $id
        @{ Ok = ($s.Ms -ge 0 -and $g -le 1000 -and [W562]::Hung() -eq 0 -and $i.Count -eq $n + 1 -and -not $s.Boxes.Count)
            Facts = "$n files: shown after $($s.Ms) ms, gap $g ms, hung $([W562]::Hung()); items $($i.Count); wait window after $($s.FirstWait) ms '$(Txt $s)'; requests enum $((Requests 'enum').Count), props $((Requests 'props').Count), bulk $((Requests 'bulk').Count); boxes: $(Bx $s)" }
    }
}
List-Row 'LIST-SLOW' $Files $Slow $Limit

# ---- F3, Enter, thumbnails
function Copies([string]$name) { return @(Get-ChildItem -LiteralPath $Tmp -Recurse -File -Force -ErrorAction SilentlyContinue | Where-Object { $_.Name -eq $name }) }
Run562 'VIEW-TEXT' { param($d) PutText "$d\note.txt" ("text of the phone`r`n" * 5000) } {
    param($id) $h = Tree-Hash $Dev; Down $id 1; $known = Get-Tops $id; Post-Cmd (Get-Main $id) 742; $w = Wait-NewWin $id $known 8
    $t = if ($w -ne [IntPtr]::Zero) { [Drv098f]::Txt($w) } else { '<no viewer>' }; $f = @(Copies 'note.txt')
    $same = $f.Count -eq 1 -and (Hash $f[0].FullName) -eq (Hash "$Dev\note.txt")
    if ($w -ne [IntPtr]::Zero) { [void][Drv098f]::PostMessageW($w, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 700 }
    @{ Ok = ($t -like '*note.txt*' -and $same -and (Tree-Hash $Dev) -eq $h); Facts = "viewer '$t'; the temporary copy is the same $same; the device unchanged $((Tree-Hash $Dev) -eq $h)" }
}
Run562 'OPEN-ENTER' { param($d) PutBytes "$d\file.tc562" (RandBytes 300000); Reg-Type } {
    param($id) $h = Tree-Hash $Dev; Down $id 1; PostKey $id 0x0D; $o = Opened 12; $s = Settle $id 20
    @{ Ok = ($o.Name -eq 'file.tc562' -and $o.Hash -eq (Hash "$Dev\file.tc562") -and $o.ReadOnly -eq 'True' -and (Tree-Hash $Dev) -eq $h); Facts = "started with '$($o.Name)', same content $($o.Hash -eq (Hash "$Dev\file.tc562")), read-only $($o.ReadOnly); the device unchanged $((Tree-Hash $Dev) -eq $h); boxes: $(Bx $s)" }
}
Run562 'THUMB' { param($d) NewDir "$d\.~fakethumb"; foreach ($k in 1..4) { PutBytes "$d\p$k.jpg" ([byte[]](1..200)); if ($k -le 3) { Picture "$d\.~fakethumb\p$k.jpg" 'Magenta' } } } {
    param($id) Post-Cmd (Get-Main $id) 2974; $s = Settle $id 20; Start-Sleep -Milliseconds 1500; $n = Colored $id 'Magenta'
    @{ Ok = ($n -eq 3 -and (Requests 'stream').Count -eq 0); Facts = "previews drawn $n of 3; asked for previews $((Requests 'thumb').Count), for content $((Requests 'stream').Count); boxes: $(Bx $s)" }
}
