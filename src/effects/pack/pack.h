#pragma once

#include "../../core/selection.h"
#include "../../menuicons.h"
#include <QColor>
#include <QImage>
#include <QLocale>
#include <QStringList>
#include <QVariantMap>
#include <QVector>
#include <functional>
#include <vector>

// Extended effects: the feature set of the popular Paint.NET plugin packs, written
// from scratch for this app. Every effect describes itself (menu, controls,
// renderer), so adding one means adding a Definition; the menus and the dialog
// (PackDialog) are generated from it.
namespace Pack {

enum class Menu { Adjustments, Effects, Artistic, Blurs, Color, Fill, Object, Photo,
                  Render, Selection, Stylize, Text };

struct Param {
    enum Type { Int, Bool, Choice, Color, Text, Font, File };
    QString key;
    QString label;          // French source string, shown through TR()
    Type type = Int;
    QVariant value;         // default; colours may be "@primary" / "@secondary"
    int min = 0, max = 100;
    int decimals = 0;       // the integer value is shown divided by 10^decimals
    QString suffix;
    QStringList choices;    // French source strings
    bool multiLine = false;
};

// What an effect may use besides the pixels. Plain values: safe on a worker thread.
struct Context {
    Selection selection;
    QImage clipboard;
    QImage file;            // the image named by the effect's File parameter
    QColor primary = Qt::black, secondary = Qt::white;
    QLocale locale;
    bool preview = false;   // true while the dialog is open, false for the final render
};

struct Args {
    QVariantMap values;
    Context context;
    QPoint origin;          // document position of the image's top-left pixel

    int i(const char *key) const { return values.value(QLatin1String(key)).toInt(); }
    double pct(const char *key) const { return i(key) / 100.0; }
    bool b(const char *key) const { return values.value(QLatin1String(key)).toBool(); }
    QString s(const char *key) const { return values.value(QLatin1String(key)).toString(); }
    QColor color(const char *key) const { return values.value(QLatin1String(key)).value<QColor>(); }
};

struct Definition {
    // Receives and may return straight-alpha ARGB32; must keep the image size.
    using Render = std::function<QImage(const QImage &, const Args &)>;
    QString id;
    QString title;          // French source string, without the trailing "..."
    Menu menu;
    MenuIcons::Id icon;
    QVector<Param> params;
    Render render;
    // Effects on the selection's edge handle the selection themselves: they get the
    // whole layer instead of the selected rectangle.
    bool wholeLayer = false;
    bool needsClipboard = false;
};

const std::vector<Definition> &definitions();
const Definition *find(const QString &id);

// Default parameter values, with symbolic colours and default texts resolved.
QVariantMap defaultValues(const Definition &definition, const Context &context);

QImage render(const Definition &definition, const QImage &image, const QVariantMap &values,
              const Context &context, const QPoint &origin = {});

// Definition builders, one per source file.
void addAdjustments(std::vector<Definition> &list);
void addArtistic(std::vector<Definition> &list);
void addObjects(std::vector<Definition> &list);
void addPhoto(std::vector<Definition> &list);
void addRender(std::vector<Definition> &list);

} // namespace Pack
