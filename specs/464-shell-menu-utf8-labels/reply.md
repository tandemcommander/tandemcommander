state: not-sent

Dobrý den,

oprava je hotová a vyjde v příští verzi (funkce 464, v changelogu pod `[Unreleased]`).

Co bylo špatně: když je ve Windows zapnutá volba „Beta: Používat Unicode UTF-8 pro celosvětovou jazykovou podporu“, Windows předávají programu text položek nabídek ve starém formátu zkrácený - o tolik bajtů, kolik má popisek písmen s diakritikou. Druhý projev, který jste popsal(a) v dalším komentáři (otazníky nebo prázdné čtverečky místo písmen s diakritikou v hlavní nabídce, v okně O programu a v oknech O pluginu, když byla volba zapnutá už při startu), měl stejný kořen: program na několika místech převáděl své české texty přes kódovou stránku systému, která v tom režimu není 1250.

Co program dělá teď:
- popisky kontextové nabídky panelu i nabídky složky čte z Windows celé, v Unicode;
- hlavní nabídka, okno O programu a okna O pluginu ukazují správná písmena i znak ©, ať je volba UTF-8 zapnutá, nebo vypnutá, a i když ji přepnete za běhu programu;
- nabídky jsou správně i při jiných kódových stránkách (vyzkoušeno 1250, 1252 a japonská 932).

Vyzkoušeno ve Windows Sandbox se zapnutou i vypnutou volbou, s restartem i bez něj, a s položkami nabídky, které obsahují japonské znaky a emoji.

Jedno omezení zůstává: když volbu UTF-8 vypnete a Windows ještě nerestartujete, některé pluginy do restartu ukazují ve svých oknech otazníky místo písmen s diakritikou. Je to přechodný stav Windows a po restartu zmizí; řešíme ho zvlášť.

Ještě jednou díky za přesný popis!
