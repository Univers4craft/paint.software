#include "packcommon.h"
#include "../../i18n.h"
#include <QFontDatabase>
#include <QFontMetricsF>
#include <QPainter>
#include <QtMath>

namespace Pack {

// ---- Registry ----

const std::vector<Definition> &definitions() {
    static const std::vector<Definition> all = [] {
        std::vector<Definition> list;
        addAdjustments(list);
        addArtistic(list);
        addObjects(list);
        addPhoto(list);
        addRender(list);
        return list;
    }();
    return all;
}

const Definition *find(const QString &id) {
    for (const Definition &d : definitions())
        if (d.id == id) return &d;
    return nullptr;
}

QVariantMap defaultValues(const Definition &definition, const Context &context) {
    QVariantMap values;
    for (const Param &p : definition.params) {
        QVariant v = p.value;
        if (p.type == Param::Color && v.typeId() == QMetaType::QString)
            v = v.toString() == QLatin1String("@primary") ? context.primary : context.secondary;
        else if (p.type == Param::Text)
            v = TR(v.toString());
        else if (p.type == Param::Font && !QFontDatabase::hasFamily(v.toString()))
            // The system's own substitute can be anything, even an icon font.
            v = QFontDatabase::systemFont(QFontDatabase::GeneralFont).family();
        values.insert(p.key, v);
    }
    return values;
}

QImage render(const Definition &definition, const QImage &image, const QVariantMap &values,
              const Context &context, const QPoint &origin) {
    if (image.isNull()) return image;
    return definition.render(image.convertToFormat(QImage::Format_ARGB32), Args{values, context, origin});
}

// ---- Parameters ----

static Param makeParam(Param::Type type, const char *key, const char *label, const QVariant &value) {
    Param p;
    p.type = type;
    p.key = QString::fromLatin1(key);
    p.label = QString::fromUtf8(label);
    p.value = value;
    return p;
}
Param intP(const char *key, const char *label, int min, int max, int value, const char *suffix, int decimals) {
    Param p = makeParam(Param::Int, key, label, value);
    p.min = min;
    p.max = max;
    p.suffix = QString::fromUtf8(suffix);
    p.decimals = decimals;
    return p;
}
Param boolP(const char *key, const char *label, bool value) { return makeParam(Param::Bool, key, label, value); }
Param choiceP(const char *key, const char *label, const QStringList &choices, int value) {
    Param p = makeParam(Param::Choice, key, label, value);
    p.choices = choices;
    return p;
}
Param colorP(const char *key, const char *label, const QVariant &value) {
    return makeParam(Param::Color, key, label, value);
}
Param textP(const char *key, const char *label, const char *value, bool multiLine) {
    Param p = makeParam(Param::Text, key, label, QString::fromUtf8(value));
    p.multiLine = multiLine;
    return p;
}
Param fontP(const char *key, const char *label, const char *family) {
    return makeParam(Param::Font, key, label, QString::fromLatin1(family));
}
Param fileP(const char *key, const char *label) { return makeParam(Param::File, key, label, QString()); }

// ---- Pixels ----

Px over(const Px &t, const Px &b) {
    const float k = b.a * (1 - t.a), a = t.a + k;
    if (a <= 0) return {};
    return {(t.r * t.a + b.r * k) / a, (t.g * t.a + b.g * k) / a, (t.b * t.a + b.b * k) / a, a};
}

Hsl toHsl(const Px &p) {
    const float hi = std::max({p.r, p.g, p.b}), lo = std::min({p.r, p.g, p.b});
    const float l = (hi + lo) / 2, d = hi - lo;
    if (d < 1e-6f) return {0, 0, l};
    const float s = d / (1 - std::abs(2 * l - 1));
    float h;
    if (hi == p.r) h = (p.g - p.b) / d;
    else if (hi == p.g) h = 2 + (p.b - p.r) / d;
    else h = 4 + (p.r - p.g) / d;
    return {h < 0 ? h * 60 + 360 : h * 60, std::min(s, 1.f), l};
}

Px fromHsl(const Hsl &c, float alpha) {
    const float s = clamp01(c.s), l = clamp01(c.l);
    float h = std::fmod(c.h, 360.f);
    if (h < 0) h += 360;
    const float a = s * std::min(l, 1 - l);
    const auto f = [&](float n) {
        const float k = std::fmod(n + h / 30, 12.f);
        return l - a * std::max(-1.f, std::min({k - 3, 9 - k, 1.f}));
    };
    return {f(0), f(8), f(4), alpha};
}

// ---- Planes ----

template <typename F> static Plane planeFrom(const QImage &im, F fn) {
    Plane p(im.width(), im.height());
    forRows(p.h, [&](int y) {
        const QRgb *s = row(im, y);
        for (int x = 0; x < p.w; ++x) p.at(x, y) = fn(s[x]);
    });
    return p;
}
Plane alphaPlane(const QImage &im) { return planeFrom(im, [](QRgb c) { return qAlpha(c) / 255.f; }); }
Plane lumaPlane(const QImage &im) { return planeFrom(im, [](QRgb c) { return luma(toPx(c)); }); }

Plane selectionPlane(const QSize &size, const Args &args) {
    Plane p(size.width(), size.height(), 1);
    if (!args.context.selection.hasSelection()) return p;
    const QImage mask = args.context.selection.maskForImage(size, args.origin);
    forRows(p.h, [&](int y) {
        const uchar *s = mask.constScanLine(y);
        for (int x = 0; x < p.w; ++x) p.at(x, y) = s[x] / 255.f;
    });
    return p;
}

static Plane transposed(const Plane &p) {
    Plane t(p.h, p.w);
    forRows(t.h, [&](int y) {
        for (int x = 0; x < t.w; ++x) t.at(x, y) = p.at(y, x);
    });
    return t;
}

static void boxBlurLine(const std::vector<float> &in, std::vector<float> &out, int n, int r, bool clampEdge) {
    const auto get = [&](int i) {
        if (i < 0) return clampEdge ? in[0] : 0.f;
        if (i >= n) return clampEdge ? in[n - 1] : 0.f;
        return in[i];
    };
    double sum = 0;
    for (int i = -r; i <= r; ++i) sum += get(i);
    const double inv = 1.0 / (2 * r + 1);
    for (int i = 0; i < n; ++i) {
        out[i] = float(sum * inv);
        sum += get(i + r + 1) - get(i - r);
    }
}

static void blurRows(Plane &p, double sigma, bool clampEdge) {
    if (sigma <= 0.01 || !p.w) return;
    if (sigma <= 5) {   // exact kernel
        const int r = std::max(1, int(std::ceil(sigma * 3)));
        std::vector<float> k(2 * r + 1);
        float total = 0;
        for (int i = -r; i <= r; ++i) total += k[i + r] = float(std::exp(-i * i / (2 * sigma * sigma)));
        for (float &f : k) f /= total;
        forRows(p.h, [&](int y) {
            float *line = &p.at(0, y);
            std::vector<float> in(p.w + 2 * r);
            for (int i = 0; i < int(in.size()); ++i) {
                const int x = i - r;
                in[i] = x >= 0 && x < p.w ? line[x] : clampEdge ? line[std::clamp(x, 0, p.w - 1)] : 0.f;
            }
            for (int x = 0; x < p.w; ++x) {
                float sum = 0;
                for (int i = 0; i <= 2 * r; ++i) sum += in[x + i] * k[i];
                line[x] = sum;
            }
        });
        return;
    }
    // Three box blurs approximate a wide Gaussian at constant cost.
    const int r = std::max(1, qRound((std::sqrt(4 * sigma * sigma + 1) - 1) / 2));
    forRows(p.h, [&](int y) {
        float *line = &p.at(0, y);
        std::vector<float> a(line, line + p.w), b(p.w);
        for (int pass = 0; pass < 3; ++pass) {
            boxBlurLine(a, b, p.w, r, clampEdge);
            a.swap(b);
        }
        std::copy(a.begin(), a.end(), line);
    });
}

void blur(Plane &p, double radiusX, double radiusY, bool clampEdge) {
    blurRows(p, radiusX / 2, clampEdge);
    if (radiusY > 0) {
        Plane t = transposed(p);
        blurRows(t, radiusY / 2, clampEdge);
        p = transposed(t);
    }
}

QImage blurImage(const QImage &im, double radiusX, double radiusY, bool clampEdge) {
    if (radiusX <= 0 && radiusY <= 0) return im;
    // Colours are weighted by their alpha so transparent pixels do not bleed in.
    Plane c[4];
    c[0] = planeFrom(im, [](QRgb p) { return qRed(p) * qAlpha(p) / 65025.f; });
    c[1] = planeFrom(im, [](QRgb p) { return qGreen(p) * qAlpha(p) / 65025.f; });
    c[2] = planeFrom(im, [](QRgb p) { return qBlue(p) * qAlpha(p) / 65025.f; });
    c[3] = alphaPlane(im);
    for (Plane &p : c) blur(p, radiusX, radiusY, clampEdge);
    return mapPixels(im, [&](Px, int x, int y) {
        const float a = c[3].at(x, y);
        if (a < 1e-5f) return Px{};
        return Px{c[0].at(x, y) / a, c[1].at(x, y) / a, c[2].at(x, y) / a, a};
    });
}

// Exact Euclidean distance to the nearest zero (Felzenszwalb & Huttenlocher).
static constexpr float kFar = 1e10f;
static void distanceRows(Plane &f) {
    forRows(f.h, [&](int y) {
        float *line = &f.at(0, y);
        const int n = f.w;
        std::vector<int> v(n);
        std::vector<double> z(n + 1);
        std::vector<float> in(line, line + n);
        int k = -1;
        for (int q = 0; q < n; ++q) {
            if (in[q] >= kFar) continue;
            double s = -1e20;
            while (k >= 0) {
                const int p = v[k];
                s = ((in[q] + double(q) * q) - (in[p] + double(p) * p)) / (2.0 * (q - p));
                if (s > z[k]) break;
                --k;
            }
            if (k < 0) s = -1e20;
            v[++k] = q;
            z[k] = s;
            z[k + 1] = 1e20;
        }
        if (k < 0) return;
        for (int q = 0, i = 0; q < n; ++q) {
            while (z[i + 1] < q) ++i;
            line[q] = float((q - v[i]) * double(q - v[i]) + in[v[i]]);
        }
    });
}

Plane signedDistance(const Plane &coverage, bool borderIsEdge) {
    const int w = coverage.w, h = coverage.h;
    // A one-pixel frame lets the border act as an edge.
    const auto distance = [&](bool toOutside) {
        Plane f(w + 2, h + 2, toOutside && borderIsEdge ? 0.f : kFar);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
                f.at(x + 1, y + 1) = (coverage.at(x, y) >= 0.5f) != toOutside ? 0.f : kFar;
        distanceRows(f);
        f = transposed(f);
        distanceRows(f);
        return transposed(f);
    };
    const Plane in = distance(true), out = distance(false);
    Plane d(w, h);
    forRows(h, [&](int y) {
        for (int x = 0; x < w; ++x) {
            const float c = coverage.at(x, y);
            if (c > 0.02f && c < 0.98f && in.at(x + 1, y + 1) <= 2.f && out.at(x + 1, y + 1) <= 2.f)
                d.at(x, y) = c - 0.5f;   // antialiased edge pixel
            else if (c >= 0.5f)
                d.at(x, y) = std::sqrt(in.at(x + 1, y + 1)) - 0.5f;
            else
                d.at(x, y) = 0.5f - std::sqrt(out.at(x + 1, y + 1));
        }
    });
    return d;
}

// ---- Noise ----

float hashNoise(int x, int y, int seed) {
    quint32 h = quint32(x) * 374761393u + quint32(y) * 668265263u + quint32(seed) * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return (h & 0xffffff) / float(0xffffff);
}
float valueNoise(float x, float y, int seed) {
    const int ix = int(std::floor(x)), iy = int(std::floor(y));
    const float fx = smooth(x - ix), fy = smooth(y - iy);
    return mix(mix(hashNoise(ix, iy, seed), hashNoise(ix + 1, iy, seed), fx),
               mix(hashNoise(ix, iy + 1, seed), hashNoise(ix + 1, iy + 1, seed), fx), fy);
}
float fractalNoise(float x, float y, int seed, int octaves) {
    float sum = 0, amp = 0.5f, total = 0;
    for (int i = 0; i < octaves; ++i) {
        sum += amp * valueNoise(x, y, seed + i * 101);
        total += amp;
        amp *= 0.5f;
        x *= 2;
        y *= 2;
    }
    return sum / total;
}

// ---- Drawing ----

QImage premultiplied(const QImage &im) { return im.convertToFormat(QImage::Format_ARGB32_Premultiplied); }

QFont pixelFont(const QString &family, double px, bool bold, bool italic) {
    QFont f(family);
    f.setPixelSize(std::max(1, qRound(px)));
    f.setBold(bold);
    f.setItalic(italic);
    f.setHintingPreference(QFont::PreferNoHinting);
    return f;
}

QPainterPath textPath(const QString &text, const QFont &font, double maxWidth, double *height) {
    const QFontMetricsF fm(font);
    QStringList lines;
    for (const QString &source : text.split('\n')) {
        if (maxWidth <= 0) { lines << source; continue; }
        QString line;
        for (const QString &word : source.split(' ')) {
            const QString longer = line.isEmpty() ? word : line + ' ' + word;
            if (!line.isEmpty() && fm.horizontalAdvance(longer) > maxWidth) {
                lines << line;
                line = word;
            } else {
                line = longer;
            }
        }
        lines << line;
    }
    QPainterPath path;
    path.setFillRule(Qt::WindingFill);
    for (int i = 0; i < lines.size(); ++i)
        path.addText(-fm.horizontalAdvance(lines[i]) / 2, i * fm.lineSpacing() + fm.ascent(), font, lines[i]);
    if (height) *height = lines.size() * fm.lineSpacing();
    return path;
}

QImage placeImage(const QImage &picture, const QSize &size, Fit fit, double scale, double angle,
                  const QPointF &offset) {
    QImage out(size, QImage::Format_ARGB32_Premultiplied);
    out.fill(Qt::transparent);
    if (picture.isNull() || scale <= 0) return out;
    QPainter p(&out);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.setRenderHint(QPainter::Antialiasing, angle != 0);
    const double sx = size.width() / double(picture.width()), sy = size.height() / double(picture.height());
    if (fit == Fit::Tile) {
        QTransform t;
        t.translate(offset.x(), offset.y());
        t.rotate(angle);
        t.scale(scale, scale);
        QBrush brush(picture);
        brush.setTransform(t);
        p.fillRect(out.rect(), brush);
        return out;
    }
    double kx = 1, ky = 1;
    if (fit == Fit::Stretch) { kx = sx; ky = sy; }
    if (fit == Fit::Contain) kx = ky = std::min(sx, sy);
    if (fit == Fit::Cover) kx = ky = std::max(sx, sy);
    if (angle == 0 && kx * scale == 1 && ky * scale == 1) {   // keep the pixels crisp
        p.drawImage(QPoint(qFloor((size.width() - picture.width()) / 2.0 + offset.x()),
                           qFloor((size.height() - picture.height()) / 2.0 + offset.y())), picture);
        return out;
    }
    p.translate(size.width() / 2.0 + offset.x(), size.height() / 2.0 + offset.y());
    p.rotate(angle);
    p.scale(kx * scale, ky * scale);
    p.translate(-picture.width() / 2.0, -picture.height() / 2.0);
    p.drawImage(0, 0, picture);
    return out;
}

} // namespace Pack
