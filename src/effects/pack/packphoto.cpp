// Extended effects: photo.
#include "packcommon.h"
#include <QPainter>
#include <numeric>

namespace Pack {
namespace {

// The user lays a line along something that should be level (or upright); the
// photo is rotated so that it is.
QImage levelHorizon(const QImage &in, const Args &a) {
    const double w = in.width(), h = in.height();
    // Positions come in tenths of a percent.
    const auto at = [&](const char *x, const char *y) { return QPointF(a.i(x) * w, a.i(y) * h) / 1000; };
    const QPointF p1 = at("x1", "y1"), p2 = at("x2", "y2");
    if (a.context.preview && a.i("view") == 0) {
        QImage out = premultiplied(in);
        QPainter p(&out);
        p.setRenderHint(QPainter::Antialiasing);
        const double t = std::max(1.0, std::max(w, h) / 500);
        for (const QPen &pen : {QPen(Qt::black, 3 * t), QPen(Qt::yellow, 1.4 * t)}) {
            p.setPen(pen);
            p.drawLine(p1, p2);
            p.drawEllipse(p1, 5 * t, 5 * t);
            p.drawEllipse(p2, 5 * t, 5 * t);
        }
        return out;
    }
    const QPointF d = p2 - p1;
    double angle = 0;
    if (!d.isNull()) {
        // Angle to the nearest horizontal / vertical, within a quarter turn.
        angle = std::atan2(d.y(), d.x()) * 180 / M_PI - (a.i("reference") == 1 ? 90 : 0);
        while (angle > 90) angle -= 180;
        while (angle <= -90) angle += 180;
    }
    const double turn = a.i("adjust") / 10.0 - angle;
    if (turn == 0) return in;
    double scale = 1;
    if (a.b("fill")) {   // enlarge until no corner is empty
        const double t = std::abs(turn) * M_PI / 180, c = std::abs(std::cos(t)), s = std::abs(std::sin(t));
        scale = std::max(c + s * h / w, c + s * w / h);
    }
    return placeImage(in, in.size(), Fit::Center, scale, turn);
}

QImage memeMaker(const QImage &in, const Args &a) {
    QImage out = premultiplied(in);
    QPainter p(&out);
    p.setRenderHint(QPainter::Antialiasing);
    const double w = in.width(), h = in.height(), margin = std::min(w, h) * 0.03;
    const auto draw = [&](QString text, bool bottom) {
        if (text.trimmed().isEmpty()) return;
        if (a.b("uppercase")) text = a.context.locale.toUpper(text);
        double px = std::max(4.0, h * a.i("size") / 100.0), height = 0;
        QPainterPath path;
        for (;; px *= 0.9) {   // shrink until it fits its half of the picture
            path = textPath(text, pixelFont(a.s("font"), px, a.b("bold")), w - 2 * margin, &height);
            if (px <= 5 || (height <= h / 2 - margin && path.boundingRect().width() <= w - 2 * margin)) break;
        }
        path.translate(w / 2, bottom ? h - margin - height : margin);
        if (const double stroke = px * a.i("outline") / 100.0; stroke > 0)
            p.strokePath(path, QPen(a.color("outlineColor"), stroke * 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.fillPath(path, a.color("color"));
    };
    draw(a.s("top"), false);
    draw(a.s("bottom"), true);
    return out;
}

// Replaces specks that stand out from the median of their surroundings.
QImage removeDust(const QImage &in, const Args &a) {
    const int radius = a.i("radius"), threshold = a.i("threshold"), kind = a.i("kind");
    const int w = in.width(), h = in.height();
    QImage out = in.copy();
    uchar *bits = out.bits();
    const auto stride = out.bytesPerLine();
    forRows(h, [&](int y) {
        int hist[4][256] = {}, total = 0;
        const int y0 = std::max(0, y - radius), y1 = std::min(h - 1, y + radius);
        const auto column = [&](int x, int sign) {
            if (x < 0 || x >= w) return;
            for (int yy = y0; yy <= y1; ++yy) {
                const QRgb c = row(in, yy)[x];
                if (!qAlpha(c)) continue;
                hist[0][qRed(c)] += sign;
                hist[1][qGreen(c)] += sign;
                hist[2][qBlue(c)] += sign;
                hist[3][qGray(c)] += sign;
                total += sign;
            }
        };
        const auto median = [&](const int *bins) {
            int seen = 0, v = 0;
            while (v < 255 && (seen += bins[v]) * 2 < total) ++v;
            return v;
        };
        for (int x = -radius; x < radius; ++x) column(x, 1);
        const QRgb *s = row(in, y);
        QRgb *d = reinterpret_cast<QRgb *>(bits + y * stride);
        for (int x = 0; x < w; ++x) {
            column(x + radius, 1);
            if (total && qAlpha(s[x])) {
                const int diff = qGray(s[x]) - median(hist[3]);
                if ((kind != 1 && diff > threshold) || (kind != 2 && -diff > threshold))
                    d[x] = qRgba(median(hist[0]), median(hist[1]), median(hist[2]), qAlpha(s[x]));
            }
            column(x - radius, -1);
        }
    });
    return out;
}

QImage vignettePlus(const QImage &in, const Args &a) {
    const float w = in.width(), h = in.height();
    const float cx = a.pct("centerX") * w, cy = a.pct("centerY") * h, side = std::min(w, h) / 2;
    const float round = a.pct("roundness"), strength = a.pct("strength"), soft = std::max(0.01, a.pct("softness"));
    const float rx = mix(w / 2, side, round), ry = mix(h / 2, side, round), radius = std::max(0.01, a.pct("radius"));
    const Px color = toPx(a.color("color"));
    const bool clear = a.b("transparent");
    return mapPixels(in, [&](Px p, int x, int y) {
        const float d = std::hypot((x + 0.5f - cx) / rx, (y + 0.5f - cy) / ry);
        const float k = strength * smooth(radius, radius + soft, d);
        if (clear) { p.a *= 1 - k; return p; }
        return mixRgb(p, color, k);
    });
}

QImage sharpenClassic(const QImage &in, const Args &a) {
    const float threshold = a.i("threshold") / 255.f;
    return addDetail(in, a.i("radius"), a.pct("amount"),
                     [=](float, float d) { return std::abs(d) >= threshold ? 1.f : 0.f; });
}

// Foliage and rock get fine and medium detail; even areas such as skies stay clean.
QImage sharpenLandscape(const QImage &in, const Args &a) {
    const float keep = a.pct("protect") * 0.08f;
    const auto textured = [keep](float, float d) { return keep <= 0 ? 1.f : smooth(keep * 0.25f, keep, std::abs(d)); };
    QImage out = addDetail(in, 2, a.pct("detail") * 1.5f, textured);
    out = addDetail(out, 24, a.pct("structure") * 0.8f, textured);
    const float vivid = a.pct("color");
    if (vivid == 0) return out;
    return mapPixels(out, [&](Px p, int, int) {
        const Hsl c = toHsl(p);
        const auto near = [&](float hue, float width) { return 1 - smooth(width * 0.5f, width, std::abs(c.h - hue)); };
        const float k = 1 + vivid * std::max(near(105, 70), near(215, 55));   // greens and blues
        const float l = luma(p);
        return Px{l + (p.r - l) * k, l + (p.g - l) * k, l + (p.b - l) * k, p.a};
    });
}

// Seam carving: removes the paths of pixels that differ least from their neighbours.
QImage carveWidth(const QImage &in, int target) {
    const int stride = in.width(), h = in.height();
    int w = stride;
    std::vector<QRgb> px(size_t(stride) * h);
    for (int y = 0; y < h; ++y) std::copy_n(row(in, y), w, &px[size_t(y) * stride]);
    std::vector<int> cost(px.size());
    std::vector<uchar> used(px.size());
    // Several seams per pass keep large pictures affordable.
    const int perPass = std::max(1, (w - target + 63) / 64);
    std::vector<int> order, seam(h);
    while (w > target) {
        const int want = std::min(perPass, w - target);
        forRows(h, [&](int y) {
            const QRgb *s = &px[size_t(y) * stride];
            const QRgb *up = &px[size_t(std::max(0, y - 1)) * stride], *down = &px[size_t(std::min(h - 1, y + 1)) * stride];
            const auto diff = [](QRgb p, QRgb q) {
                return std::abs(qRed(p) - qRed(q)) + std::abs(qGreen(p) - qGreen(q)) +
                       std::abs(qBlue(p) - qBlue(q)) + 3 * std::abs(qAlpha(p) - qAlpha(q));
            };
            for (int x = 0; x < w; ++x)
                cost[size_t(y) * stride + x] = diff(s[std::max(0, x - 1)], s[std::min(w - 1, x + 1)]) + diff(up[x], down[x]);
        });
        for (int y = 1; y < h; ++y) {
            const int *above = &cost[size_t(y - 1) * stride];
            int *c = &cost[size_t(y) * stride];
            for (int x = 0; x < w; ++x) {
                int best = above[x];
                if (x > 0) best = std::min(best, above[x - 1]);
                if (x < w - 1) best = std::min(best, above[x + 1]);
                c[x] += best;
            }
        }
        std::fill(used.begin(), used.end(), 0);
        order.resize(w);
        std::iota(order.begin(), order.end(), 0);
        const int *last = &cost[size_t(h - 1) * stride];
        std::sort(order.begin(), order.end(), [last](int i, int j) { return last[i] < last[j]; });
        int seams = 0;
        for (int start : order) {
            if (seams == want) break;
            int x = start, y = h - 1;
            seam[y] = x;
            for (; y > 0; --y) {
                int next = -1;
                for (int i : {x, x - 1, x + 1}) {
                    if (i < 0 || i >= w || used[size_t(y - 1) * stride + i]) continue;
                    if (next < 0 || cost[size_t(y - 1) * stride + i] < cost[size_t(y - 1) * stride + next]) next = i;
                }
                if (next < 0) break;   // walled in by earlier seams
                seam[y - 1] = x = next;
            }
            if (y > 0) continue;
            for (int i = 0; i < h; ++i) used[size_t(i) * stride + seam[i]] = 1;
            ++seams;
        }
        forRows(h, [&](int y) {
            QRgb *s = &px[size_t(y) * stride];
            const uchar *u = &used[size_t(y) * stride];
            for (int x = 0, to = 0; x < w; ++x)
                if (!u[x]) s[to++] = s[x];
        });
        w -= seams;
    }
    QImage out(w, h, QImage::Format_ARGB32);
    for (int y = 0; y < h; ++y)
        std::copy_n(&px[size_t(y) * stride], w, reinterpret_cast<QRgb *>(out.scanLine(y)));
    return out;
}

QImage transposedImage(const QImage &in) {
    QImage out(in.height(), in.width(), QImage::Format_ARGB32);
    for (int y = 0; y < out.height(); ++y) {
        QRgb *d = reinterpret_cast<QRgb *>(out.scanLine(y));
        for (int x = 0; x < out.width(); ++x) d[x] = row(in, x)[y];
    }
    return out;
}

QImage seamCarving(const QImage &in, const Args &a) {
    const int w = std::max(1, qRound(in.width() * a.pct("width")));
    const int h = std::max(1, qRound(in.height() * a.pct("height")));
    QImage out = in;
    if (w < in.width()) out = carveWidth(out, w);
    if (h < in.height()) out = transposedImage(carveWidth(transposedImage(out), h));
    if (out.size() == in.size()) return in;
    if (a.i("result") == 1) return placeImage(out, in.size(), Fit::Stretch);
    QImage canvas(in.size(), QImage::Format_ARGB32);
    canvas.fill(Qt::transparent);
    const QPoint at = a.i("result") == 2 ? QPoint((in.width() - w) / 2, (in.height() - h) / 2) : QPoint();
    QPainter p(&canvas);
    p.setCompositionMode(QPainter::CompositionMode_Source);
    p.drawImage(at, out);
    return canvas;
}

} // namespace

void addPhoto(std::vector<Definition> &list) {
    using Id = MenuIcons::Id;
    list.push_back({"levelHorizon", "Redresser l'horizon / la verticale", Menu::Photo, Id::LevelHorizon,
        {choiceP("view", "Aperçu", {"Ligne de repère", "Résultat"}),
         choiceP("reference", "La ligne suit", {"L'horizon", "Une verticale (fil à plomb)"}),
         intP("x1", "Début X", 0, 1000, 100, " %", 1), intP("y1", "Début Y", 0, 1000, 500, " %", 1),
         intP("x2", "Fin X", 0, 1000, 900, " %", 1), intP("y2", "Fin Y", 0, 1000, 500, " %", 1),
         intP("adjust", "Ajustement fin", -450, 450, 0, "°", 1),
         boolP("fill", "Agrandir pour remplir les coins", true)},
        levelHorizon});
    list.push_back({"memeMaker", "Créateur de mèmes", Menu::Photo, Id::MemeMaker,
        {textP("top", "Texte du haut", "TEXTE DU HAUT", true), textP("bottom", "Texte du bas", "TEXTE DU BAS", true),
         fontP("font", "Police", "Impact"), boolP("bold", "Gras", true),
         intP("size", "Taille du texte", 2, 40, 13, " %"), boolP("uppercase", "Majuscules", true),
         colorP("color", "Couleur du texte", QColor(Qt::white)),
         colorP("outlineColor", "Couleur du contour", QColor(Qt::black)),
         intP("outline", "Épaisseur du contour", 0, 30, 6, " %")},
        memeMaker});
    list.push_back({"removeDust", "Supprimer la poussière", Menu::Photo, Id::RemoveDust,
        {intP("radius", "Taille des grains", 1, 20, 3, " px"), intP("threshold", "Seuil", 0, 255, 20),
         choiceP("kind", "Supprimer|poussière", {"Points clairs et foncés", "Points foncés", "Points clairs"})},
        removeDust});
    list.push_back({"vignettePlus", "Vignette+", Menu::Photo, Id::VignettePlus,
        {intP("centerX", "Centre X", 0, 100, 50, " %"), intP("centerY", "Centre Y", 0, 100, 50, " %"),
         intP("radius", "Rayon", 0, 200, 70, " %"), intP("softness", "Douceur", 0, 200, 80, " %"),
         intP("roundness", "Rondeur", 0, 100, 0, " %"), intP("strength", "Intensité", 0, 100, 80, " %"),
         colorP("color", "Couleur", QColor(Qt::black)), boolP("transparent", "Bords transparents", false)},
        vignettePlus});
    list.push_back({"sharpenClassic", "Netteté classique", Menu::Photo, Id::SharpenClassic,
        {intP("amount", "Quantité", 0, 500, 100, " %"), intP("radius", "Rayon", 1, 100, 3, " px"),
         intP("threshold", "Seuil", 0, 100, 0)},
        sharpenClassic});
    list.push_back({"sharpenLandscape", "Netteté paysage", Menu::Photo, Id::SharpenLandscape,
        {intP("detail", "Détails fins", 0, 200, 60, " %"), intP("structure", "Structure", 0, 200, 40, " %"),
         intP("protect", "Protéger le ciel", 0, 100, 40, " %"),
         intP("color", "Verts et bleus plus vifs", 0, 100, 20, " %")},
        sharpenLandscape});
    list.push_back({"seamCarving", "Redimensionnement intelligent", Menu::Photo, Id::SeamCarving,
        {intP("width", "Largeur", 10, 100, 80, " %"), intP("height", "Hauteur", 10, 100, 100, " %"),
         choiceP("result", "Résultat", {"En haut à gauche", "Étirer sur toute l'image", "Centrer"})},
        seamCarving});
}

} // namespace Pack
