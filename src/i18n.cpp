#include "i18n.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLibraryInfo>
#include <QLocale>
#include <QSettings>
#include <QStandardPaths>
#include <QTranslator>

#include <algorithm>

namespace {

// One translations/<code>.json file. Keys are the French source strings (the
// same text passed to TR(), including any "|context" suffix).
struct Catalogue {
    QString name;      // native language name
    QString qt;        // suffix of Qt's own catalogue (qtbase_<qt>.qm), may be empty
    QString fallback;  // language consulted for strings this file lacks
    QHash<QString, QString> strings;
};

const QString kEnglish = QStringLiteral("en");

// Matches the default in loadFromSettings(), for any code path that runs before it.
QString g_lang = kEnglish;

bool loadCatalogue(const QString &path, Catalogue &out) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return false;
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        qWarning("i18n: ignoring %s: %s", qPrintable(path), qPrintable(err.errorString()));
        return false;
    }
    const QJsonObject root = doc.object();
    out.name = root.value("name").toString();
    out.qt = root.value("qt").toString();
    out.fallback = root.value("fallback").toString();
    const QJsonObject strings = root.value("strings").toObject();
    out.strings.reserve(strings.size());
    for (auto it = strings.begin(); it != strings.end(); ++it) {
        const QString v = it.value().toString();
        if (!v.isEmpty()) out.strings.insert(it.key(), v);  // empty = not translated yet
    }
    return true;
}

// Embedded files first, then the user's folder, so a user file of the same name
// replaces the embedded one.
const QHash<QString, Catalogue> &catalogues() {
    static const QHash<QString, Catalogue> all = [] {
        QHash<QString, Catalogue> m;
        for (const QString &dir : {QStringLiteral(":/translations"), I18n::userTranslationsDir()}) {
            const QDir d(dir);
            for (const QFileInfo &fi : d.entryInfoList({QStringLiteral("*.json")}, QDir::Files)) {
                const QString code = fi.completeBaseName();
                if (code == QLatin1String(I18n::kFrench)) continue;  // the source needs no file
                Catalogue c;
                if (!loadCatalogue(fi.absoluteFilePath(), c)) continue;
                if (c.name.isEmpty()) c.name = code;
                m.insert(code, c);
            }
        }
        return m;
    }();
    return all;
}

bool isKnown(const QString &code) {
    return code == QLatin1String(I18n::kFrench) || catalogues().contains(code);
}

// Picks the best available language for the system locale ("pt-BR" exactly,
// otherwise any "pt-*"), or an empty string when none matches.
QString systemLanguage() {
    QStringList codes = catalogues().keys();
    codes << QString::fromLatin1(I18n::kFrench);
    std::sort(codes.begin(), codes.end());
    for (QString ui : QLocale::system().uiLanguages()) {
        ui.replace('_', '-');
        for (const QString &c : codes)
            if (c.compare(ui, Qt::CaseInsensitive) == 0) return c;
        const QString lang = ui.section('-', 0, 0);
        for (const QString &c : codes)
            if (c.section('-', 0, 0).compare(lang, Qt::CaseInsensitive) == 0) return c;
    }
    return {};
}

} // namespace

namespace I18n {

QList<LanguageInfo> availableLanguages() {
    QList<LanguageInfo> list;
    for (auto it = catalogues().begin(); it != catalogues().end(); ++it)
        list.append({it.key(), it.value().name});
    std::sort(list.begin(), list.end(), [](const LanguageInfo &a, const LanguageInfo &b) {
        return QString::localeAwareCompare(a.name, b.name) < 0;
    });
    list.prepend({QString::fromLatin1(kFrench), QStringLiteral("Français")});
    return list;
}

void setLanguage(const QString &code) { g_lang = isKnown(code) ? code : kEnglish; }
QString language() { return g_lang; }

QString userTranslationsDir() {
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
           + QStringLiteral("/PaintDali/translations");
}

void applyQtTranslations() {
    // Qt draws the standard buttons (OK / Cancel / Yes / No / Save) from its own
    // catalogue, which our files never see. English is Qt's built-in default, so
    // only other languages need a catalogue loaded — and the previous one is
    // removed first so a language switch takes effect without a restart.
    static QTranslator *qtTranslator = nullptr;
    if (qtTranslator) {
        QCoreApplication::removeTranslator(qtTranslator);
        delete qtTranslator;
        qtTranslator = nullptr;
    }
    QString suffix;
    if (g_lang == QLatin1String(kFrench)) suffix = QStringLiteral("fr");
    else suffix = catalogues().value(g_lang).qt;
    if (suffix.isEmpty()) return;

    auto *t = new QTranslator;
    // qtbase_*.qm ships in a separate package; if it is missing, Qt simply keeps
    // its English strings rather than failing.
    if (t->load(QStringLiteral("qtbase_") + suffix,
                QLibraryInfo::path(QLibraryInfo::TranslationsPath))) {
        QCoreApplication::installTranslator(t);
        qtTranslator = t;
    } else {
        delete t;
    }
}

void loadFromSettings() {
    QSettings s("PaintDali", "PaintDali");
    // A language picked in Settings always wins. Without one, follow the system
    // language when we have it, else English: the app ships worldwide, so it is
    // the more widely understood choice.
    QString v = s.value("ui/language").toString();
    if (v.isEmpty() || !isKnown(v)) v = systemLanguage();
    setLanguage(v.isEmpty() ? kEnglish : v);
}

void saveToSettings() {
    QSettings s("PaintDali", "PaintDali");
    s.setValue("ui/language", g_lang);
}

QString t(const QString &french) {
    // A "text|context" key disambiguates one French string that needs two
    // different translations — "Annuler" is Undo in the Edit menu but Cancel on
    // a dialog button, and one key can only hold one of them. The context
    // suffix is never displayed.
    const int bar = french.indexOf(QLatin1Char('|'));
    const QString plain = (bar < 0) ? french : french.left(bar);
    if (g_lang == QLatin1String(kFrench)) return plain;
    // Walk the fallback chain (pt-BR -> en); the depth cap guards against a cycle.
    QString code = g_lang;
    for (int depth = 0; depth < 4 && !code.isEmpty(); ++depth) {
        const auto cat = catalogues().constFind(code);
        if (cat == catalogues().constEnd()) break;
        const auto it = cat->strings.constFind(french);
        if (it != cat->strings.constEnd()) return it.value();
        code = cat->fallback;
    }
    return plain;
}

} // namespace I18n
