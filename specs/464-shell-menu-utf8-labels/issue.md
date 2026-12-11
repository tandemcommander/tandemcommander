number: 40
url: https://github.com/tandemcommander/tandemcommander/issues/40
author: finn-cz
created: 2026-12-10
labels: bug, ai backlog

# Položky v kontextové nabídce jsou ořezané

Po kliknutí pravým myšítkem v panelu se otevře kontextová nabídka. Popisky jednotlivých položek jsou ale náhodně oříznute, takže například namísto *Otevřít* vidím *Otev*, namísto *Otevřít v Terminálu* vidím *Otevřít v Termin*, někdy jsou oříznuté popisky klávesových zkratek, namísto *Ctrl+<něco>* vidím jen *Ctrl* anebo jen *Ct*. Vložil bych sem obrázek, ale z nějakého důvodu to nejde.

## Comments

### pavel-stupka, 2026-12-10

Dobrý den,

děkuji za nahlášení a za přesný popis, i bez obrázku to stačilo. Myslím, že vím, kde je chyba.

Popisky v kontextové nabídce panelu přebírá Tandem Commander z Windows. Pokud je ve Windows zapnutá volba „Beta: Používat Unicode UTF-8 pro celosvětovou jazykovou podporu“, Windows je programu předá zkrácené. Z konce popisku zmizí tolik znaků, kolik má písmen s diakritikou. Proto to vypadá náhodně: „Otevřít v Terminálu“ má tři taková písmena a skončí jako „Otevřít v Termin“.

Prosím o potvrzení, jestli máte tu volbu zapnutou. Stačí v PowerShellu spustit:

Get-ItemProperty HKLM:\SYSTEM\CurrentControlSet\Control\Nls\CodePage | Select-Object ACP

Pokud vyjde 65001, je to přesně tento případ. Volbu najdete také v Nastavení → Čas a jazyk → Jazyk a oblast → Správa jazyka → Změnit místní nastavení systému.

Vypínat ji nemusíte, opravu chystám na straně programu. Ještě by pomohlo, kdybyste napsal(a), jestli se oříznutí objevuje jen v kontextové nabídce panelu, nebo i jinde, například v nabídce disku nebo v hlavní nabídce programu.

Díky!
