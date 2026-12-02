#pragma once

#include <QList>
#include <QString>

// Lightweight UI translation layer. The source strings are French (the language
// the UI was written in). Every other language lives in its own JSON file under
// translations/ (embedded in the binary), so adding a language means adding one
// file — see translations/README.md. A file with the same name dropped into the
// user's translations folder (userTranslationsDir()) is picked up at start-up
// and wins over the embedded one, so translators can test without rebuilding.
namespace I18n {

// The source language: always available, needs no file.
inline constexpr const char *kFrench = "fr";

struct LanguageInfo {
    QString code;   // file name without ".json", e.g. "en", "pt-BR"
    QString name;   // native name shown in Settings, e.g. "Português (Brasil)"
};

// Every language that can be selected, French first, then sorted by name.
QList<LanguageInfo> availableLanguages();

// Unknown codes fall back to English.
void setLanguage(const QString &code);
QString language();

// Persisted in QSettings under "ui/language". With no saved choice the system
// language is used when a translation exists for it, English otherwise.
void loadFromSettings();
void saveToSettings();

// Loads Qt's own translations for the current language. Qt renders the standard
// dialog buttons (OK / Cancel / Yes / No / Save) itself, so without this they
// stay English inside an otherwise translated UI. Call after setLanguage().
void applyQtTranslations();

// Where users can drop extra or updated <code>.json files.
QString userTranslationsDir();

// Translate a French UI string. Returns it unchanged when the language is
// French, or when no translation exists in the language or its fallback (so
// untranslated strings degrade gracefully rather than disappearing).
QString t(const QString &french);

} // namespace I18n

// Short alias used at call sites.
inline QString TR(const QString &french) { return I18n::t(french); }
