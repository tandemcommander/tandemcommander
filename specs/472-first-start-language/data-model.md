# Data model - 472

No stored data changes. `Configuration\Language` (REG_SZ, module file name) is read early and
written with the configuration exactly as before; the automatically chosen module is stored the
same way a module chosen in the selector was.

Entity: **language module** - `lang\<name>.slg`, its `LanguageID` (from its version resource,
`CLanguage::Init`). The choice works on the list `CLanguageSelectorDialog::Initialize` builds.
