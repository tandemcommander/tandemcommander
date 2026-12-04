number: 38
url: https://github.com/tandemcommander/tandemcommander/issues/38
author: egroups
created: 2026-12-03
labels: bug

# Prohlížeč souboru pomalý

Při prohlížení jakéhokoliv souboru (F3) se zobrazí prázdné okno,ale obsah se objeví snad až po 10 sekundách a to i u souborů s pár byte.

## Comments

### pavel-stupka, 2026-12-03

Dobrý den,

děkuji za nahlášení. Na svém počítači jsem to zatím nezopakoval, takže potřebuji pár údajů z Vašeho. Podle analýzy je nejpravděpodobnějším viníkem vykreslovací engine Microsoft Edge WebView2. Ten používá Code Viewer, který ve výchozím nastavení otevírá textové soubory (`.txt`, `.log`, `.ini`, zdrojové kódy…). Těch 10 sekund se pravděpodobně ztrácí v něm, nebo v nastavení sítě či zabezpečení Windows, ne při čtení souboru.

Pomohlo by mi, kdybyste zkusil následující:

1. **Verze:** Jakou verzi Tandem Commanderu používáte (Nápověda → O programu) a jde o instalovanou, nebo portable verzi?
2. **Alt+F3:** Otevřete stejný soubor klávesou **Alt+F3** místo F3. Tím se vždy otevře vestavěný prohlížeč. Je obsah vidět hned, nebo také až po 10 sekundách?
3. **Pokaždé, nebo jen poprvé?** Je to pomalé při každém F3, nebo jen při prvním zobrazení po spuštění programu?
4. **Překlad názvu:** Spusťte příkazový řádek (`cmd`) a zadejte:
   ```
   ping codeview.invalid
   ```
   Jak dlouho trvá, než se objeví hláška, že hostitele nelze najít? Okamžitě, nebo několik sekund?
5. **Bez sítě:** Zapněte režim v letadle (nebo odpojte síť), spusťte Tandem Commander znovu a zkuste F3. Je to pak rychlé?
6. **Prostředí:** Jaký antivirus nebo bezpečnostní software používáte? Běží Windows ve virtuálním počítači nebo přes vzdálenou plochu (RDP)? Používáte VPN, firemní síť nebo filtr DNS?


Děkuji!

### egroups, 2026-12-04

Dobrý den,
1. Verze **0.4.0** x64,instalovaný.
2. **Alt+F3** se zobrazí okamžitě.
3.Pokaždé,na jakémkoliv souboru,kdykoliv.
4.To jsem nepochopil,samozřejmě že ping se snaží na něco neexistujícího.
6.Windows 10 x64 běží na normálním PC,žádný virtuál.Jsem v lokální síti,Ve firmě používáme ESET Endpoint Security.Totéž doma na domácím PC:
Bod 5. prověřím později,teď to není možné.
