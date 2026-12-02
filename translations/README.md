# Translations

paint.software's interface is written in French. Every other language is one
JSON file in this folder, named after its language code (`en.json`,
`pt-BR.json`, ...). You don't need to know C++ to add or improve a language.

## File format

```json
{
  "name": "Português (Brasil)",
  "qt": "pt_BR",
  "fallback": "en",
  "strings": {
    "&Fichier": "&Arquivo",
    "Pinceau": "Pincel"
  }
}
```

- `name`: the language's own name, shown in **Settings → Language**.
- `qt`: suffix of Qt's own translation (`qtbase_<qt>.qm`), used for the standard
  OK / Cancel / Yes / No buttons. Leave it empty if Qt has none.
- `fallback`: language used for strings this file doesn't translate yet
  (usually `"en"`). Without it, missing strings show in French.
- `strings`: French source text → translation. Keys must stay exactly as they
  are. Use `en.json` as a reference for what each string means.

Rules for values:
- Keep `%1`, `%2`, ... placeholders and `\n` line breaks.
- `&` marks the Alt+letter shortcut of a menu entry. Keep one `&` where the
  English has one; the eight top menu titles must all use different letters
  (the tests check this).
- Keys ending in `|something` (e.g. `"Annuler|bouton"`) are the same French word
  used in two places; the part after `|` is only a hint and is never shown.
- An empty value counts as "not translated yet".

## Adding a language

1. Copy `en.json` to `<code>.json` (e.g. `es.json`, `de.json`, `pt-PT.json`),
   set `name`, `qt` and `"fallback": "en"`, then translate the values.
2. Add the file to `translations.qrc` so it is built into the app.
3. Build and run the tests (see `CONTRIBUTING.md`), then open a pull request.

## Testing without rebuilding

Put your `<code>.json` in the user translations folder and restart the app; a
file there replaces a built-in file with the same name:

- Linux: `~/.local/share/PaintDali/translations/`
- Windows: `%LOCALAPPDATA%\PaintDali\translations\`
- macOS: `~/Library/Application Support/PaintDali/translations/`

On first start, with no language chosen yet, the app picks the system language
if a translation exists for it, and English otherwise.
