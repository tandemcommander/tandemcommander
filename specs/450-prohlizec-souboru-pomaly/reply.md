state: not-sent

Draft answer to GitHub issue #38 (feature 450), to be posted by the maintainer after the release
that carries it; then close the issue. The reporter wrote in Czech, so the answer is Czech:

---

Děkuji za odpovědi, pomohly najít příčinu.

**Co se dělo:** prohlížeče (Prohlížeč kódu i Markdownu) běží na enginu WebView2. Skrytá instance
enginu, kterou program drží připravenou kvůli rychlému otevření, nechávala zapnutou kontrolu
SmartScreen, a engine ji pak uplatnil na každé okno prohlížeče. Před zobrazením obsahu se proto
čekalo na DNS dotaz na interní adresu prohlížeče - když DNS server odpovídá pomalu nebo vůbec,
čekal každý pohled až zhruba 2 s (u nás naměřeno 2,0-2,3 s). Zároveň se adresa odesílala do
SmartScreenu, ačkoli program slibuje, že kontroly SmartScreen vypíná.

**Oprava (připravena pro příští verzi):** SmartScreen se teď vypíná na všech oknech enginu
jedním společným pravidlem. Se zpomaleným DNS se obsah objeví 70-90 ms po F3 (asi 0,3 s, když se
engine teprve startuje) a do SmartScreenu neodchází nic.

**Do vydání to jde obejít:** v konfiguraci Prohlížeče kódu i Prohlížeče Markdownu vypnout volbu
„Udržovat vykreslovací engine připravený pro okamžité zobrazení". Pak se čekání neprojeví
(první zobrazení po delší pauze bude jen o něco pomalejší, než se engine nastartuje).

Pokud by i po aktualizaci trvalo zobrazení déle než zhruba sekundu, napište prosím, jak dlouho a
zda jen napoprvé, nebo pokaždé - zbylý čas by už šel na start enginu na Vašem počítači.

---

The previous reply (questions 1-6) was sent on 2026-12-03; its text is in `issue.md` under *Comments*.
