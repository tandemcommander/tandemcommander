# Statická bezpečnostní analýza Tandem Commanderu

**Datum auditu** 13. prosince 2026 · **Větev** `474-regedt-registry-policy` · **Referenční revize** `c2e33e6a5c41b97a22f8dd0a1f284cd0962e3fee` · **Zkoumaná konfigurace** Windows x64, instalovaná a přenosná edice, plný Release build podle `plugins.cfg`.

## Shrnutí

Audit eviduje **22 nálezů a rizik, z toho 6 vysokých, 13 středních a 3 nízké**. Nejvyšší prioritu mají dvě nezávislé chyby SFTP, zápis mimo hranice paměti v dekodéru DMG a důvěra v zapisovatelnou sdílenou paměť mezi instancemi. Další dvě vysoká rizika mají užší předpoklady. V Git Clientu záleží na tom, kdo může měnit konfiguraci již otevřeného repozitáře. U publikace přes winget záleží na dostupnosti tokenu a původu programu `wingetcreate`.

U chyb paměťové bezpečnosti jsou doložené neplatné paměťové operace a možnost pádu. Audit neověřoval možnost spustit cizí kód ani zvýšit oprávnění. Označení **doloženo** znamená, že zdrojový kód dokládá porušení očekávané vlastnosti nebo popsané podmíněné riziko. **K ověření** znamená, že známe slabé místo, ale chybí důkaz jeho dosažitelnosti nebo konkrétního dopadu v distribuované konfiguraci. Závažnost zohledňuje běžné vstupní cesty, potřebný přístup a důsledky pro uživatele či vydávání balíčků. CVSS se nepřenášelo z hodnocení samotných knihoven na celou aplikaci.

| ID | Závažnost | Jistota | Komponenta a dopad |
| --- | --- | --- | --- |
| [SEC-01](#sec-01) | Vysoká | Doloženo | UnISO DMG/ADC, poškození paměti procesu při čtení obrazu |
| [SEC-02](#sec-02) | Vysoká | Doloženo | SFTP, potvrzení identity serveru se nepřenese správně na opakovaný handshake |
| [SEC-03](#sec-03) | Vysoká | Doloženo | Vendorizované libssh2, dosažitelný double free při otevření souboru nebo adresáře |
| [SEC-04](#sec-04) | Vysoká | Doloženo | Lokální IPC, neověřené řídicí příkazy a kopie založená na cizí délce |
| [SEC-05](#sec-05) | Vysoká | Doloženo podmíněně | Git Client, změna místní konfigurace po kontrole může povolit externí program |
| [SEC-06](#sec-06) | Vysoká | Doloženo podmíněně | Vydávání přes winget, publikační token dostane program bez ověření původu |
| [SEC-07](#sec-07) | Střední | Doloženo | UnISO ISZ, neplatná geometrie a tabulka bloků mohou shodit aplikaci |
| [SEC-08](#sec-08) | Střední | Doloženo | Aktivní FTP, datový kanál může přijmout jiného síťového partnera |
| [SEC-09](#sec-09) | Střední | Doloženo | Pasivní FTP, server určuje adresu odchozího spojení |
| [SEC-10](#sec-10) | Střední | Doloženo | FTP řídicí kanál, neomezené buffery a opakované parsování |
| [SEC-11](#sec-11) | Střední | Doloženo | Úložiště FTP/SFTP, slabá derivace klíče a reverzibilní výchozí režim |
| [SEC-12](#sec-12) | Střední | Doloženo podmíněně | Updater, lokální přesměrování zápisu před ověřením instalátoru |
| [SEC-13](#sec-13) | Střední | Doloženo podmíněně | Shell IPC, manipulace s cílem rozbalení a blokace čekajícího vlákna |
| [SEC-14](#sec-14) | Střední | Doloženo | OLE drag-and-drop, čtení mimo hranice předaných dat |
| [SEC-15](#sec-15) | Střední | Doloženo | Registry Editor, ztráta starého exportu při neúspěšném přepsání |
| [SEC-16](#sec-16) | Střední | Doloženo podmíněně | Markdown Viewer, kontrola obrázku pouze podle textu cesty |
| [SEC-17](#sec-17) | Střední | Doloženo | CI, kontrola překladů komentářů může skončit úspěchem při jiných změnách |
| [SEC-18](#sec-18) | Střední | K ověření po jednotlivých opravách | 7-Zip, SQLite a zlib, starší dodávané kopie a mezery v evidenci oprav |
| [SEC-19](#sec-19) | Střední | K ověření | Načítání knihoven, nedostatečně omezené vyhledávání závislostí |
| [SEC-20](#sec-20) | Nízká | Doloženo | Vybrané moduly, vypnutá ochrana zásobníku nebo výjimka z CFG |
| [SEC-21](#sec-21) | Nízká | Doloženo podmíněně | Volitelné FTPS, historické OpenSSL ABI bez vynuceného protokolového minima |
| [SEC-22](#sec-22) | Nízká | Doloženo | GitHub Actions, závislosti odkazované přes pohyblivé tagy a větev |

## Rozsah, postup a hranice důvěry

Inventura našla **14 610 verzovaných cest**, z nich **4 330 souborů** podle přípon zdrojů, skriptů, konfigurace a build definic, celkem zhruba **1,93 milionu fyzických řádků**. Součet zahrnuje vendorizovaný a generovaný kód i skripty v `specs/`. Podle `plugins.cfg` se aktivuje **21 z 32** pluginů. Inventura pokryla celý strom verzovaných cest. Hloubková kontrola vycházela z hranic důvěry, běžných vstupních bodů a návaznosti mezi volajícím a citlivou operací. [Politika sestavení pluginů](../plugins.cfg#L14) · [Přehled architektury](../architecture/01-project-overview.md)

| Oblast | Provedená kontrola | Rozsah výsledku |
| --- | --- | --- |
| Jádro Windows a `src/common` | Mapování startu, IPC, ACL, OLE, načítání modulů, práce s cestami a reparse body, aktualizací a ukládání hesel | Ruční průchod prioritních toků a vyhledání obdobných volání v dalších modulech |
| Vstupy z lokálních, sdílených a stažených souborů | UnISO, rozhraní archivátorů, ZIP/TAR/7-Zip/CAB, DB Viewer, PE Viewer, PictView, Markdown a sdílený WebView2 host | Detailní údaje pro doložené toky. Ostatní formáty prošly průřezovým vyhledáváním rizikových operací |
| Síť a autentizace | FTP a FTPS řídicí a datové spojení, SFTP handshake, libssh2, přihlašovací údaje, HTTP stahování a aktualizace | Ruční průchod nastavením, autentizací a konkrétními datovými toky |
| Git Client a Backlog App | Spouštění Git procesů, důvěra v repozitář, lokální HTTP rozhraní, spouštění podprocesů, autentizační hranice | Detailní kontrola Git Clientu kolem rozhodnutí o důvěře, průřezová kontrola rozhraní vývojářské aplikace |
| Instalace, přenosná edice, CI a vydávání | Build policy, instalační konfigurace, podpisy a pomocné nástroje, GitHub Actions, winget, výpis hlaviček stávajících Release PE souborů | Ruční průchod zdroji a kontrola metadat existujících binárek. Aktuální veřejné vydání a jeho serverové nastavení nebyly součástí ověření |
| Vedlejší části | Vypnuté pluginy, demo projekty, starší instalační a SFX nástroje, testy, překlady, dokumentace a vendorizované knihovny | Inventura, klasifikace podle build politiky a cílené kontroly. Individuální úplnost pokrytí všech formátů a knihoven nebyla měřena |

Tři nezávislí agenti během práce předali průběžné nálezy za jádro Windows, souborové pluginy a síťovou bezpečnost. Jejich běhy se ukončily před závěrečným souhrnem. Hlavní audit jejich dosavadní závěry porovnal se zdrojovým kódem, spojil překryv v ukládání hesel a samostatně prověřil Git Client, Registry Editor, závislosti, vydávání a CI. První čtení začalo na `eaf5072b` s rozpracovanou změnou Registry Editoru. Do referenční revize přibyly dva commity k funkcionalitě 474. Změny zasáhly tuto funkcionalitu, testy, dokumentaci a překlady. Registry Editor byl znovu přečten v referenční revizi. Při kontrole reportu byl `HEAD` na `4d08248e24db3c7212d75054c13648d289e9a65d`. Rozdíl vůči referenční revizi v té chvíli obsahoval jen dokumentaci, specifikace a backlog. V `src`, `tools`, `setup`, `.github` a `plugins.cfg` byl nulový.

Použity byly inventura Git, cílené vyhledávání `rg`, ruční čtení C/C++, projektů MSBuild, PowerShellu, TypeScriptu a YAML, porovnání s veřejným upstreamem a pasivní čtení hlaviček již postavených binárek. Nový build, spouštění programu, fuzzing, dynamická validace, komerční SAST a úplný SCA průchod neproběhly. Nelze z toho odvodit úplnost na úrovni jednotlivých funkcí ani stav všech vydaných binárek.

Nejdůležitější hranice vedou od cizího souboru k nativnímu parseru v procesu aplikace, od vzdáleného serveru k použití lokálních přihlašovacích údajů, od jiného procesu ve stejné relaci Windows k řídicímu vláknu, od lokálně zapisovatelné konfigurace ke spouštění procesů a od vstupů vydávacího workflow k publikačnímu tokenu. Dopad se řídí oprávněními daného procesu. Manifest hlavní aplikace deklaruje `asInvoker`. Hodnocení lokálního IPC navíc zohledňuje Windows Mandatory Integrity Control. [Manifest aplikace](../src/manifest.xml#L26) · [Microsoft Mandatory Integrity Control](https://learn.microsoft.com/en-us/windows/win32/secauthz/mandatory-integrity-control)

## Vysoká závažnost

<a id="sec-01"></a>

### SEC-01 | Dekodér ADC v UnISO nekontroluje hranice bufferů

**Důkaz.** UnISO registruje DMG jako archivní formát. Otevírání obrazu instancuje odpovídající parser a vrstva bloků deleguje ADC na vlastní dekodér. Vstupní a výstupní velikost pocházejí z metadat obrazu a určují velikost alokací. Samotná smyčka nekontroluje zbývající vstup před čtením tokenu a jeho dat, dostupnou historii před zpětnou referencí ani zbývající velikost výstupu před kopií. Kontrola úplného načtení komprimovaného bloku tyto tři vlastnosti nezajišťuje. [Registrace DMG](../src/plugins/uniso/uniso.cpp#L428) · [Otevření obrazu](../src/plugins/uniso/isoimage.cpp#L833) · [Výběr dekodéru](../src/plugins/uniso/BlockedFile.cpp#L370) · [Alokace a dekomprese](../src/plugins/uniso/dmg.cpp#L317)

**Dopad a předpoklady.** Otevření obrazu a načtení jím řízeného ADC bloku může způsobit čtení i zápis mimo alokovanou oblast. Plugin je ve výchozí distribuci a dekódování probíhá v hostitelském procesu. Doloženým dopadem je porušení paměťové bezpečnosti a možnost pádu. Rozsah případných dalších následků závisí na běžícím procesu a jeho mitigacích.

**Náprava a akceptace.** Validovat tabulku bloků před použitím. Dekodér má před každou operací znát zbývající vstup, zbývající výstup a délku již vytvořené historie. Doplnit kontrolované převody, stropy alokací a kontrolu přesně vyprodukované velikosti. Čtení poškozeného bloku musí skončit řízenou chybou bez nekonzistentního stavu cache. Regresní sada má zahrnout platné obrazy, přerušené čtení a zamítnutí neplatných údajů pod AddressSanitizerem.

<a id="sec-02"></a>

### SEC-02 | Souhlas SFTP není svázán s konkrétním klíčem serveru

**Důkaz.** Worker uloží identitu z prvního handshaku do `HostKeyInfo`, směruje rozhodnutí na uživatelské rozhraní a spojení se navazuje znovu. Volba jednorázového potvrzení i trvalého uložení nastaví příznak `TrustHostKeyOnce`. Při dalším handshaku tato větev dovoluje přijmout jiný neznámý či změněný klíč s dostupným otiskem. Srovnání s identitou odsouhlasenou v dialogu chybí. Po úspěchu této kontroly může následovat heslo nebo keyboard-interactive autentizace. [Získání a ověření klíče](../src/plugins/sftp/session.cpp#L673) · [Autentizace](../src/plugins/sftp/session.cpp#L915) · [Dialog a opakování](../src/plugins/sftp/session.cpp#L1133)

**Dopad a předpoklady.** Chyba se týká interaktivního případu, kdy se klíč mezi pokusy změní. Uživatel může potvrdit konkrétní otisk a aplikace následně předat přihlašovací údaje nebo souborová data protějšku s jinou identitou. Samostatnou funkčnost běžné kontroly již známého a shodného klíče zdroj potvrzuje.

**Náprava a akceptace.** U opakovaného handshaku kontrolovat celý odsouhlasený klíč spolu s hostem a portem před použitím jakékoli autentizační metody. Změnu identity považovat za nové rozhodnutí nebo spojení ukončit. Ověřit obě volby dialogu i retry po výzvě k doplnění přihlašovacích údajů.

<a id="sec-03"></a>

### SEC-03 | SFTP obsahuje dotčenou větev libssh2 z CVE-2026-66032

**Důkaz.** Evidence dodavatele v repozitáři uvádí libssh2 1.11.1 a upstream commit `a312b43325e3383c865a87bb1d26cb52e3292641`. MSBuild kompiluje místní `sftp.c` přímo do pluginu. V porovnání s upstream opravou `5e47761` je ukazatel po uvolnění stále nenulový a chybová větev s ním může nakládat jako s platným. Aplikační rozhraní otevírá adresáře a soubory přes API, které používá tuto implementaci. Jde o problém obecného SFTP kódu společného i pro WinCNG sestavení. [Evidence vendorizace](../src/common/dep/libssh2/readme.txt#L4) · [MSBuild](../src/plugins/sftp/vcxproj/sftp.vcxproj#L265) · [Místní implementace](../src/common/dep/libssh2/src/sftp.c#L1275) · [Volání při výpisu adresáře](../src/plugins/sftp/session.cpp#L1341) · [Upstream oprava](https://github.com/libssh2/libssh2/commit/5e47761) · [CVE-2026-66032](https://github.com/advisories/GHSA-83r8-6c29-8gwr)

**Dopad a předpoklady.** Nedůvěryhodný server v již autentizované relaci může při běžné souborové operaci vyvolat porušení správy haldy klienta. SEC-02 se týká identity serveru, takže oprava kteréhokoli z těchto nálezů ponechá druhý samostatně relevantní.

**Náprava a akceptace.** Zařadit ověřenou upstream opravu nebo aktualizovat vendorizovaný strom na revizi s její přítomností. Porovnat všechny místní úpravy z `readme.txt`, zaznamenat původ výsledné revize a otestovat otevírání souborů i adresářů, korektní protokolové chyby a přerušení operace. Prověřit další advisories libssh2 jednotlivě proti místnímu kódu a funkčním cestám.

<a id="sec-04"></a>

### SEC-04 | Sdílený seznam procesů přijímá příkazy i velikost od neověřeného zapisovatele

**Důkaz.** Tasklist vytváří pojmenované objekty relace a předává své ACL s širokým přístupem pro `Everyone`. Řídicí vlákno používá stáří, pořadí a vlastní PID z téže sdílené oblasti, ze které přebírá příkaz. Tyto kontroly nesvědčí o identitě odesílatele. Příjemce může provést `BREAK` nebo `TERMINATE`. Další čtenář používá `ItemsCount` přímo v délce kopie do pole od volajícího. Deklarace sdílené struktury má pevnou kapacitu a část volajících používá pevné zásobníkové pole. Stejná důvěra v počet ovlivňuje i čištění seznamu. [Příjem příkazu](../src/tasklist.cpp#L89) · [Oprávnění mapy a synchronizace](../src/tasklist.cpp#L273) · [ACL helper](../src/salamdr6.cpp#L2299) · [Kopie seznamu](../src/tasklist.cpp#L510) · [Struktura](../src/tasklist.h#L88) · [Volající v dialogu](../src/dialogs5.cpp#L3844) · [Čištění seznamu](../src/tasklist.cpp#L708)

**Dopad a předpoklady.** Proces ve stejné relaci s přístupem k daným objektům může narušit běh instance, ukončit rozpracovanou operaci nebo vyvolat přístup mimo hranice paměti při zpracování seznamu. Přístup napříč různými úrovněmi integrity závisí na skutečném zabezpečení objektu Windows. [Microsoft k prostorům názvů objektů](https://learn.microsoft.com/en-us/windows/win32/termserv/kernel-object-namespaces) · [Microsoft Mandatory Integrity Control](https://learn.microsoft.com/en-us/windows/win32/secauthz/mandatory-integrity-control)

**Náprava a akceptace.** Omezit objekty alespoň na požadovaného uživatele a relaci a určit podporovanou hranici integrity mezi instancemi. Příkazovou cestu postavit na autentizovatelném IPC a ověřovat protějšek na straně příjemce. Model dat má vynucovat validaci mapované délky, kapacity zdroje i kapacity cíle před každou kopií. Rozhodnutí přijímat z lokální validované kopie. Ověřit oddělené relace, úrovně integrity, standardní předání příkazové řádky, souběh instancí i odmítnutí neplatného počtu položek.

<a id="sec-05"></a>

### SEC-05 | Stav důvěry Git Clientu může zastarat po změně konfigurace

**Důkaz.** Při otevření se bez nálezů použije `Untrusted = false`. Obdobný stav po potvrzení zůstává v otevřené záložce. Průběžná funkce `GcTrustRecheck` se vrátí bez kontroly, pokud záložka není v režimu `Untrusted` nebo při první kontrole nenašla konfigurační include. Stav se pak čte příkazem `git status`. Přepínač pro vypnutí externího fsmonitoru se přidává pouze v nedůvěryhodném režimu. Git dovoluje, aby místní konfigurace vybrala externí fsmonitor pro operace nad indexem. [Rozhodnutí při otevření](../src/plugins/gitclient/gcdialogs.cpp#L351) · [Opakovaná kontrola](../src/plugins/gitclient/gcgit.cpp#L787) · [Čtení stavu](../src/plugins/gitclient/gcgit.cpp#L827) · [Nastavení procesu Git](../src/plugins/gitclient/gcprocess.cpp#L174) · [Dokumentace Git](https://git-scm.com/docs/git-config#Documentation/git-config.txt-corefsmonitor)

**Dopad a předpoklady.** Předpokladem je možnost upravit místní konfiguraci nebo její účinné závislosti po bezpečnostním rozhodnutí, například na zapisovatelném sdíleném pracovním stromu, a následná obnova či obsluha záložky. Konfigurace pak může povolit externí program pod účtem uživatele bez nového potvrzení v Git Clientu. Stažení běžného obsahu pracovního stromu samo o sobě nedokládá právo měnit konfiguraci nebo schopnost tuto cestu vyvolat.

**Náprava a akceptace.** Evidovat stav explicitního souhlasu odděleně od výsledku „bez nálezu“. U běžných čtení defaultně zakázat spouštění rozšiřujících procesů. Citlivé operace vázat na konkrétní schválenou konfiguraci a při změně ji znovu ověřit nebo použít izolovaný proces s omezeným přístupem. Změna místní konfigurace, přidaná include nebo změna jejího obsahu má fungovat bezpečně i v již otevřené záložce. Přesná ochrana nesmí záviset pouze na dočasném výsledku skenu.

<a id="sec-06"></a>

### SEC-06 | Publikační token se předává neověřenému programu wingetcreate

**Důkaz.** Publikační skript vezme `wingetcreate` z `PATH`. Pokud jej nenajde, použije již existující spustitelný soubor se stálým názvem v uživatelském temp nebo jej stáhne z odkazu `latest`. Žádná z těchto větví neověřuje konkrétní očekávanou verzi, SHA-256 ani podpis vykonávaného souboru. Vybraný proces obdrží `WINGET_CREATE_GITHUB_TOKEN`. Ověření Authenticode a SHA-256 ve stejném skriptu se vztahuje na instalační balíček. [Výběr a spouštění nástroje](../tools/winget/publish.ps1#L335) · [URL nástroje](../tools/winget/publish.ps1#L82) · [Ověření instalátoru](../tools/winget/publish.ps1#L254) · [Workflow vydávání](../.github/workflows/winget-publish.yml#L84)

**Dopad a předpoklady.** Tok se uplatní v režimu publikace s použitelným tokenem. Pokud je binárka v cache nebo na vyhledávací cestě pod kontrolou nedůvěryhodného subjektu, případně je narušen zdroj stahování, spuštěný program dostane přístup k tokenu. Důsledky odpovídají oprávněním účtu a tokenu, jehož dokumentovaná konfigurace zahrnuje klasické scope `public_repo` a `workflow`. Samotný zdroj neprokazuje, že je token v konkrétním nasazení nastaven.

**Náprava a akceptace.** Používat konkrétní revizi nástroje s ověřeným původem, staženou do nového adresáře s odpovídajícími oprávněními. Ověřit hash a očekávaného vydavatele těsně před spuštěním. Při chybě zůstat bez přístupu k publikačnímu tajemství. Oddělit validaci manifestu od publikace a zúžit oprávnění identity podle potřeb publikace. [GitHub k práci s tajemstvími a závislostmi workflow](https://docs.github.com/en/actions/reference/security/secure-use)

## Střední závažnost

<a id="sec-07"></a>

### SEC-07 | UnISO přebírá nekontrolovanou geometrii ISZ

**Důkaz.** Konstruktor kontroluje magic, přítomnost offsetu a podporovaný režim, avšak hodnoty šířky položky tabulky, počtu bloků a velikosti sektoru přebírá před validací domény. Šířka určuje indexování a posuny, její součin s počtem bloků řídí alokaci i čtení. Velikost sektoru se později používá jako dělitel. Některé odmítnuté alokace mají navíc odlišný úklid interního ukazatele. [Rozpoznání ISZ](../src/plugins/uniso/isoimage.cpp#L898) · [Konstruktor a zpracování tabulky](../src/plugins/uniso/isz.cpp#L60)

**Dopad a předpoklady.** Otevření obrazu s neplatnými metadaty může způsobit čtení mimo hranice, chybu aritmetiky, vyčerpání prostředků nebo pád dříve, než se uživatel dostane k obsahu. Samostatný zápis mimo hranice a spuštění kódu u této větve nebyly prokázány.

**Náprava a akceptace.** Před alokací ověřit doménu šířek, velikosti sektorů a bloků, počty, stropy a všechny součiny a rozsahy vůči fyzické velikosti souboru. Vymezit platné následnosti bloků a sjednotit správu kurzoru, návratových hodnot a vlastnictví pomocí RAII. Samostatně pokrýt hranice částečného posledního bloku a přerušeného čtení.

<a id="sec-08"></a>

### SEC-08 | Aktivní FTP přijímá první datové spojení bez ověření protějšku

**Důkaz.** `accept` vrátí adresu protějšku a obsluha z přijatého spojení rovnou vytvoří datový kanál a zavře naslouchající socket. Adresa se nesrovnává s protějškem řídicí relace. Aktivní režim byl nalezen jako výchozí v globální konfiguraci. [Zpracování příchozího spojení](../src/plugins/ftp/sockets.cpp#L2291) · [Výchozí režim](../src/plugins/ftp/ftp3.cpp#L515)

**Dopad a předpoklady.** U nešifrovaného přenosu může jiný síťově dosažitelný protějšek za vhodných časových podmínek dodat nepravá data nebo obdržet data určená pro upload. Reálný dosah závisí na dosažitelnosti listeneru, firewallu, NAT, režimu a konkrétní operaci.

**Náprava a akceptace.** Očekávaného protějška odvodit z řídicí relace a neznámý protějšek odmítnout, přičemž listener zachová možnost přijmout správné spojení. Pro FTPS ověřovat i kryptografickou vazbu, kterou zvolená TLS implementace podporuje. Ověřit kompatibilitu se schválenou topologií FTP a proxy.

<a id="sec-09"></a>

### SEC-09 | Odpověď PASV řídí adresu odchozího spojení FTP klienta

**Důkaz.** Zpracování PASV posílá IP a port ze serveru do datového socketu při výpisu, keepalive i přenosu. Cílová adresa není ve výchozím zpracování vázaná na adresu protějšku řídicí relace. Podle aktivní konfigurace může spojení vytvořit klient přímo nebo přes proxy. Kontrola FTPS, pokud je k dispozici, navazuje až na navazování socketu. Vedle toho parser desetinných polí akumuluje do `int` před kontrolou rozsahu a používá posuny se znaménkem. [Výpis adresáře](../src/plugins/ftp/ctrlcon4.cpp#L388) · [Keepalive](../src/plugins/ftp/ctrlcon2.cpp#L992) · [Upload](../src/plugins/ftp/operatsb.cpp#L1397) · [Datové spojení](../src/plugins/ftp/datacon1.cpp#L66) · [Parser odpovědi](../src/plugins/ftp/ftputils.cpp#L1683)

**Dopad a předpoklady.** Při pasivním FTP může server vyvolat odchozí kontakt klienta s jiným cílem, kterého klient nebo jeho proxy dosáhne. Účinek závisí na síti a FTP operaci. Samostatná možnost přečíst data jiné služby z této skutečnosti neplyne.

**Náprava a akceptace.** Preferovat EPSV. U PASV implicitně používat adresu ověřeného protějšku řídicího spojení a validovat port i numerické položky bez přetečení. Případnou kompatibilní výjimku omezit na konkrétní, uživatelem konfigurovanou topologii. Ověřit přímá a proxy spojení. [Příklad bezpečnějšího výchozího chování libcurl](https://curl.se/libcurl/c/CURLOPT_FTP_SKIP_PASV_IP.html)

<a id="sec-10"></a>

### SEC-10 | FTP řídicí odpověď nemá účinný strop pro platnou neukončenou syntaxi

**Důkaz.** Řídicí spojení a pracovní větev zvětšují přijímací buffer, když odpověď nedorazila celá. Parser znovu prochází starší přijatá data. Limit pro vadnou syntaxi nekryje platný prefix odpovědi, která ještě nemá konec. Velikosti bufferů a značná část aritmetiky jsou `int`. [Buffer řídicího spojení](../src/plugins/ftp/ctrlcon2.cpp#L883) · [Buffer workeru](../src/plugins/ftp/operats3.cpp#L1711) · [Parser odpovědi](../src/plugins/ftp/ftputils.cpp#L1476)

**Dopad a předpoklady.** Server řídí velikost a členění odpovědi. Může spotřebovávat paměť a CPU i uvnitř časového limitu spojení. Přesná velikost dopadu závisí na timeoutu, síti a zpracovávané operaci.

**Náprava a akceptace.** Nastavit explicitní strop délky řádky i celé odpovědi a ukončit spojení při překročení. Použít inkrementální stav parseru a kontrolované zvětšování bufferů. Ověřit fragmentovanou komunikaci, ukončené víceřádkové odpovědi a omezenou práci na každý přijatý byte.

<a id="sec-11"></a>

### SEC-11 | Uložená hesla používají slabou derivaci a v základním režimu maskování

**Důkaz.** Při explicitním uložení hesla bez aktivního hlavního hesla používá společný správce reverzibilní maskování. Režim s hlavním heslem používá formát odvozený od ZIP AES s PBKDF2-HMAC-SHA1 a 1 000 iteracemi. Konfigurace obsahuje data, která umožní ověřovat kandidáty mimo proces. Režim bez hlavního hesla produktová dokumentace popisuje. Správce se navíc při selhání kryptografického zdroje pro sůl vrací k `rand` a hlavní heslo během relace drží v běžné paměti, ve které některé cesty uvolnění výslovně nemažou obsah. [Uložení a režimy](../src/pwdmngr.cpp#L653) · [Ověřovací údaje](../src/pwdmngr.cpp#L936) · [Generování soli](../src/pwdmngr.cpp#L41) · [Derivace klíče](../src/common/dep/crypt/fileenc.c#L73) · [Počet iterací](../src/common/dep/crypt/fileenc.h#L59) · [Zásady soukromí](../PRIVACY.md#L332)

**Dopad a předpoklady.** Čtenář kopie uložené konfigurace může základní režim dekódovat a v režimu s hlavním heslem zkoušet kandidáty offline. U přenosné edice se s aplikací záměrně kopírují i nastavení. Síla ochrany v režimu hlavního hesla závisí na jeho entropii a přístupu k uloženým datům.

**Náprava a akceptace.** Zavést verzovaný formát úložiště přihlašovacích údajů s autentizovaným šifrováním. Pro běžnou instalaci zvážit DPAPI svázané s uživatelem. U přenosného formátu použít vhodný paměťově náročný KDF nebo odpovídající silnou konfiguraci PBKDF2 podle požadavků produktu. Migraci provádět transakčně po odemčení. Oddělit trezor od pravidel kompatibility ZIP. Selhání CSPRNG propagovat jako chybu a zkrátit životnost kopií tajemství. [OWASP Password Storage](https://cheatsheetseries.owasp.org/cheatsheets/Password_Storage_Cheat_Sheet.html)

<a id="sec-12"></a>

### SEC-12 | Updater může přepsat cíl přesměrovaného lokálního souboru

**Důkaz.** Cesta pro stahování vzniká z verze a končí `.part`. Rodičovské adresáře se zajišťují přes `CreateDirectoryW`. Zapisovací fáze otevře cestu s `CREATE_ALWAYS` před konečnou kontrolou stažených dat, bez bezpečného založení nového souboru v ověřeném adresáři a bez vyloučení přesměrování. Konečné ověření používá SHA-256, Authenticode s pinningem a očekávaný produkt a verzi. [Složka aktualizací](../src/updinstall.cpp#L368) · [Zapisovací fáze](../src/updinstall.cpp#L1152) · [Výpočet staging cesty](../src/updinstall.cpp#L1243) · [Finální ověření](../src/updinstall.cpp#L594) · [Microsoft k odkazům a CreateFile](https://learn.microsoft.com/en-us/windows/win32/fileio/symbolic-link-effects-on-file-systems-functions)

**Dopad a předpoklady.** Subjekt schopný vytvořit reparse bod nebo jinak přesměrovat cestu použitou updaterem může vyvolat přepsání souboru, který je otevřitelný s oprávněními aplikace, ještě před odmítnutím nevyhovujícího instalátoru. Při běžném použití je staging v uživatelském LocalAppData. Možnost výměny jmenného řetězce mezi ověřením a spuštěním v nestandardně zapisovatelné složce vyžaduje samostatné ověření. [Práce s ověřeným souborem a zahájení instalace](../src/updinstall.cpp#L928)

**Náprava a akceptace.** Rozpracovaný soubor vytvořit exkluzivně pod jedinečným názvem v adresáři s ověřenou identitou a oprávněními. Zajistit nepřesměrovatelnost jmenné cesty během zápisu i publikace a po úspěšném ověření provést atomickou změnu názvu. Při změně identity objektu bezpečně selhat. Ověřit odmítnutí přesměrované cesty, opakování přerušeného stahování a souběh více instancí.

<a id="sec-13"></a>

### SEC-13 | Shell integrace přebírá cíl rozbalení z nedůvěryhodné mapy

**Důkaz.** Shell copy-hook pracuje s mapou a mutexem s širokým přístupem. Zpracování události vyhledá příjemce podle údaje z mapy. Příjemce porovnává údaje související s aktivním clipboard požadavkem, ale cíl rozbalení přebírá ze stejné zapisovatelné mapy. Některá čekání na mutex jsou bez časového limitu. Tato mapa má vlastní životní cyklus oddělený od tasklistu v SEC-04. [Vytváření objektů Shell integrace](../src/salshlib.cpp#L48) · [Předání události](../src/tasklist.cpp#L210) · [Příjem cíle](../src/mainwnd3.cpp#L6766) · [Rozbalení archivu](../src/salshlib.cpp#L856)

**Dopad a předpoklady.** Proces s přístupem k objektům ve stejné relaci může při existujícím požadavku ovlivnit umístění výstupu nebo zdržet příjemce zablokováním zámku. Dopad se řídí oprávněními a stavem původní operace. Silnější závěr o překročení úrovní integrity vyžaduje ověření reálného ACL a úrovně integrity objektů.

**Náprava a akceptace.** Použít ACL omezené na relevantní identitu, časově omezit čekání a svázat odpověď i cíl s konkrétním původním požadavkem. Ověřit totožnost protějšku a odmítnout nesoulad před zahájením rozbalení. Zachovat korektní kopírování z archivu přes clipboard a Explorer.

<a id="sec-14"></a>

### SEC-14 | OLE data se čtou bez ověření velikosti alokace

**Důkaz.** Rozhraní pro drag-and-drop přijímá `IDataObject`, z nějž načítá registrované formáty Tandem Commanderu. U číselné položky čte po `GlobalLock` bez kontroly `GlobalSize`. U textu kopíruje z předané paměti s omezením kapacity cíle, aniž ověří ukončení řetězce uvnitř zdrojové reprezentace. Tok je dostupný z obsluhy normálního DropTarget. [Čtení OLE dat](../src/salshlib.cpp#L146) · [Volající DropTarget](../src/shellib.cpp#L763) · [Zpracování upuštění](../src/shellib.cpp#L1175)

**Dopad a předpoklady.** Cizí nebo vadný poskytovatel `IDataObject` může při interakci uživatele vyvolat čtení za koncem předaného objektu a pád. Kapacita cíle je u textové kopie omezená. Doložený problém leží na straně nevalidovaného zdroje.

**Náprava a akceptace.** Validovat typ média, skutečnou délku a ukončení před čtením. Data vyměňovat přes jasně verzovanou reprezentaci a po konverzi zkontrolovat významové rozsahy. Při neplatném formátu uvolnit prostředky metodou stanovenou rozhraním OLE a ukončit drop bez vedlejšího účinku.

<a id="sec-15"></a>

### SEC-15 | Registry Editor odstraní původní export před úspěchem nového

**Důkaz.** Potvrzené přepsání nejdřív odstraní příznak jen pro čtení a existující soubor smaže. Až poté se spouští `reg.exe` nebo `regedit.exe`. Po čekání se kontroluje existence výstupu. Návratový kód procesu se nepoužívá a běh může i po zobrazení chyby dojít k `return TRUE`. `CreateProcessW` navíc dostává `NULL` v `lpApplicationName`. Sestavení příkazové řádky se opírá o ruční uvozování a při selhání získání systémové cesty se může přejít na samotný název exe. [Ochrana politikou a přepis](../src/plugins/regedt/export.cpp#L8) · [Mazání a sestavení příkazové řádky](../src/plugins/regedt/export.cpp#L74) · [Spuštění, čekání a výsledný stav](../src/plugins/regedt/export.cpp#L148)

**Dopad a předpoklady.** Při běžné chybě spuštění, odmítnutí exportu nebo neúplném výstupu uživatel může ztratit poslední funkční zálohu registru. Chybný stav může být navíc hlášen jako úspěch volajícímu. Možný chybný výběr programu nebo parsování argumentů představuje další důvod k úpravě volání, konkrétní zneužití z těchto větví nebylo doloženo.

**Náprava a akceptace.** Export nejprve vytvořit do jednoznačného pomocného souboru ve stejné složce. Vyžadovat úspěšný výsledek procesu a smysluplný výstup a až potom atomicky nahradit cíl s odpovídající kontrolou reparse bodů. Používat absolutní ověřenou systémovou cestu v `lpApplicationName` a bezpečné sestavení argumentů s kontrolou návratových hodnot. Povolit zrušení nebo časový limit čekání. Ověřit, že selhání zachová původní obsah i atributy a vrátí chybu.

<a id="sec-16"></a>

### SEC-16 | Markdown Viewer při načtení obrázku neověří skutečný cíl souboru

**Důkaz.** Lokální obrázek se klasifikuje podle tvaru odkazu. Absolutní cesty a textová navigace k rodiči se odmítnou. Výsledná cesta se následně otevírá `CreateFileW`, který může projít přes reparse body. Před čtením se nezjišťuje skutečná poloha otevřeného cíle vzhledem ke složce dokumentu. Výstup se nabízí jako interní zdroj WebView2. [Klasifikátor odkazu](../src/plugins/mdview/htmlgen.cpp#L103) · [Čtení souboru](../src/plugins/mdview/webglue.cpp#L35) · [Obsluha zdroje](../src/plugins/mdview/webglue.cpp#L126) · [Chování Win32 při práci s odkazy](https://learn.microsoft.com/en-us/windows/win32/fileio/symbolic-link-effects-on-file-systems-functions)

**Dopad a předpoklady.** Pokud relativní odkaz prochází existujícím reparse bodem, může se klient pokusit načíst obsah mimo složku dokumentu. Záleží na dostupnosti a oprávněních cíle. Přímé vzdálené odeslání přečtených bytů tímto tokem není doloženo. Host dokumentu vypíná skripty a zprávy WebView2 a používá restriktivní CSP. [Konfigurace Markdown hostu](../src/plugins/mdview/webglue.cpp#L86) · [CSP sdíleného hostu](../src/common/webhost/webhost.cpp#L258)

**Náprava a akceptace.** Otevřený soubor validovat pomocí jeho handle a ověřené identity složky dokumentu. Pro operaci pod hranicí důvěry zvolit pravidlo pro odkazy uvnitř kořene a odmítnout ostatní. Ověřit lokální disky, UNC a odkazované adresáře. Samostatně doplnit časový a velikostní rozpočet při synchronním zpracování vzdálených obrázků po souhlasu. Současný limit 32 MiB se kontroluje až po zvětšení bufferu. [Stahování obrázků](../src/plugins/mdview/remotefetch.cpp#L69)

<a id="sec-17"></a>

### SEC-17 | CI kontrola změn komentářů nepokrývá celý rozdíl PR

**Důkaz.** Workflow vybírá změněné cesty pomocí `--diff-filter=ACMR`, takže v něm chybí smazání. Ze zbytku vynechává všechny cesty mimo seznam přípon C/C++. U události `synchronize` s dostupnými SHA bere pouze poslední rozsah push, zatímco větev pro jiné události buduje rozdíl z merge-base. Závěrečný úspěch se tak může týkat jen filtrované části změn nebo poslední aktualizace. [Výběr změn](../.github/workflows/pr-comments-guard.yml#L153) · [Filtr přípon](../.github/workflows/pr-comments-guard.yml#L238) · [Vyhodnocení](../.github/workflows/pr-comments-guard.yml#L310)

**Dopad a předpoklady.** Pokud reviewer nebo pravidla větve používají zelenou kontrolu jako záruku „mění se pouze komentáře“, zelený výsledek nemusí potvrdit tento předpoklad pro aktuální PR. Vyhodnocení organizačního dopadu závisí na nastavení GitHubu, které audit nevstupoval měnit ani ověřovat.

**Náprava a akceptace.** Při každém relevantním běhu zkontrolovat celý aktuální rozdíl vůči základně, reprezentovat změny včetně smazání a změn typu a cesty mimo explicitní kontrakt zamítnout nebo vyžadovat samostatnou kontrolu. Používat příslušnou build konfiguraci i pro podmíněně překládané větve. Workflow může metadatovou kontrolu s labelem držet odděleně od nezvýhodněného zpracování PR obsahu. Stávající job má read-only token a `persist-credentials: false`. Checkout hlavy PR přesto výslovně volí v kontextu `pull_request_target`. [Checkout a oprávnění](../.github/workflows/pr-comments-guard.yml#L59) · [GitHub k práci s nedůvěryhodným checkoutem](https://docs.github.com/en/actions/reference/security/secure-use#mitigating-the-risks-of-untrusted-code-checkout)

<a id="sec-18"></a>

### SEC-18 | Další vendorizované knihovny potřebují ověření bezpečnostních oprav podle skutečného volání

| Knihovna | Statický stav a dostupnost | Závěr pro Tandem Commander |
| --- | --- | --- |
| 7-Zip `26.03` | Zdrojová verze v aktivním pluginu. Upstream po ní zaznamenává bezpečnostní opravy ve verzích 26.04, 26.05 a 26.06. [Místní verze](../src/plugins/7zip/7za/C/7zVersion.h#L4) · [Historie 7-Zip](https://www.7-zip.org/history.txt) | Aktualizace je prioritní kvůli zpracování cizích dat v procesu aplikace. Konkrétní průnik opravených formátů a funkcí do omezeného sestavení `7za.dll` zůstává k ověření po jednotlivých opravách. |
| SQLite `3.28.0` | Sestavuje se a dynamicky načítá z `utils/sqlite.dll`. Jádro otevírá konfigurační databázi Google Drive v režimu read-only a připravuje pevný dotaz na objekt ze schématu. [Amalgamace](../src/common/dep/sqlite/sqlite3.c#L1165) · [Volání SQLite](../src/shiconov.cpp#L110) · [SQLite k dosahu CVE](https://www.sqlite.org/cves.html) | Pokud je lokální databáze nedůvěryhodná, je relevantní i interpretace schématu, například pohled použitý namísto tabulky. Při pevném dotazu nevzniká automaticky dosah chyb vyžadujících volně zadané SQL nebo nezapnutá rozšíření. |
| zlib `1.2.11` | Kompilovaná společná knihovna má wrapper pro `deflate` a `inflate`. Nejméně FTP používá kompresní wrapper v určitém režimu přenosu a UnISO používá dekompresi. Samostatný ZIP plugin má také vlastní implementaci. [Místní verze](../src/common/dep/zlib/zlib.h#L40) · [Wrapper](../src/salzlib.cpp#L18) · [FTP](../src/plugins/ftp/datacon2.cpp#L856) · [CVE-2018-25032](https://nvd.nist.gov/vuln/detail/CVE-2018-25032) · [CVE-2022-37434](https://nvd.nist.gov/vuln/detail/CVE-2022-37434) | Opravy ověřit proti konkrétním spotřebitelům a použitým parametrům. Průchod volání nenašel běžného klienta `inflateGetHeader`, který vyžaduje uvedená chyba z roku 2022. Chyby samostatných utilit minizip nebo untgz nelze přiřadit pouze podle verze zlib. |

**Náprava a akceptace.** Udržovat pro každou přibalenou knihovnu přesnou upstream revizi, seznam místních patchů, konfiguraci sestavení, mapu spotřebitelů a stav relevantních advisories. Odvodit SBOM z distribuovaných binárek a MSBuild položek. U SQLite prověřit dohled nad původem konfiguračního souboru, omezení schématu a příslušné moderní hardening přepínače. Backport doložit kódem a kontrolou distribuovaného artefaktu. SEC-03 už má samostatně doloženou místní relevanci.

<a id="sec-19"></a>

### SEC-19 | Závislosti DLL některých modulů používají výchozí vyhledávání

**Důkaz.** Načítání základních modulů, pluginů a jazykových modulů používá `SalLoadLibrary` s `LoadLibraryW`. Některé cesty skládají absolutní umístění hlavního modulu, ale jeho závislosti se mohou vyhledávat samostatně. V aplikaci jsou i přímá načtení bez adresářových příznaků. Askpass a novější systémová volání v Git Clientu již ukazují použití explicitně omezeného vyhledávání. [Centrální načítání](../src/common/salfileio.cpp#L256) · [Načtení pluginu](../src/plugins1.cpp#L2300) · [EXIF](../src/plugins/pictview/pictview.cpp#L1559) · [Omezení v askpass](../src/plugins/gitclient/askpass/tcgitaskpass.cpp#L453) · [Microsoft k pořadí vyhledávání](https://learn.microsoft.com/en-us/windows/win32/dlls/dynamic-link-library-search-order)

**Dopad a předpoklady.** Kód vytváří podmínky, které je potřeba ověřit proti konkrétním importům, seznamu KnownDLLs, aktuálnímu adresáři a ACL při spouštění ze sdílení či v přenosné edici. Audit neidentifikoval potvrzené podstrčení konkrétní importované knihovny v dodávaném sestavení.

**Náprava a akceptace.** Omezit načítání systémových knihoven na System32, u vlastních knihoven vyžadovat ověřený adresář aplikace a vymezit bezpečný rozsah řešení závislostí. Jazykové prostředky otevřít jako zdroje, kde pro ně nejsou potřeba výkonné vstupní body. Ověřit kompatibilitu oficiálních i uživatelských pluginů, installed a portable, a vznik každého procesu s cizím pracovním adresářem. [Microsoft k bezpečnému načítání DLL](https://learn.microsoft.com/en-us/windows/win32/dlls/dynamic-link-library-security)

## Nízká závažnost

<a id="sec-20"></a>

### SEC-20 | Některé binárky mají výjimky z kompilátorových mitigací

**Důkaz.** `sqlite`, `salopen` a `shellext` mají v projektových vlastnostech `BufferSecurityCheck` vypnutou. SQLite je přítomná v lokálním plném Release výstupu. Sdílené MSBuild nastavení přidává Release CFG s možností výjimky. `fcremote.exe` byl v lokálním výstupu jediný exe/dll/spl bez příznaku CFG. U 229 existujících x64 PE souborů (`exe`, `dll`, `spl`, `slg`) mělo 228 příznak CFG, 220 příznak `DYNAMIC_BASE` a všech 229 `NX_COMPAT` a `HIGH_ENTROPY_VA`. Devět PE bez `DYNAMIC_BASE` bylo z typu `slg`. Jde o výpis příznaků z pasivně přečtených hlaviček, nikoli o určení úplné konfigurace mitigací za běhu. [SQLite flags](../src/vcxproj/sqlite/sqlite_base.props#L18) · [SalOpen flags](../src/vcxproj/salopen/salopen_base.props#L17) · [Shell extension flags](../src/vcxproj/shellext/shellext_base.props#L20) · [Pravidla CFG](../src/Directory.Build.targets#L67) · [Příznaky PE](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format) · [Microsoft k /GS](https://learn.microsoft.com/en-us/cpp/build/reference/gs-buffer-security-check?view=msvc-170)

**Dopad a předpoklady.** Vypnutá mitigace sama o sobě neprokazuje chybu paměti. Pokud dotčený modul obsahuje takovou chybu, může se snížit schopnost procesu omezit její dopad. Lokální Release výstup nemá v tomto auditu ověřenou shodu s referenční revizí ani s konkrétním vydaným balíčkem.

**Náprava a akceptace.** Ověřit vstupní body a inicializaci runtime, postupně zapnout `/GS` a CFG tam, kde to build dovolí, a zbývající výjimky doložit. Kontrolovat nastavení na artefaktech v CI. Pro parsery nad cizími daty doplnit neveřejný build s AddressSanitizerem.

<a id="sec-21"></a>

### SEC-21 | Volitelný FTPS používá historické rozhraní OpenSSL

**Důkaz.** Ve zdroji jsou hlavičky OpenSSL 1.0.1c. FTPS se spoléhá na externí legacy DLL z aplikační složky `utils`. Zapnutí `SSL_OP_ALL` nevyjadřuje minimální TLS verzi. V kontrolovaném výstupu `Release_x64` se požadované DLL nenašly. [OpenSSL hlavička](../src/plugins/ftp/openssl/opensslv.h#L28) · [Načtení knihoven](../src/plugins/ftp/ssl.cpp#L773) · [Konfigurace kontextu](../src/plugins/ftp/ssl.cpp#L828) · [Přehled závislostí](../architecture/04-dependencies.md#L58)

**Dopad a předpoklady.** Riziko je relevantní, když správce či uživatel funkci zprovozní externími historickými knihovnami. Z checkoutu nelze určit jejich verzi v takové instalaci, povolené protokoly na konkrétním spojení ani výsledný stav známých CVE. Samotné běžné FTP zůstává protokolem s jinými bezpečnostními vlastnostmi a jeho implementační chyby řeší SEC-08 až SEC-10.

**Náprava a akceptace.** Pokud se má FTPS podporovat, navázat jej na auditovanou moderní TLS implementaci, definovat vynucené protokolové minimum, ověřovat certifikát a identitu serveru a otestovat vazbu datového kanálu. V distribuci popsat potřebné knihovny a jejich aktualizační postup.

<a id="sec-22"></a>

### SEC-22 | GitHub Actions nejsou připnuté k neměnným revizím

**Důkaz.** Workflows vybírají akce přes `@v7`, `@v9`, `@v3`, `@v1` a v jednom případě `@master`. Jde o reference, jejichž obsah se může změnit bez commitu v Tandem Commanderu. Platí to i pro checkout ve workflow, které publikuje přes winget. [Build workflow](../.github/workflows/pr-msbuild.yml#L38) · [Publikační workflow](../.github/workflows/winget-publish.yml#L47) · [GitHub k připínání akcí](https://docs.github.com/en/actions/reference/security/secure-use#using-third-party-actions)

**Dopad a předpoklady.** Riziko vyžaduje kompromitaci dodavatele akce, převzetí reference nebo chybnou aktualizaci. Oprávnění se liší podle jobu. Audit nenašel důkaz, že k takové události došlo.

**Náprava a akceptace.** Připnout akce k plným ověřeným commit SHA, uvést odpovídající verzi v komentáři a aktualizovat je s dohledatelným review. Pro vydávání ověřit oddělení oprávnění a dostupnost tajemství po jednotlivých krocích.

## Ověřené kontroly a závěry s omezeným dosahem

- **Updater a vydávání.** Kód updateru ověřuje podpis a schváleného signatáře, hash a očekávaný produkt a verzi. Publikace do wingetu nezávisle ověřuje podpis instalačního souboru proti očekávanému certifikátu a do manifestu zapisuje SHA-256. SEC-06 se vztahuje na pomocný vydávací program. SEC-12 se týká dřívějšího lokálního zápisu. Volba `SkipSignatureCheck` existuje pro vývojářské použití a workflow ji do skriptu nepředává. [Updater](../src/updinstall.cpp#L513) · [Winget podpis](../tools/winget/publish.ps1#L254) · [Argumenty workflow](../.github/workflows/winget-publish.yml#L93)
- **Registry Editor, politika 474.** V uvažované revizi se kontroluje `DisableRegistryTools` v uživatelské i strojové větvi a existují guardy na změně cesty, výpisu, hledání, operacích nad položkami i před/po dialogu exportu. Čtení politiky neodlišuje některá selhání API od nepřítomné hodnoty. Pokud má aplikace politiku vynucovat i při chybě čtení, je vhodné zpřesnit kontrakt a rozhodnutí auditovat. Čtení politiky je produktová kontrola. Oprávnění ke klíčům dále vynucuje Windows. Pozdější stav backlogu už eviduje ztrátu původního exportu z SEC-15. [Vyhodnocení politiky](../src/plugins/regedt/utils.cpp#L625) · [Kontrola vstupu do FS](../src/plugins/regedt/fs2.cpp#L297) · [Kontrola exportu](../src/plugins/regedt/export.cpp#L11) · [Položka backlogu](../backlog/items/registry-editor-export-deletes-the-old-file-before-the-new/desc.md#L19)
- **Markdown a WebView2.** Vzdálené obrázky se povolují opt-in, WinHTTP na požadavku zakazuje automatické cookies a autentizaci a při selhání konfigurace požadavek neodešle. Sdílený host omezuje navigaci a zdroje, host objects a oprávnění. Statická kontrola nedokládá automatické odeslání přihlašovacích údajů ani skriptové spuštění z dokumentu po standardní cestě. Podmínkou síťového rizika mimo očekávané cíle zůstává režim vzdálených obrázků a politika redirectů. Tento tok nebyl dynamicky ověřen. [Souhlas a tabulka zdrojů](../src/plugins/mdview/webglue.cpp#L126) · [WinHTTP](../src/plugins/mdview/remotefetch.cpp#L24) · [Omezení a oprávnění WebView2](../src/common/webhost/webhost.cpp#L395) · [Microsoft k WinHTTP](https://learn.microsoft.com/en-us/windows/win32/winhttp/winhttp-security-considerations)
- **Vývojářská Backlog App.** Server naslouchá na loopbacku. Kontrola příchozích požadavků kombinuje očekávaný `Host`, omezení `Origin`, Fetch Metadata a bearer token. Bootstrap používá dočasné kódy a procesový adaptér standardně předává argumenty bez shellu. Jde o kontrolu návrhu hranice. Závěr o všech jednotlivých mutačních routách nebo agentních procesech z ní neplyne. [Listen](../tools/backlog-app/packages/server/src/server.ts#L134) · [Bezpečnostní pravidla](../tools/backlog-app/packages/server/src/gate/rules.ts#L93) · [Tokeny](../tools/backlog-app/packages/server/src/gate/token.ts#L43) · [Spouštění podprocesů](../tools/backlog-app/packages/server/src/proc/spawn.ts#L155)
- **Pluginy a izolace.** Software používá nativní pluginové moduly v procesu hostitele. Hranice při práci s archivy, přejmenování a obnově závisí na konkrétní cestě. Existují sdílené kontroly pro identitu souborů, bezpečnou výměnu cíle i reparse body. Statické vyhledávání jednotlivých cest neposkytuje důkaz univerzální ochrany všech archivátorů před výstupem z cílové složky. [Identita souborů](../src/common/salsamefile.h#L203) · [Bezpečná výměna souboru](../src/common/salsafereplace.h#L154) · [Kontrola cíle obnovy](../src/plugins/undelete/restore.cpp#L126)
- **Instalace a starší cíle.** Hlavní kompilace, distribuční politika a Inno Setup určují dopad jednotlivých projektů. Existence historického SFX projektu v řešení a vypnutých pluginů ve stromu sama o sobě nedokládá distribuci. PE Viewer obsahuje obsluhu výjimek pro některé chybné vstupy. Z ní nelze odvodit úplnou kontrolu všech mapovaných struktur. [Instalační soubory](../setup/tandemcommander.iss#L73) · [Build politika](../plugins.cfg#L14) · [Kontrola PE Vieweru](../src/plugins/peviewer/pefile.cpp#L14)
- **Dříve evidované opravy závislostí.** Aktuální popis distribuce uvádí sdílenou kopii bzip2 1.0.8. Existující projektová evidence 471 uvádí sjednocení dříve dotčených kopií a následný test TAR pluginu. Jde o výsledky zaznamenané projektem před dokončením reportu. Opakování testu nebylo součástí tohoto auditu. Projekt už v backlogu eviduje požadavek na SBOM a kontrolu CVE při vydání, která souvisí se SEC-18. [Evidence bzip2](../doc/third_party.txt#L40) · [Projektový záznam opravy](../specs/471-bzip2-cve-fix/fix-log.md#L53) · [Položka backlogu pro SBOM](../backlog/items/sbom-and-vendored-cve-check-per-release/desc.md#L19)

## Doporučené pořadí oprav a ověření

| Pořadí | Oblast | Podmínka uzavření |
| --- | --- | --- |
| 1 | SFTP a libssh2, SEC-02 a SEC-03 | Opravené ověření identity před autentizací v obou režimech souhlasu. Upstream oprava je prokazatelně v kódu použitém při buildu a změny jsou ověřené na běžném SFTP provozu. |
| 1 | Parsery UnISO, SEC-01 a SEC-07 | Validace velikostí, historie a geometrie před použitím. Pokryté chybové stavy archivu, regression fixtures pro platné soubory a ověření parserů pod sanitizéry. |
| 1 | Lokální IPC a Git, SEC-04, SEC-05 a SEC-13 | Příjemce vynucuje identitu, velikosti a časové limity. Důvěra Git se při změnách účinné konfigurace znovu vyhodnocuje a pasivní operace mají bezpečný výchozí režim. |
| 1 | Publikační workflow, SEC-06 | Publikační token se zpřístupní až procesu z ověřeného, připnutého artefaktu. Záznam ověření dovoluje shodu ověřit bez zveřejnění tajemství. |
| 2 | Síť, úložiště, updater a zápisy, SEC-08 až SEC-12 a SEC-14 až SEC-16 | Ověřené adresy socketů, konečné rozpočty parserů, bezpečná migrace trezoru, transakční výstupy a validace původu lokálních i OLE dat. |
| 3 | Průběžné řízení závislostí a hardening, SEC-17 až SEC-22 | CI kontroluje celý zamýšlený rozsah, eviduje provenienci knihoven, vyhodnocuje importy a mitigace na hotových binárkách a drží explicitní seznam výjimek. |

Další hloubkový průchod by měl prověřit dosažitelnost paměťových chyb ve zbývajících nativních parserech, skutečné cíle extrakce při přesměrovaných adresářích a identitu objektů při přechodu mezi běžnou a zvýšenou instancí Windows. V CI mají smysl opakovatelné kontroly formátů s nezávislými testovacími daty, analýza zdrojů se skutečnými přepínači MSBuild a evidence toho, které opravy se dostaly do artefaktu.

## Celkový dojem z projektu

Tandem Commander se mi líbí. Má jasnou představu o tom, čím chce být. Klávesnicový dvoupanelový správce souborů rozvíjí ve věcech, které jsou při každodenní práci opravdu znát. Unicode a dlouhé cesty, přenosná edice, SFTP a integrované prohlížeče mi dávají smysl jako součást jednoho produktu.

Technicky na mě nejlépe působí péče o starý kód. Je dohledatelné, které pluginy se skutečně dodávají, jak se ověřuje podpis aktualizace a proč některé souborové operace používají společné ochrany. U rizikových změn jsem často našel i testy a záznamy o tom, co se při ověřování zjistilo. Dokumentace je místy tak rozsáhlá, že orientace v aktuálním stavu zabere čas.

Největší slabinu vidím v tom, kolik komponent sdílí jeden proces a jeho oprávnění. Chyba v dekodéru obrazu nebo v síťovém pluginu proto může zasáhnout celý správce souborů. Právě tady podle mě audit ukázal největší rozdíl mezi kvalitou jednotlivých oprav a odolností aplikace jako celku.
