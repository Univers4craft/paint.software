#pragma once

#include "pack.h"
#include <QPainterPath>
#include <QtConcurrent/QtConcurrentMap>
#include <algorithm>
#include <cmath>

// Helpers shared by the extended effects.
namespace Pack {

// ---- Parameters ----
Param intP(const char *key, const char *label, int min, int max, int value,
           const char *suffix = "", int decimals = 0);
Param boolP(const char *key, const char *label, bool value);
Param choiceP(const char *key, const char *label, const QStringList &choices, int value = 0);
Param colorP(const char *key, const char *label, const QVariant &value);
Param textP(const char *key, const char *label, const char *value, bool multiLine = false);
Param fontP(const char *key = "font", const char *label = "Police", const char *family = "Sans Serif");
Param fileP(const char *key, const char *label);

// ---- Pixels: straight alpha, 0..1 ----
struct Px { float r = 0, g = 0, b = 0, a = 0; };

inline float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
inline float mix(float a, float b, float t) { return a + (b - a) * t; }
inline float smooth(float t) { t = clamp01(t); return t * t * (3 - 2 * t); }
inline float smooth(float lo, float hi, float v) { return smooth((v - lo) / (hi - lo)); }
inline float luma(const Px &p) { return 0.299f * p.r + 0.587f * p.g + 0.114f * p.b; }
inline Px toPx(QRgb c) {
    return {qRed(c) / 255.f, qGreen(c) / 255.f, qBlue(c) / 255.f, qAlpha(c) / 255.f};
}
inline Px toPx(const QColor &c) { return toPx(c.rgba()); }
inline QRgb toRgb(const Px &p) {
    const auto q = [](float v) { return int(clamp01(v) * 255.f + 0.5f); };
    return qRgba(q(p.r), q(p.g), q(p.b), q(p.a));
}
inline Px withAlpha(Px p, float a) { p.a = a; return p; }
inline Px mixRgb(const Px &p, const Px &q, float t) {
    return {mix(p.r, q.r, t), mix(p.g, q.g, t), mix(p.b, q.b, t), p.a};
}
Px over(const Px &top, const Px &bottom);

struct Hsl { float h, s, l; };   // hue in degrees, the rest 0..1
Hsl toHsl(const Px &p);
Px fromHsl(const Hsl &c, float alpha);

// ---- Images ----
inline const QRgb *row(const QImage &im, int y) { return reinterpret_cast<const QRgb *>(im.constScanLine(y)); }

// Calls fn(y) for every row, spread over the CPU cores.
template <typename F> void forRows(int height, F fn) {
    constexpr int chunk = 16;
    QVector<int> starts;
    for (int y = 0; y < height; y += chunk) starts << y;
    QtConcurrent::blockingMap(starts, [&](int &start) {
        for (int y = start, end = std::min(height, start + chunk); y < end; ++y) fn(y);
    });
}

// fn(pixel, x, y) -> pixel, for every pixel.
template <typename F> QImage mapPixels(const QImage &in, F fn) {
    QImage out(in.size(), QImage::Format_ARGB32);
    uchar *bits = out.bits();
    const auto stride = out.bytesPerLine();
    forRows(in.height(), [&](int y) {
        const QRgb *s = row(in, y);
        QRgb *d = reinterpret_cast<QRgb *>(bits + y * stride);
        for (int x = 0; x < in.width(); ++x) d[x] = toRgb(fn(toPx(s[x]), x, y));
    });
    return out;
}

// One float per pixel.
struct Plane {
    int w = 0, h = 0;
    std::vector<float> v;
    Plane() = default;
    Plane(int width, int height, float value = 0) : w(width), h(height), v(size_t(width) * height, value) {}
    float &at(int x, int y) { return v[size_t(y) * w + x]; }
    float at(int x, int y) const { return v[size_t(y) * w + x]; }
    // Zero outside.
    float get(int x, int y) const { return x < 0 || y < 0 || x >= w || y >= h ? 0.f : at(x, y); }
};

Plane alphaPlane(const QImage &im);
Plane lumaPlane(const QImage &im);
// Coverage of the selection over an image; everything counts as selected without one.
Plane selectionPlane(const QSize &size, const Args &args);

// Gaussian blur (sigma = radius / 2). Beyond the border: the edge pixel, or zero.
void blur(Plane &p, double radiusX, double radiusY, bool clampEdge = true);
QImage blurImage(const QImage &im, double radiusX, double radiusY, bool clampEdge = true);

// Distance to the edge of a coverage plane: positive inside, negative outside.
// `borderIsEdge` treats everything beyond the image as outside.
Plane signedDistance(const Plane &coverage, bool borderIsEdge);

// Deterministic noise, 0..1.
float hashNoise(int x, int y, int seed);
float valueNoise(float x, float y, int seed);
float fractalNoise(float x, float y, int seed, int octaves);

// ---- Drawing ----
QImage premultiplied(const QImage &im);
QFont pixelFont(const QString &family, double px, bool bold = false, bool italic = false);
// Text as a path: centred on x = 0, starting at y = 0. Wraps at maxWidth when > 0.
// `height` receives the total height of the lines.
QPainterPath textPath(const QString &text, const QFont &font, double maxWidth, double *height = nullptr);

// Lays `picture` out on a transparent image of `size`.
enum class Fit { Tile, Stretch, Contain, Cover, Center };
QImage placeImage(const QImage &picture, const QSize &size, Fit fit,
                  double scale = 1, double angle = 0, const QPointF &offset = {});

// Adds amount * (luminance - blurred luminance); weight(luma, detail) scales it.
template <typename W>
QImage addDetail(const QImage &in, double radius, float amount, W weight) {
    const Plane l = lumaPlane(in);
    Plane soft = l;
    blur(soft, radius, radius);
    return mapPixels(in, [&](Px p, int x, int y) {
        const float d = l.at(x, y) - soft.at(x, y);
        const float add = amount * d * weight(l.at(x, y), d);
        return Px{p.r + add, p.g + add, p.b + add, p.a};
    });
}

} // namespace Pack
