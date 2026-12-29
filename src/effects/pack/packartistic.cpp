// Extended effects: artistic, blur and stylize.
#include "packcommon.h"

namespace Pack {
namespace {

QImage dream(const QImage &in, const Args &a) {
    const float glow = a.pct("glow"), sat = 1 + a.i("saturation") / 100.f, light = a.pct("brightness") * 0.5f;
    const QImage soft = blurImage(in, a.i("radius"), a.i("radius"));
    return mapPixels(in, [&](Px p, int x, int y) {
        const Px s = toPx(row(soft, y)[x]);
        const auto screen = [](float u, float v) { return 1 - (1 - u) * (1 - v); };
        // Screening brightens; squaring the blurred layer first keeps the midtones.
        Px q{screen(p.r, s.r * s.r), screen(p.g, s.g * s.g), screen(p.b, s.b * s.b), p.a};
        q = mixRgb(p, q, glow);
        const float l = luma(q);
        return Px{l + (q.r - l) * sat + light, l + (q.g - l) * sat + light, l + (q.b - l) * sat + light, p.a};
    });
}

// Each pixel takes the average colour of the most common brightness around it.
QImage paintStrokes(const QImage &in, int radius, int levels) {
    const int w = in.width(), h = in.height();
    QImage out(in.size(), QImage::Format_ARGB32);
    uchar *bits = out.bits();
    const auto stride = out.bytesPerLine();
    std::vector<uchar> level(size_t(w) * h);
    forRows(h, [&](int y) {
        const QRgb *s = row(in, y);
        for (int x = 0; x < w; ++x) level[size_t(y) * w + x] = uchar(qGray(s[x]) * (levels - 1) / 255);
    });
    forRows(h, [&](int y) {
        std::vector<int> count(levels), r(levels), g(levels), b(levels);
        const int y0 = std::max(0, y - radius), y1 = std::min(h - 1, y + radius);
        const auto column = [&](int x, int sign) {
            if (x < 0 || x >= w) return;
            for (int yy = y0; yy <= y1; ++yy) {
                const QRgb c = row(in, yy)[x];
                if (!qAlpha(c)) continue;
                const int l = level[size_t(yy) * w + x];
                count[l] += sign;
                r[l] += sign * qRed(c);
                g[l] += sign * qGreen(c);
                b[l] += sign * qBlue(c);
            }
        };
        for (int x = -radius; x < radius; ++x) column(x, 1);
        QRgb *d = reinterpret_cast<QRgb *>(bits + y * stride);
        const QRgb *s = row(in, y);
        for (int x = 0; x < w; ++x) {
            column(x + radius, 1);
            const int best = int(std::max_element(count.begin(), count.end()) - count.begin());
            const int n = count[best];
            d[x] = n ? qRgba(r[best] / n, g[best] / n, b[best] / n, qAlpha(s[x])) : s[x];
            column(x - radius, -1);
        }
    });
    return out;
}

QImage oilPaintPlus(const QImage &in, const Args &a) {
    QImage out = paintStrokes(in, a.i("brush"), std::clamp(a.i("coarseness"), 3, 255));
    if (const float relief = a.pct("relief"); relief > 0) {
        const Plane l = lumaPlane(out);
        out = mapPixels(out, [&](Px p, int x, int y) {
            const float d = relief * (l.at(x, y) - l.at(std::max(0, x - 1), std::max(0, y - 1)));
            return Px{p.r + d, p.g + d, p.b + d, p.a};
        });
    }
    return out;
}

QImage pastel(const QImage &in, const Args &a) {
    const float soft = a.pct("softness"), grain = a.pct("grain");
    const int seed = a.i("seed");
    const QImage strokes = paintStrokes(in, a.i("stroke"), 24);
    return mapPixels(strokes, [&](Px p, int x, int y) {
        const float l = luma(p), k = 1 - 0.35f * soft;
        const auto chalk = [&](float v) { return mix(l + (v - l) * k, 1, 0.3f * soft); };
        const int dx = x + a.origin.x(), dy = y + a.origin.y();
        const float tooth = 0.6f * hashNoise(dx, dy, seed) + 0.4f * valueNoise(dx / 3.f, dy / 3.f, seed + 7);
        // Paper shows through where the tooth is low.
        const float paper = grain * 0.6f * smooth(0.45f, 0.95f, 1 - tooth);
        return Px{mix(chalk(p.r), 1, paper), mix(chalk(p.g), 1, paper), mix(chalk(p.b), 0.97f, paper), p.a};
    });
}

QImage gaussianBlurPlus(const QImage &in, const Args &a) {
    const int rx = a.i("radiusX"), ry = a.b("linked") ? rx : a.i("radiusY"), channels = a.i("channels");
    if (channels == 2) {
        Plane alpha = alphaPlane(in);
        blur(alpha, rx, ry, a.i("edges") == 0);
        return mapPixels(in, [&](Px p, int x, int y) { return withAlpha(p, alpha.at(x, y)); });
    }
    const QImage soft = blurImage(in, rx, ry, a.i("edges") == 0);
    if (channels == 0) return soft;
    return mapPixels(in, [&](Px p, int x, int y) { return withAlpha(toPx(row(soft, y)[x]), p.a); });
}

QImage edgeDetectClassic(const QImage &in, const Args &a) {
    // Horizontal kernels; the vertical ones are their transposes.
    static const float kernels[3][9] = {{-1, 0, 1, -2, 0, 2, -1, 0, 1},
                                        {-1, 0, 1, -1, 0, 1, -1, 0, 1},
                                        {-1, -1, -1, -1, 8, -1, -1, -1, -1}};
    const int method = std::clamp(a.i("method"), 0, 2);
    const float *k = kernels[method], strength = a.pct("strength");
    const bool gray = a.b("gray"), invert = a.b("invert");
    const int w = in.width(), h = in.height();
    return mapPixels(in, [&](Px p, int x, int y) {
        Px gx, gy;
        for (int j = 0; j < 3; ++j) {
            const QRgb *s = row(in, std::clamp(y + j - 1, 0, h - 1));
            for (int i = 0; i < 3; ++i) {
                const Px q = toPx(s[std::clamp(x + i - 1, 0, w - 1)]);
                const float u = k[j * 3 + i], v = k[i * 3 + j];
                gx.r += q.r * u; gx.g += q.g * u; gx.b += q.b * u;
                gy.r += q.r * v; gy.g += q.g * v; gy.b += q.b * v;
            }
        }
        const auto length = [&](float u, float v) {
            const float e = clamp01(strength * (method == 2 ? std::abs(u) : std::hypot(u, v)));
            return invert ? 1 - e : e;
        };
        if (gray) {
            const float e = length(luma(gx), luma(gy));
            return Px{e, e, e, p.a};
        }
        return Px{length(gx.r, gy.r), length(gx.g, gy.g), length(gx.b, gy.b), p.a};
    });
}

QImage floydSteinberg(const QImage &in, const Args &a) {
    const int mode = a.i("palette"), levels = std::max(2, a.i("levels"));
    const float strength = a.pct("strength");
    const bool serpentine = a.b("serpentine");
    std::vector<Px> palette;
    if (mode == 0) palette = {{0, 0, 0, 1}, {1, 1, 1, 1}};
    if (mode == 3) palette = {toPx(a.color("color1")), toPx(a.color("color2"))};
    if (mode == 4)   // the 16 VGA colours
        for (QRgb c : {0x000000u, 0x800000u, 0x008000u, 0x808000u, 0x000080u, 0x800080u, 0x008080u, 0xc0c0c0u,
                       0x808080u, 0xff0000u, 0x00ff00u, 0xffff00u, 0x0000ffu, 0xff00ffu, 0x00ffffu, 0xffffffu})
            palette.push_back(toPx(c | 0xff000000u));
    const auto nearest = [&](const Px &p) {
        if (palette.empty()) {
            const auto q = [&](float v) { return std::round(clamp01(v) * (levels - 1)) / (levels - 1); };
            return Px{q(p.r), q(p.g), q(p.b), p.a};
        }
        const Px *best = &palette[0];
        float bestDistance = 1e9f;
        for (const Px &c : palette) {
            const float dr = p.r - c.r, dg = p.g - c.g, db = p.b - c.b;
            const float d = 0.3f * dr * dr + 0.59f * dg * dg + 0.11f * db * db;
            if (d < bestDistance) { bestDistance = d; best = &c; }
        }
        return *best;
    };
    const int w = in.width(), h = in.height();
    QImage out(in.size(), QImage::Format_ARGB32);
    std::vector<Px> now(w + 2), next(w + 2);   // carried error, one pixel of margin
    for (int y = 0; y < h; ++y) {
        const QRgb *s = row(in, y);
        QRgb *d = reinterpret_cast<QRgb *>(out.scanLine(y));
        const bool back = serpentine && (y & 1);
        const int dir = back ? -1 : 1;
        for (int n = 0; n < w; ++n) {
            const int x = back ? w - 1 - n : n, i = x + 1;
            Px p = toPx(s[x]);
            if (p.a <= 0) { d[x] = s[x]; continue; }
            if (mode == 1) p.r = p.g = p.b = luma(p);
            p.r += now[i].r; p.g += now[i].g; p.b += now[i].b;
            const Px q = nearest(p);
            d[x] = toRgb(withAlpha(q, p.a));
            const auto spread = [&](Px &t, float k) {
                k *= strength;
                t.r += (p.r - q.r) * k; t.g += (p.g - q.g) * k; t.b += (p.b - q.b) * k;
            };
            spread(now[i + dir], 7 / 16.f);
            spread(next[i - dir], 3 / 16.f);
            spread(next[i], 5 / 16.f);
            spread(next[i + dir], 1 / 16.f);
        }
        now.swap(next);
        std::fill(next.begin(), next.end(), Px{});
    }
    return out;
}

} // namespace

void addArtistic(std::vector<Definition> &list) {
    using Id = MenuIcons::Id;
    list.push_back({"dream", "Rêve", Menu::Artistic, Id::Dream,
        {intP("radius", "Rayon", 1, 100, 20, " px"), intP("glow", "Lueur", 0, 100, 70, " %"),
         intP("saturation", "Saturation", -100, 100, 15), intP("brightness", "Luminosité", -100, 100, 0)},
        dream});
    list.push_back({"oilPaintPlus", "Peinture à l'huile+", Menu::Artistic, Id::OilPaintPlus,
        {intP("brush", "Taille du pinceau", 1, 20, 4, " px"), intP("coarseness", "Nombre de tons", 3, 255, 40),
         intP("relief", "Relief de la peinture", 0, 200, 0, " %")},
        oilPaintPlus});
    list.push_back({"pastel", "Pastel", Menu::Artistic, Id::Pastel,
        {intP("stroke", "Taille du trait", 1, 20, 4, " px"), intP("softness", "Douceur", 0, 100, 50, " %"),
         intP("grain", "Grain du papier", 0, 100, 50, " %"), intP("seed", "Variation", 0, 999, 0)},
        pastel});
    list.push_back({"gaussianBlurPlus", "Flou gaussien+", Menu::Blurs, Id::GaussianBlurPlus,
        {intP("radiusX", "Rayon horizontal", 0, 300, 10, " px"), intP("radiusY", "Rayon vertical", 0, 300, 10, " px"),
         boolP("linked", "Même rayon dans les deux sens", true),
         choiceP("channels", "Appliquer à", {"Couleur et transparence", "Couleur seulement", "Transparence seulement"}),
         choiceP("edges", "Bords de l'image", {"Prolonger", "Transparents"})},
        gaussianBlurPlus});
    list.push_back({"edgeDetectClassic", "Détection de contours classique", Menu::Stylize, Id::EdgeDetectClassic,
        {choiceP("method", "Méthode", {"Sobel", "Prewitt", "Laplacien"}),
         intP("strength", "Intensité", 0, 400, 100, " %"), boolP("gray", "Niveaux de gris", false),
         boolP("invert", "Inverser", false)},
        edgeDetectClassic});
    list.push_back({"floydSteinberg", "Tramage Floyd-Steinberg", Menu::Stylize, Id::FloydSteinberg,
        {choiceP("palette", "Palette", {"Noir et blanc", "Niveaux de gris", "Niveaux RVB",
                 "Deux couleurs", "16 couleurs (VGA)"}),
         intP("levels", "Niveaux par canal", 2, 32, 4), colorP("color1", "Couleur 1", "@primary"),
         colorP("color2", "Couleur 2", "@secondary"), intP("strength", "Diffusion", 0, 100, 100, " %"),
         boolP("serpentine", "Balayage alterné", true)},
        floydSteinberg});
}

} // namespace Pack
