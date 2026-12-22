# Feature 530: the rows of utf530_probe.ps1 (dot-sourced by it). Pure ASCII; {XXXX} = a code point.
$L = $Line1
foreach ($e in 'le', 'be') {
    $name = 'UTF-16 ' + $e.ToUpper()
    View-Row "V-$e" (Enc $e $L) @(
        @{ S = 'title'; Want = $name },
        @{ S = 'cmd'; Ids = 6066 }, @{ S = 'seed'; Want = $L },
        @{ S = 'find'; Text = $RuLow; Want = $RuLow },
        @{ S = 'find'; Text = 'HELLO'; Want = $null })
    View-Row "V-$e-case" (Enc $e "$L`r`nlast $RuUp.") @(
        @{ S = 'find'; Text = $RuUp; Want = $RuLow }, @{ S = 'next'; Want = $RuUp }, @{ S = 'next'; Want = $null },
        @{ S = 'prev'; Want = $RuUp }, @{ S = 'prev'; Want = $RuLow }, @{ S = 'prev'; Want = $null },
        @{ S = 'find'; Text = $RuUp; Case = $true; Want = $RuUp })
    View-Row "V-$e-nobom" (Enc $e $Mixed -NoBom) @(
        @{ S = 'title'; Want = $name }, @{ S = 'find'; Text = $Cjk; Want = $Cjk })
}
View-Row 'V-u8' (Enc 'u8' "$L`r`nlast $RuUp." -NoBom) @(
    @{ S = 'title'; Want = 'UTF-8' }, @{ S = 'find'; Text = $RuUp; Want = $RuLow }, @{ S = 'next'; Want = $RuUp }, @{ S = 'next'; Want = $null })
Pic-Row 'P-le' (Enc 'le' $Mixed) (Enc 'u8' $Mixed)
# find: whole words, regular expressions, hex, a hit in a pair / across the reading blocks
foreach ($e in 'le', 'be', 'u8') {
    $t = "$RuLow$RuLow $RuLow. x`r`n42 $Kun ${Smile}q`r`nab12`r`n"
    View-Row "V-$e-ways" (Enc $e $t) @(
        @{ S = 'find'; Text = $RuUp; Whole = $true; Want = $RuLow }, @{ S = 'next'; Want = $null },
        @{ S = 'find'; Text = (U '^42 .+{161}'); Regexp = $true; Want = (U "42 p{159}{ED}li{161}") },
        @{ S = 'find'; Text = "$Smile."; Regexp = $true; Want = "${Smile}q" },
        @{ S = 'find'; Text = '[0-9]+$'; Regexp = $true; Want = '12' }, @{ S = 'prev'; Want = $null },
        @{ S = 'find'; Text = '61 62 63'; Hex = $true; Want = $null })
    View-Row "V-$e-ways2" (Enc $e $t) @(
        @{ S = 'find'; Text = (U '[{41F}{420}]{440}?{438}[^ ]+\.'); Regexp = $true; Want = "$RuLow." },
        @{ S = 'find'; Text = $Smile; Want = $Smile })
}
$far = (("0123456789 abcdefg`r`n") * 9000)
foreach ($e in 'le', 'u8') {
    View-Row "V-$e-far" (Enc $e ($far + "x $RuLow$Cjk y`r`n" + $far + "$RuUp`r`n")) @(
        @{ S = 'find'; Text = $RuUp; Want = $RuLow }, @{ S = 'next'; Want = $RuUp }, @{ S = 'prev'; Want = $RuLow },
        @{ S = 'find'; Text = "$RuUp.."; Regexp = $true; Want = $null }, @{ S = 'cmd'; Ids = 6057 },
        @{ S = 'cmd'; Ids = 6056, 6066 })
}
# the keyboard selection (from the start of the shown text) and the mouse
foreach ($e in 'le', 'be', 'u8') {
    View-Row "V-$e-sel" (Enc $e "$Smile$Cjk`r`n${Kun} x`r`n" -NoBom) @(
        @{ S = 'drag'; X = 0; Y = 0; X2 = 4; Y2 = 0 }, @{ S = 'seed'; Want = $Smile + $Cjk.Substring(0, 1) },
        @{ S = 'cmd'; Ids = 6094 }, @{ S = 'seed'; Want = $Smile + $Cjk.Substring(0, 2) },
        @{ S = 'cmd'; Ids = 6093, 6093 }, @{ S = 'seed'; Want = $Smile },
        @{ S = 'cmd'; Ids = 6098 }, @{ S = 'seed'; Want = "$Smile$Cjk" },
        @{ S = 'dbl'; X = 2; Y = 1 }, @{ S = 'seed'; Want = (U 'p{159}{ED}li{161}') },
        @{ S = 'dbl'; X = 3; Y = 0 }, @{ S = 'seed'; Want = $Cjk },
        @{ S = 'cmd'; Ids = 6060, 6061 }, @{ S = 'seed'; Want = $Cjk })
}
# choosing the encoding by hand
View-Row 'V-choose' (Enc 'le' "$RuLow$RuLow" -NoBom) @(
    @{ S = 'title'; Want = 'Viewer( - \[MAC CE - CP1250\])?$' },
    @{ S = 'cmd'; Ids = 6102 }, @{ S = 'title'; Want = 'UTF-16 LE' }, @{ S = 'cmd'; Ids = 6066 }, @{ S = 'seed'; Want = "$RuLow$RuLow" },
    @{ S = 'cmd'; Ids = 6103 }, @{ S = 'title'; Want = 'UTF-16 BE' }, @{ S = 'cmd'; Ids = 6101 }, @{ S = 'title'; Want = 'UTF-8' },
    @{ S = 'cmd'; Ids = 871 }, @{ S = 'title'; Want = 'Viewer$' })
View-Row 'V-u32' ([byte[]](@(0xFF, 0xFE, 0, 0) + [Text.Encoding]::UTF32.GetBytes('hello'))) @(@{ S = 'title'; Want = 'Viewer( - \[[^U][^\]]*\])?$' })
View-Row 'V-odd' ([byte[]]((Enc 'le' $L) + @(0x41))) @(@{ S = 'title'; Want = 'UTF-16 LE' }, @{ S = 'find'; Text = 'world'; Want = 'world' }, @{ S = 'cmd'; Ids = 6066, 6057 })
View-Row 'V-mark' ([byte[]](0xFF, 0xFE)) @(@{ S = 'cmd'; Ids = 6066, 6060, 6061 }, @{ S = 'find'; Text = 'a'; Want = $null })
# code page content as before
View-Row 'V-acp' (Enc 'acp' "Hello $Kun`r`nlast $KunUp") @(@{ S = 'find'; Text = '48 65 6C'; Hex = $true; Want = '48 65 6C' }, @{ S = 'find'; Text = $KunUp; Want = (U 'p{159}{ED}li{161}') },
    @{ S = 'next'; Want = $KunUp }, @{ S = 'next'; Want = $null }, @{ S = 'dbl'; X = 7; Y = 0 }, @{ S = 'seed'; Want = (U 'p{159}{ED}li{161}') })

# pictures: an ASCII text in UTF-16 against the code page path the viewer always had (P-a-*), a text of all
# kinds in UTF-16 against UTF-8
$As = ''; foreach ($i in 1..90) { $As += "line $i`t" + ('word{0}, ' -f $i) * ($i % 23) + "`tend" + $(if ($i % 7) { "`r`n" } else { "`n`r" }) }
$All = ''; foreach ($i in 1..60) { $All += "$i $Cjk`t" + "$RuLow$Smile " * ($i % 11) + "e$([char]0x301)$([char]0x5D0)$([char]0x5D1) $Cjk$Cjk`r`n" }
foreach ($w in $false, $true) {
    $x = $(if ($w) { '-w' } else { '' })
    Pic-Row "P-a$x" (Enc 'le' $As) (Enc 'acp' $As) -Wrapped:$w
    Pic-Row "P-a-end$x" (Enc 'be' $As) (Enc 'acp' $As) @(6057, 6052, 6052, 6054, 6052) -Wrapped:$w
    Pic-Row "P-a-sel$x" (Enc 'le' $As) (Enc 'acp' $As) @(6055, 6053, 6066) -Width 433 -Wrapped:$w
    Pic-Row "P-m$x" (Enc 'be' $All) (Enc 'u8' $All) @(6055, 6066) -Width 379 -Wrapped:$w
    Pic-Row "P-m-end$x" (Enc 'le' $All -NoBom) (Enc 'u8' $All -NoBom) @(6057, 6054, 6054, 6052) -Width 379 -Wrapped:$w
}
Pic-Row 'P-a-right' (Enc 'le' $As) (Enc 'acp' $As) @(6055, 6059, 6059, 6059, 6073)
Grep-Row 'F-plain' @(
    @{ Text = $RuLow; Case = $true; Want = $AllU },
    @{ Text = $RuUp; Want = $AllU },
    @{ Text = 'hello'; Want = $AllU + 'acp.txt' })
Grep-Row 'F-ways' @(
    @{ Text = $KunUp; Want = $AllT + 'acp.txt' },
    @{ Text = $RuUp; Whole = $true; Want = $AllU },
    @{ Text = $RuUp.Substring(0, 4); Whole = $true; Want = @() },
    @{ Text = (U '^XX .* [{430}-{44F}]+ world'); Regexp = $true; Want = $AllT },
    @{ Text = 'hello ...... W'; Regexp = $true; Want = $AllT },
    @{ Text = 'hello w'; Regexp = $true; Want = @('acp.txt') },
    @{ Text = "$Smile .+$($Kun.Substring(3, 3))"; Regexp = $true; Want = $AllT },
    @{ Text = '68 65 6C 6C 6F'; Hex = $true; Want = @('acp.txt', 'u8.txt', 'u8late.txt', 'u8-nobom.txt') },
    @{ Text = '00 6C 6C'; Hex = $true; Want = @() }, @{ Text = '6C 00 6F 00 20 00'; Hex = $true; Want = @('le.txt', 'le-nobom.txt', 'bin.txt') },
    @{ Text = 'nothing'; Want = @('none.txt') })
# a line over the limit of an expression in a file of more than one view (40 MB)
if (Want 'F-long') {
    NewDir "$Root\long"
    $f = [IO.File]::Create($LP + "$Root\long\long.txt")
    $b = [Text.Encoding]::ASCII.GetBytes(('y' * 30000) + "`r`n"); $f.Write($b, 0, $b.Length)
    $b = [Text.Encoding]::ASCII.GetBytes((('z' * 98) + "`r`n") * 10000); foreach ($i in 1..45) { $f.Write($b, 0, $b.Length) }
    $b = [Text.Encoding]::ASCII.GetBytes("the end`r`n"); $f.Write($b, 0, $b.Length); $f.Close()
}
Grep-Row 'F-long' @(@{ Text = '^the.end$'; Regexp = $true; Want = @('long.txt') }) "$Root\long"
# UTF-16 content that goes on in single bytes (a log two programs write to, a mark before ASCII text)
if (Want 'F-mixed') {
    NewDir "$Root\mixed"
    $e = (Enc 'acp' "`r`nerror: disk full`r`n")
    [IO.File]::WriteAllBytes($LP + "$Root\mixed\mixed.txt", [byte[]]((Enc 'le' "Log started`r`n") + $e))
    [IO.File]::WriteAllBytes($LP + "$Root\mixed\mark.txt", [byte[]](@(0xFF, 0xFE) + $e))
    [IO.File]::WriteAllBytes($LP + "$Root\mixed\plain.txt", $e)
    [IO.File]::WriteAllBytes($LP + "$Root\mixed\wide.txt", (Enc 'le' "Log started`r`n"))
}
$Mixed = @('mark.txt', 'mixed.txt', 'plain.txt')
Grep-Row 'F-mixed' @(@{ Text = 'error: disk'; Want = $Mixed }, @{ Text = '^error: d.sk full$'; Regexp = $true; Want = $Mixed },
    @{ Text = 'ERROR'; Whole = $true; Want = $Mixed }, @{ Text = 's'; Whole = $true; Want = @() },
    @{ Text = 'log started'; Want = @('mixed.txt', 'wide.txt') }) "$Root\mixed"
$Csv = "id,name,town`r`n1,$RuLow,$Kun`r`n2,$RuUp,Brno`r`n3,x $RuLow y,$Smile`r`n4,abc,$Cjk`r`n"
$DbU = @(@{ Text = $RuLow; Hits = 3 }, @{ Text = $RuLow; Case = $true; Hits = 2; Hist = $RuLow }, @{ Text = '^{41F}'; Hits = 0; Hist = $RuLow },
    @{ Text = (U '^{41F}[{440}-{44F}{430}-{43F}]+$'); Regexp = $true; Hits = 2 }, @{ Text = $RuUp; Whole = $true; Hits = 3 },
    @{ Text = $RuUp.Substring(1); Whole = $true; Hits = 0 }, @{ Text = '?'; Hits = 0 }, @{ Text = $KunUp; Hits = 1 }, @{ Text = $Smile; Hits = 1 },
    @{ Text = (U '{4E2D}.{5B57}'); Regexp = $true; Hits = 1 }, @{ Text = 'BRNO'; Hits = 1 })
Db-Row 'D-u8' (Enc 'u8' $Csv) $DbU
Db-Row 'D-le' (Enc 'le' $Csv) $DbU
$CsvA = "id,name,town`r`n1,$Kun,Brno`r`n2,x $KunUp y,what?`r`n"
Db-Row 'D-acp' (Enc 'acp' $CsvA) @(@{ Text = $KunUp; Hits = 2 }, @{ Text = $KunUp; Case = $true; Hits = 1 }, @{ Text = $KunUp; Whole = $true; Hits = 2 },
    @{ Text = "^$KunUp"; Regexp = $true; Hits = 1 }, @{ Text = '?'; Hits = 1 }, @{ Text = $RuLow; Hits = 0 }, @{ Text = '^x.*y$'; Regexp = $true; Hits = 1 })
# an expression matches empty cells
$DbE = @(@{ Text = '^$'; Regexp = $true; Hits = 2 }, @{ Text = '^a*$'; Regexp = $true; Hits = 2 }, @{ Text = '^x?$'; Regexp = $true; Hits = 3 })
Db-Row 'D-empty-u8' (Enc 'u8' "id,name,town`r`n1,,$Kun`r`n2,abc,Brno`r`n3,,x`r`n") $DbE
Db-Row 'D-empty-acp' (Enc 'acp' "id,name,town`r`n1,,$Kun`r`n2,abc,Brno`r`n3,,x`r`n") $DbE
DbHist-Row 'D-hist' $RuLow
$BigText = (("0123456789 abcdefg`r`n") * 25000)
Big-Row 'B-ascii' ([byte[]]@()) (Enc 'acp' $BigText) 1000 2500
Big-Row 'B-le' ([byte[]](0xFF, 0xFE)) (Enc 'le' $BigText -NoBom) 500 2500
Big-Row 'B-le-line' ([byte[]](0xFF, 0xFE)) (Enc 'le' ((('x' * 9000) + "`r`n") * 50) -NoBom) 500 2500
Big-Row 'B-u8-line' ([byte[]](0xEF, 0xBB, 0xBF)) (Enc 'u8' ((($Cjk * 1000) + "`r`n") * 99) -NoBom) 500 2500
