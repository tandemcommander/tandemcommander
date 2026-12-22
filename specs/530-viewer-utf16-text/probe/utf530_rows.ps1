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
        @{ S = 'prev'; Want = $RuLow }, @{ S = 'prev'; Want = $null },
        @{ S = 'find'; Text = $RuUp; Case = $true; Want = $RuUp })
    View-Row "V-$e-nobom" (Enc $e $Mixed -NoBom) @(
        @{ S = 'title'; Want = $name }, @{ S = 'find'; Text = $Cjk; Want = $Cjk })
}
View-Row 'V-u8' (Enc 'u8' "$L`r`nlast $RuUp." -NoBom) @(
    @{ S = 'title'; Want = 'UTF-8' }, @{ S = 'find'; Text = $RuUp; Want = $RuLow }, @{ S = 'next'; Want = $RuUp }, @{ S = 'next'; Want = $null })
Pic-Row 'P-le' (Enc 'le' $Mixed) (Enc 'u8' $Mixed)
Grep-Row 'F-plain' @(
    @{ Text = $RuLow; Case = $true; Want = $AllU },
    @{ Text = $RuUp; Want = $AllU },
    @{ Text = 'hello'; Want = $AllU + 'acp.txt' })
$Csv = "id,name,town`r`n1,$RuLow,$Kun`r`n2,$RuUp,Brno`r`n3,x $RuLow y,$Smile`r`n4,abc,$Cjk`r`n"
Db-Row 'D-u8' (Enc 'u8' $Csv) @(@{ Text = $RuLow; Hits = 3 }, @{ Text = $RuLow; Case = $true; Hits = 2 }, @{ Text = '^{41F}'; Hits = 0 })
