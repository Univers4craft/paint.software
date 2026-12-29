// Extended effects: object and selection edges, alpha masks, fills, flips.
#include "packcommon.h"
#include <QPainter>

namespace Pack {
namespace {

// The object effects follow the layer's transparency, the selection effects the
// selection; past that they share the same code.
struct Shape { Plane coverage; bool borderIsEdge; };
Shape objectShape(const QImage &in, const Args &) { return {alphaPlane(in), false}; }
Shape selectionShape(const QImage &in, const Args &a) { return {selectionPlane(in.size(), a), true}; }

QPointF lightVector(double degrees) {   // counter-clockwise from the right; y points down
    const double t = degrees * M_PI / 180;
    return {std::cos(t), -std::sin(t)};
}

QImage bevel(const QImage &in, const Args &a, const Shape &shape) {
    const float depth = a.i("depth"), strength = a.pct("strength") * (a.b("invert") ? -1 : 1);
    const int profile = a.i("profile");
    const Px light = toPx(a.color("highlight")), dark = toPx(a.color("shadow"));
    const QPointF l = lightVector(a.i("angle"));
    Plane height = signedDistance(shape.coverage, shape.borderIsEdge);
    for (float &d : height.v) {
        float t = clamp01(d / depth);
        if (profile == 0) t = std::sqrt(1 - (1 - t) * (1 - t));
        if (profile == 1) t = smooth(t);
        d = t * depth;
    }
    blur(height, a.i("softness"), a.i("softness"), !shape.borderIsEdge);
    return mapPixels(in, [&](Px p, int x, int y) {
        const float c = shape.coverage.at(x, y);
        if (c <= 0) return p;
        const auto at = [&](int i, int j) {
            if (shape.borderIsEdge) return height.get(i, j);
            return height.at(std::clamp(i, 0, height.w - 1), std::clamp(j, 0, height.h - 1));
        };
        const float gx = (at(x + 1, y) - at(x - 1, y)) / 2, gy = (at(x, y + 1) - at(x, y - 1)) / 2;
        const float shade = strength * -(gx * float(l.x()) + gy * float(l.y())) / std::sqrt(1 + gx * gx + gy * gy);
        const float cover = shape.borderIsEdge ? c : 1.f;   // an object keeps its own alpha
        return mixRgb(p, shade > 0 ? light : dark, clamp01(std::abs(shade)) * cover);
    });
}
QImage bevelObject(const QImage &in, const Args &a) { return bevel(in, a, objectShape(in, a)); }
QImage bevelSelection(const QImage &in, const Args &a) { return bevel(in, a, selectionShape(in, a)); }

QImage featherEdge(const QImage &in, const Args &a, const Shape &shape, bool selection) {
    const float radius = a.i("radius");
    const int curve = a.i("curve");
    if (radius <= 0) return in;
    const Plane d = signedDistance(shape.coverage, shape.borderIsEdge);
    return mapPixels(in, [&](Px p, int x, int y) {
        const float c = shape.coverage.at(x, y);
        if (c <= 0) return p;
        float k = clamp01((d.at(x, y) + 0.5f) / (radius + 1));
        if (curve == 0) k = smooth(k);
        p.a *= selection ? mix(1, k, c) : k;
        return p;
    });
}
QImage featherObject(const QImage &in, const Args &a) { return featherEdge(in, a, objectShape(in, a), false); }
QImage featherSelection(const QImage &in, const Args &a) { return featherEdge(in, a, selectionShape(in, a), true); }

QImage innerShadow(const QImage &in, const Args &a, const Shape &shape, bool selection) {
    const int ox = a.i("offsetX"), oy = a.i("offsetY"), w = in.width(), h = in.height();
    const float opacity = a.pct("opacity");
    const Px color = toPx(a.color("color"));
    Plane lit(w, h);
    forRows(h, [&](int y) {
        for (int x = 0; x < w; ++x) {
            const int sx = x - ox, sy = y - oy;
            lit.at(x, y) = shape.borderIsEdge ? shape.coverage.get(sx, sy)
                : shape.coverage.at(std::clamp(sx, 0, w - 1), std::clamp(sy, 0, h - 1));
        }
    });
    blur(lit, a.i("radius"), a.i("radius"), !shape.borderIsEdge);
    return mapPixels(in, [&](Px p, int x, int y) {
        const float cover = selection ? shape.coverage.at(x, y) : 1.f;
        return mixRgb(p, color, (1 - lit.at(x, y)) * opacity * cover);
    });
}
QImage innerShadowObject(const QImage &in, const Args &a) { return innerShadow(in, a, objectShape(in, a), false); }
QImage innerShadowSelection(const QImage &in, const Args &a) { return innerShadow(in, a, selectionShape(in, a), true); }

QImage outline(const QImage &in, const Args &a, const Shape &shape, bool selection) {
    const float width = a.i("width"), softness = std::max(1, a.i("softness") + 1);
    const int position = a.i("position");
    const float outside = position == 0 ? width : position == 1 ? width / 2 : 0;
    const float inside = position == 2 ? width : position == 1 ? width / 2 : 0;
    const bool only = a.b("only");
    const Px color = toPx(a.color("color"));
    const float opacity = a.pct("opacity");
    const Plane distance = signedDistance(shape.coverage, shape.borderIsEdge);
    const auto line = [&](float d, float reach) {
        return reach <= 0 ? 0.f : clamp01((reach + 0.5f - d) / softness);
    };
    return mapPixels(in, [&](Px p, int x, int y) {
        const float d = distance.at(x, y);
        const Px base = only ? Px{} : p;
        if (selection)
            return over(withAlpha(color, opacity * line(std::abs(d), d < 0 ? outside : inside)), base);
        // Outside the object the line goes underneath, so soft edges blend into it.
        const float under = outside <= 0 ? 0 : d < 0 ? line(-d, outside) : clamp01(1.5f - d);
        const float top = d < 0 ? (inside > 0 ? clamp01(0.5f + d) : 0) : line(d, inside);
        if (only) return withAlpha(color, opacity * std::max(d < 0.5f ? under : 0.f, top * p.a));
        return over(mixRgb(p, color, top * opacity), withAlpha(color, under * opacity));
    });
}
QImage outlineObject(const QImage &in, const Args &a) { return outline(in, a, objectShape(in, a), false); }
QImage outlineSelection(const QImage &in, const Args &a) { return outline(in, a, selectionShape(in, a), true); }

QImage blurSelectionEdge(const QImage &in, const Args &a) {
    const float width = a.i("width");
    const int side = a.i("side");
    const Plane d = signedDistance(selectionPlane(in.size(), a), true);
    const QImage soft = blurImage(in, a.i("radius"), a.i("radius"));
    return mapPixels(in, [&](Px p, int x, int y) {
        const float e = d.at(x, y);
        if ((side == 1 && e < 0) || (side == 2 && e > 0)) return p;
        const float k = smooth(1 - std::abs(e) / width);
        const Px s = toPx(row(soft, y)[x]);
        const float alpha = mix(p.a, s.a, k);
        if (alpha <= 0) return Px{};
        const float t = s.a * k / alpha;   // weighted by alpha, like a premultiplied blend
        return withAlpha(mixRgb(p, s, clamp01(t)), alpha);
    });
}

QImage dropShadowPlus(const QImage &in, const Args &a) {
    const int ox = a.i("offsetX"), oy = a.i("offsetY"), spread = a.i("spread");
    const float opacity = a.pct("opacity");
    const Px color = toPx(a.color("color"));
    const bool only = a.b("only");
    Plane s = alphaPlane(in);
    if (spread != 0) {
        const Plane d = signedDistance(s, false);
        for (size_t i = 0; i < s.v.size(); ++i) s.v[i] = clamp01(d.v[i] + spread + 0.5f);
    }
    blur(s, a.i("radius"), a.i("radius"), false);
    return mapPixels(in, [&](Px p, int x, int y) {
        const Px shadow = withAlpha(color, s.get(x - ox, y - oy) * opacity);
        return only ? shadow : over(p, shadow);
    });
}

QImage alphaToGray(const QImage &in, const Args &a) {
    const bool invert = a.b("invert");
    return mapPixels(in, [&](Px p, int, int) {
        const float v = invert ? 1 - p.a : p.a;
        return Px{v, v, v, 1};
    });
}

QImage grayToAlpha(const QImage &in, const Args &a) {
    const bool invert = a.b("invert");
    const int fill = a.i("fill");
    const Px color = toPx(a.color("color"));
    return mapPixels(in, [&](Px p, int, int) {
        const float v = luma(p), alpha = (invert ? 1 - v : v) * p.a;
        return withAlpha(fill == 0 ? color : p, alpha);
    });
}

Fit maskFit(int choice) { return choice == 0 ? Fit::Stretch : choice == 1 ? Fit::Contain : Fit::Center; }

// `value(maskPixel)` gives the new alpha, 0..1.
template <typename F> QImage withMask(const QImage &in, const Args &a, const QImage &source, F value) {
    if (source.isNull()) return in;
    const bool invert = a.b("invert"), multiply = a.i("mode") == 0;
    const QImage mask = placeImage(source, in.size(), maskFit(a.i("fit"))).convertToFormat(QImage::Format_ARGB32);
    return mapPixels(in, [&](Px p, int x, int y) {
        float v = value(toPx(row(mask, y)[x]));
        if (invert) v = 1 - v;
        p.a = multiply ? p.a * v : v;
        return p;
    });
}
QImage applyAlphaMask(const QImage &in, const Args &a) {
    return withMask(in, a, a.i("source") == 0 ? a.context.clipboard : a.context.file,
                    [](const Px &m) { return luma(m) * m.a; });
}
QImage pasteAlpha(const QImage &in, const Args &a) {
    return withMask(in, a, a.context.clipboard, [](const Px &m) { return m.a; });
}

QImage fillWith(const QImage &in, const Args &a, const QImage &picture) {
    if (picture.isNull()) return in;
    const QImage placed = placeImage(picture, in.size(), Fit(std::clamp(a.i("fit"), 0, 4)), a.pct("scale"),
                                     a.i("angle"), QPointF(a.i("offsetX"), a.i("offsetY")));
    static const QPainter::CompositionMode modes[] = {
        QPainter::CompositionMode_SourceOver, QPainter::CompositionMode_DestinationOver,
        QPainter::CompositionMode_SourceAtop, QPainter::CompositionMode_Source};
    QImage out = premultiplied(in);
    QPainter p(&out);
    p.setOpacity(a.pct("opacity"));
    p.setCompositionMode(modes[std::clamp(a.i("mode"), 0, 3)]);
    p.drawImage(0, 0, placed);
    return out;
}
QImage fillFromClipboard(const QImage &in, const Args &a) { return fillWith(in, a, a.context.clipboard); }
QImage fillFromFile(const QImage &in, const Args &a) { return fillWith(in, a, a.context.file); }

QImage flip(const QImage &in, bool horizontal) {
    const int w = in.width(), h = in.height();
    return mapPixels(in, [&](Px, int x, int y) {
        return toPx(horizontal ? row(in, y)[w - 1 - x] : row(in, h - 1 - y)[x]);
    });
}
QImage flipH(const QImage &in, const Args &) { return flip(in, true); }
QImage flipV(const QImage &in, const Args &) { return flip(in, false); }

} // namespace

void addObjects(std::vector<Definition> &list) {
    using Id = MenuIcons::Id;
    const auto add = [&](const char *id, const char *title, Menu menu, Id icon, const QVector<Param> &params,
                         const Definition::Render &render, bool wholeLayer = false, bool clipboard = false) {
        list.push_back({id, title, menu, icon, params, render, wholeLayer, clipboard});
    };

    add("flipHorizontal", "Retourner horizontalement", Menu::Effects, Id::FlipHorizontal, {}, flipH);
    add("flipVertical", "Retourner verticalement", Menu::Effects, Id::FlipVertical, {}, flipV);

    const QVector<Param> fill{
        choiceP("fit", "Disposition", {"Mosaïque", "Étirer", "Ajuster", "Remplir", "Centrer"}),
        intP("scale", "Échelle", 5, 400, 100, " %"), intP("angle", "Angle", -180, 180, 0, "°"),
        intP("offsetX", "Décalage X", -2000, 2000, 0, " px"), intP("offsetY", "Décalage Y", -2000, 2000, 0, " px"),
        intP("opacity", "Opacité", 0, 100, 100, " %"),
        choiceP("mode", "Fusion", {"Par-dessus l'image", "Sous l'image", "Dans l'objet seulement", "Remplacer"})};
    add("fillClipboard", "Depuis le presse-papiers", Menu::Fill, Id::FillClipboard, fill, fillFromClipboard, false, true);
    add("fillFile", "Depuis un fichier", Menu::Fill, Id::FillFile,
        QVector<Param>{fileP("file", "Fichier image")} + fill, fillFromFile);

    const Param fit = choiceP("fit", "Disposition", {"Étirer", "Ajuster", "Centrer"});
    const Param mode = choiceP("mode", "Mode", {"Multiplier la transparence", "Remplacer la transparence"});
    const Param invert = boolP("invert", "Inverser", false);
    add("applyAlphaMask", "Appliquer un masque alpha", Menu::Object, Id::ApplyAlphaMask,
        {choiceP("source", "Masque", {"Presse-papiers", "Fichier"}), fileP("file", "Fichier image"), fit, mode, invert},
        applyAlphaMask);
    add("pasteAlpha", "Coller l'alpha", Menu::Object, Id::PasteAlpha, {fit, mode, invert}, pasteAlpha, false, true);
    add("alphaToGray", "Alpha vers gris", Menu::Object, Id::AlphaToGray, {invert}, alphaToGray);
    add("grayToAlpha", "Gris vers alpha", Menu::Object, Id::GrayToAlpha,
        {invert, choiceP("fill", "Couleur des pixels", {"Couleur unie", "Couleurs d'origine"}),
         colorP("color", "Couleur", QColor(Qt::black))}, grayToAlpha);

    const QVector<Param> bevelParams{
        intP("depth", "Largeur du biseau", 1, 100, 10, " px"), intP("softness", "Douceur", 0, 50, 4, " px"),
        intP("strength", "Intensité", 0, 200, 80, " %"), intP("angle", "Angle de la lumière", 0, 360, 135, "°"),
        choiceP("profile", "Profil", {"Arrondi", "Doux", "Droit"}),
        colorP("highlight", "Couleur de lumière", QColor(Qt::white)),
        colorP("shadow", "Couleur d'ombre", QColor(Qt::black)), boolP("invert", "En creux", false)};
    const QVector<Param> featherParams{intP("radius", "Largeur", 0, 200, 10, " px"),
        choiceP("curve", "Transition", {"Douce", "Linéaire"})};
    const QVector<Param> innerParams{
        intP("offsetX", "Décalage X", -100, 100, 5, " px"), intP("offsetY", "Décalage Y", -100, 100, 5, " px"),
        intP("radius", "Rayon", 0, 100, 10, " px"), intP("opacity", "Opacité", 0, 100, 70, " %"),
        colorP("color", "Couleur", QColor(Qt::black))};
    const auto outlineParams = [](int position) {
        return QVector<Param>{
            intP("width", "Épaisseur", 1, 100, 4, " px"), intP("softness", "Douceur", 0, 50, 0, " px"),
            choiceP("position", "Position", {"Extérieur", "Centré", "Intérieur"}, position),
            colorP("color", "Couleur", "@primary"), intP("opacity", "Opacité", 0, 100, 100, " %"),
            boolP("only", "Contour seulement", false)};
    };

    add("bevelObject", "Biseauter l'objet", Menu::Object, Id::BevelObject, bevelParams, bevelObject);
    add("featherObject", "Adoucir les bords de l'objet", Menu::Object, Id::FeatherObject, featherParams, featherObject);
    add("innerShadowObject", "Ombre intérieure", Menu::Object, Id::InnerShadowObject, innerParams, innerShadowObject);
    add("outlineObject", "Contour de l'objet", Menu::Object, Id::OutlineObject, outlineParams(0), outlineObject);
    add("dropShadowPlus", "Ombre portée+", Menu::Object, Id::DropShadowPlus,
        {intP("offsetX", "Décalage X", -200, 200, 6, " px"), intP("offsetY", "Décalage Y", -200, 200, 6, " px"),
         intP("radius", "Rayon", 0, 200, 10, " px"), intP("spread", "Expansion", -50, 50, 0, " px"),
         intP("opacity", "Opacité", 0, 100, 70, " %"), colorP("color", "Couleur", QColor(Qt::black)),
         boolP("only", "Ombre seulement", false)}, dropShadowPlus);

    add("bevelSelection", "Biseauter la sélection", Menu::Selection, Id::BevelSelection, bevelParams, bevelSelection, true);
    add("blurSelectionEdge", "Flouter le bord de la sélection", Menu::Selection, Id::BlurSelectionEdge,
        {intP("radius", "Rayon du flou", 1, 100, 8, " px"), intP("width", "Largeur du bord", 1, 200, 12, " px"),
         choiceP("side", "Côté", {"Des deux côtés", "Intérieur", "Extérieur"})}, blurSelectionEdge, true);
    add("featherSelection", "Adoucir les bords de la sélection", Menu::Selection, Id::FeatherSelectionEdge,
        featherParams, featherSelection, true);
    add("innerShadowSelection", "Ombre intérieure", Menu::Selection, Id::InnerShadowSelection, innerParams,
        innerShadowSelection, true);
    add("outlineSelection", "Contour de la sélection", Menu::Selection, Id::OutlineSelection, outlineParams(2),
        outlineSelection, true);
}

} // namespace Pack
