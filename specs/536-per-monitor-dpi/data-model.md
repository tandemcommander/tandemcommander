# Data model

- **Thread DPI**: override set by a window that owns its thread (Find, viewer) > main window's DPI in a per-monitor thread > system DPI.
- **Graphics set** (one per DPI, built on first use, never freed before exit): environment fonts and their measures, tooltip font, toolbar / menu mark / Find image lists, five SVG sprites. All built sets are rebuilt together when colours, theme, icon set or fonts change.
- **Main-window globals** (`IconSizes`, panel font, `SimpleIconLists`, overlays): always the main window's DPI.
- Nothing is stored.
