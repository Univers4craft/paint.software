// Extended effects: render and text. They draw over the image, sized to the selection.
#include "packcommon.h"
#include <QDate>
#include <QFontMetricsF>
#include <QPainter>
#include <QRegularExpression>

namespace Pack {
namespace {

QColor faded(QColor c, double k) { c.setAlphaF(c.alphaF() * k); return c; }

// ---- Calendar ----
QImage calendar(const QImage &in, const Args &a) {
    QImage out = premultiplied(in);
    QPainter p(&out);
    p.setRenderHint(QPainter::Antialiasing);
    const double w = in.width(), h = in.height();
    if (a.b("background")) p.fillRect(out.rect(), a.color("backgroundColor"));
    const QLocale &locale = a.context.locale;
    const QDate first(a.i("year"), a.i("month") + 1, 1);
    const int start = a.i("weekStart") == 0 ? 1 : 7;   // Qt: 1 = Monday, 7 = Sunday
    const int lead = (first.dayOfWeek() - start + 7) % 7;
    const int weeks = (lead + first.daysInMonth() + 6) / 7;
    const double pad = std::min(w, h) * 0.03, titleH = (h - 2 * pad) * 0.16, namesH = (h - 2 * pad) * 0.09;
    const double cw = (w - 2 * pad) / 7, ch = (h - 2 * pad - titleH - namesH) / weeks, top = pad + titleH + namesH;
    const QString font = a.s("font");
    const auto text = [&](const QRectF &r, const QString &s, double px, bool bold, const QColor &c, int flags) {
        QFont f = pixelFont(font, px, bold);
        const double width = QFontMetricsF(f).horizontalAdvance(s);
        if (width > r.width() && width > 0) f.setPixelSize(std::max(1, int(f.pixelSize() * r.width() / width)));
        p.setFont(f);
        p.setPen(c);
        p.drawText(r, flags, s);
    };
    QString title = locale.standaloneMonthName(first.month()) + ' ' + QString::number(first.year());
    title[0] = title[0].toUpper();
    text({pad, pad, w - 2 * pad, titleH}, title, titleH * 0.6, true, a.color("titleColor"), Qt::AlignCenter);
    const auto dayColor = [&](int column) {
        return (column + start - 1) % 7 >= 5 ? a.color("weekendColor") : a.color("textColor");
    };
    for (int c = 0; c < 7; ++c)
        text({pad + c * cw + cw * 0.05, pad + titleH, cw * 0.9, namesH},
             locale.standaloneDayName((c + start - 1) % 7 + 1, QLocale::ShortFormat), namesH * 0.55, true, dayColor(c),
             Qt::AlignCenter);
    const bool corner = a.i("numbers") == 1;
    const double px = corner ? std::min(cw, ch) * 0.28 : std::min(cw, ch) * 0.5;
    for (int d = 1; d <= first.daysInMonth(); ++d) {
        const int cell = lead + d - 1;
        QRectF r(pad + cell % 7 * cw, top + cell / 7 * ch, cw, ch);
        if (corner) r.adjust(cw * 0.07, ch * 0.05, -cw * 0.07, 0);
        text(r, QString::number(d), px, false, dayColor(cell % 7), corner ? Qt::AlignTop | Qt::AlignLeft : Qt::AlignCenter);
    }
    if (a.b("grid")) {
        p.setPen(QPen(a.color("gridColor"), std::max(1.0, std::min(w, h) / 400)));
        for (int i = 0; i <= 7; ++i) p.drawLine(QPointF(pad + i * cw, top), QPointF(pad + i * cw, top + weeks * ch));
        for (int i = 0; i <= weeks; ++i) p.drawLine(QPointF(pad, top + i * ch), QPointF(w - pad, top + i * ch));
    }
    return out;
}

// ---- Flames ----
QImage flames(const QImage &in, const Args &a) {
    const float w = in.width(), h = in.height();
    const float height = std::max(0.01, a.pct("height")) * h, size = std::max(1.f, float(a.pct("scale") * std::min(w, h) * 0.25));
    const float turbulence = a.pct("turbulence"), strength = a.pct("strength");
    const int seed = a.i("seed"), palette = a.i("palette");
    const Px custom = toPx(a.color("color"));
    return mapPixels(in, [&](Px p, int x, int y) {
        const float up = (h - y) / height;   // 0 at the bottom, 1 at the flames' tips
        if (up > 1.6f) return p;
        const float u = x / size, v = y / size * 0.3f;   // stretched upwards
        const float warp = turbulence * 1.6f * (fractalNoise(u * 0.8f + 31, v * 0.8f + up * 0.6f, seed + 5, 3) - 0.5f);
        const float n = fractalNoise(u + warp * (0.3f + up), v + warp * 0.4f, seed, 5);
        // Hot at the base; tongues and streaks come from the ridges of the noise.
        const float ridge = 1 - std::abs(2 * n - 1);
        const float heat = clamp01(((1 - up) * 0.9f + (ridge - 0.72f) * 1.5f * (0.3f + std::min(up, 1.f))) * strength);
        if (heat <= 0) return p;
        const float a1 = smooth(0, 0.3f, heat), a2 = smooth(0.15f, 0.65f, heat), a3 = smooth(0.6f, 1.1f, heat);
        Px c;
        if (palette == 0) c = {mix(0.55f, 1, a1), mix(0.05f, 0.75f, a2), mix(0.0f, 0.65f, a3), 1};
        else if (palette == 1) c = {mix(0.0f, 0.85f, a3), mix(0.1f, 0.8f, a2), mix(0.5f, 1, a1), 1};
        else if (palette == 2) c = {mix(0.0f, 0.85f, a3), mix(0.4f, 1, a1), mix(0.05f, 0.45f, a2 * a3), 1};
        else c = mixRgb(mixRgb({custom.r * 0.5f, custom.g * 0.5f, custom.b * 0.5f, 1}, custom, a2), {1, 1, 1, 1}, a3 * 0.8f);
        c.a = a1;
        return over(c, p);
    });
}

// ---- Chart ----
struct Row { QString label; double value; };

QVector<Row> chartData(const QString &text) {
    QVector<Row> rows;
    for (const QString &source : text.split('\n')) {
        const QString line = source.trimmed();
        if (line.isEmpty()) continue;
        // "label; value" with ; tab = or : as separator, a comma only without those
        // (it may be the decimal mark). A bare number has no label.
        int at = -1;
        for (const QChar c : {QChar(';'), QChar('\t'), QChar('='), QChar(':')})
            at = std::max(at, int(line.lastIndexOf(c)));
        const auto number = [](QString s, bool *ok) { return s.trimmed().remove(' ').replace(',', '.').toDouble(ok); };
        bool ok = false;
        double v = 0;
        QString label;
        if (at < 0) {
            v = number(line, &ok);
            if (!ok) at = int(line.lastIndexOf(','));
        }
        if (!ok && at >= 0) {
            v = number(line.mid(at + 1), &ok);
            label = line.left(at).trimmed();
        }
        if (ok && std::isfinite(v)) rows << Row{label, v};
    }
    return rows;
}

double niceStep(double range, int steps) {
    const double raw = range / steps, base = std::pow(10, std::floor(std::log10(raw)));
    for (double m : {1.0, 2.0, 2.5, 5.0})
        if (raw <= m * base) return m * base;
    return 10 * base;
}

QImage chart(const QImage &in, const Args &a) {
    QImage out = premultiplied(in);
    const QVector<Row> data = chartData(a.s("data"));
    QPainter p(&out);
    p.setRenderHint(QPainter::Antialiasing);
    if (a.b("background")) p.fillRect(out.rect(), a.color("backgroundColor"));
    if (data.isEmpty()) return out;
    enum { Columns, Bars, Line, Area, Pie, Donut };
    const int type = a.i("type");
    const bool values = a.b("values");
    const QColor ink = a.color("textColor"), base = a.color("color");
    const double w = in.width(), h = in.height(), px = std::max(5.0, std::min(w, h) * a.i("size") / 100.0);
    const QFont font = pixelFont(a.s("font"), px);
    const QFontMetricsF fm(font);
    const auto number = [&](double v) { return a.context.locale.toString(v, 'g', 6); };
    const auto color = [&](int i) {
        if (!a.b("multicolor")) return base;
        return QColor::fromHslF(std::fmod(std::max(0.f, base.hslHueF()) + i * 0.381966, 1.0),
                                std::clamp(base.hslSaturationF(), 0.45f, 0.9f),
                                std::clamp(base.lightnessF(), 0.35f, 0.65f), base.alphaF());
    };
    QRectF area = QRectF(0, 0, w, h).adjusted(px, px, -px, -px);
    p.setPen(ink);
    if (const QString title = a.s("title"); !title.trimmed().isEmpty()) {
        QFont big = pixelFont(a.s("font"), px * 1.6, true);
        p.setFont(big);
        const double th = QFontMetricsF(big).height();
        p.drawText(QRectF(area.left(), area.top(), area.width(), th), Qt::AlignCenter, title);
        area.setTop(area.top() + th + px * 0.6);
    }
    p.setFont(font);
    if (area.width() < 8 || area.height() < 8) return out;

    if (type == Pie || type == Donut) {
        double total = 0, widest = 0;
        for (const Row &r : data) total += std::max(0.0, r.value);
        if (total <= 0) return out;
        QStringList names;
        for (const Row &r : data) {
            QString s = r.label;
            if (values) s += (s.isEmpty() ? "" : "  ") + a.context.locale.toString(100 * std::max(0.0, r.value) / total, 'f', 1) + " %";
            names << s;
            widest = std::max(widest, fm.horizontalAdvance(s));
        }
        const double legend = std::min(area.width() * 0.5, widest + px * 2);
        const double side = std::min(area.width() - legend, area.height());
        const QRectF disc(area.left() + (area.width() - legend - side) / 2, area.center().y() - side / 2, side, side);
        double angle = 90;
        const double lineH = std::min(fm.height() * 1.3, area.height() / data.size());
        double y = area.center().y() - lineH * data.size() / 2;
        for (int i = 0; i < data.size(); ++i) {
            const QColor c = a.b("multicolor") ? color(i) : base.lighter(100 + 100 * i / int(data.size()));
            const double sweep = -360 * std::max(0.0, data[i].value) / total;
            QPainterPath slice;
            if (sweep < 0) {
                slice.arcMoveTo(disc, angle);
                slice.arcTo(disc, angle, sweep);
                if (type == Donut) {
                    const double t = side * 0.22;
                    slice.arcTo(disc.adjusted(t, t, -t, -t), angle + sweep, -sweep);
                } else if (sweep > -360) {
                    slice.lineTo(disc.center());
                }
                slice.closeSubpath();
                slice.setFillRule(Qt::OddEvenFill);
            }
            p.setPen(data.size() > 1 ? QPen(a.color("backgroundColor"), std::max(1.0, side / 200)) : QPen(Qt::NoPen));
            p.setBrush(c);
            p.drawPath(slice);
            angle += sweep;
            p.setPen(Qt::NoPen);
            p.drawRect(QRectF(area.right() - legend + px * 0.5, y + lineH / 2 - px * 0.4, px * 0.8, px * 0.8));
            p.setPen(ink);
            p.drawText(QRectF(area.right() - legend + px * 1.7, y, legend - px * 1.7, lineH), Qt::AlignVCenter | Qt::AlignLeft, names[i]);
            y += lineH;
        }
        return out;
    }

    double lo = 0, hi = 0;
    for (const Row &r : data) { lo = std::min(lo, r.value); hi = std::max(hi, r.value); }
    if (lo == hi) hi = 1;
    const double step = niceStep(hi - lo, 5);
    lo = std::floor(lo / step) * step;
    hi = std::ceil(hi / step) * step;
    const int ticks = qRound((hi - lo) / step), n = int(data.size());
    double tickW = 0, labelW = 0;
    for (int i = 0; i <= ticks; ++i) tickW = std::max(tickW, fm.horizontalAdvance(number(lo + i * step)));
    for (const Row &r : data) labelW = std::max(labelW, fm.horizontalAdvance(r.label));
    const bool bars = type == Bars;
    area.setLeft(area.left() + (bars ? std::min(labelW, area.width() * 0.4) : tickW) + px * 0.6);
    area.setBottom(area.bottom() - fm.height() - px * 0.3);
    area.setTop(area.top() + px * 0.8);
    if (bars) area.setRight(area.right() - px * (values ? 2 : 0.6));
    if (area.width() < 4 || area.height() < 4) return out;
    const auto pos = [&](double v) {   // along the value axis
        const double t = (v - lo) / (hi - lo);
        return bars ? area.left() + t * area.width() : area.bottom() - t * area.height();
    };
    const double thin = std::max(1.0, px / 14);
    for (int i = 0; i <= ticks; ++i) {
        const double v = std::abs(lo + i * step) < step * 1e-9 ? 0 : lo + i * step, at = pos(v);
        p.setPen(QPen(faded(ink, v == 0 ? 0.8 : 0.2), thin));
        if (bars) p.drawLine(QPointF(at, area.top()), QPointF(at, area.bottom()));
        else p.drawLine(QPointF(area.left(), at), QPointF(area.right(), at));
        p.setPen(ink);
        if (bars) p.drawText(QRectF(at - tickW, area.bottom() + px * 0.3, tickW * 2, fm.height()), Qt::AlignCenter, number(v));
        else p.drawText(QRectF(area.left() - tickW - px * 0.5, at - fm.height() / 2, tickW, fm.height()), Qt::AlignRight | Qt::AlignVCenter, number(v));
    }
    const double slot = (bars ? area.height() : area.width()) / n;
    QPolygonF points;
    for (int i = 0; i < n; ++i) {
        const double mid = (bars ? area.top() : area.left()) + (i + 0.5) * slot, at = pos(data[i].value), zero = pos(0);
        p.setPen(Qt::NoPen);
        p.setBrush(color(i));
        if (type == Columns) p.drawRect(QRectF(QPointF(mid - slot * 0.36, zero), QPointF(mid + slot * 0.36, at)).normalized());
        if (bars) p.drawRect(QRectF(QPointF(zero, mid - slot * 0.36), QPointF(at, mid + slot * 0.36)).normalized());
        points << QPointF(mid, at);
        p.setPen(ink);
        if (bars)
            p.drawText(QRectF(0, mid - slot / 2, area.left() - px * 0.5, slot), Qt::AlignRight | Qt::AlignVCenter,
                       fm.elidedText(data[i].label, Qt::ElideRight, area.left() - px * 0.5));
        else
            p.drawText(QRectF(mid - slot / 2, area.bottom() + px * 0.3, slot, fm.height()), Qt::AlignCenter,
                       fm.elidedText(data[i].label, Qt::ElideRight, slot));
    }
    if (type == Line || type == Area) {
        if (type == Area) {
            QPolygonF shape = points;
            shape << QPointF(points.last().x(), pos(0)) << QPointF(points.first().x(), pos(0));
            p.setPen(Qt::NoPen);
            p.setBrush(faded(base, 0.4));
            p.drawPolygon(shape);
        }
        p.setPen(QPen(base, px / 5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPolyline(points);
        p.setPen(Qt::NoPen);
        for (int i = 0; i < n; ++i) {
            p.setBrush(color(i));
            p.drawEllipse(points[i], px / 3.5, px / 3.5);
        }
    }
    if (values) {
        p.setPen(ink);
        for (int i = 0; i < n; ++i) {
            const QString s = number(data[i].value);
            const double sw = fm.horizontalAdvance(s) + 2, side = data[i].value < 0 ? -1 : 1;
            const QPointF at = points[i];
            // For bars the point holds (row centre, value position) swapped.
            const QRectF r = bars ? QRectF(side > 0 ? at.y() + px * 0.3 : at.y() - px * 0.3 - sw, at.x() - fm.height() / 2, sw, fm.height())
                                  : QRectF(at.x() - sw / 2, side > 0 ? at.y() - fm.height() - px * 0.3 : at.y() + px * 0.3, sw, fm.height());
            p.drawText(r, Qt::AlignCenter, s);
        }
    }
    return out;
}

// ---- Dimensions ----
QImage dimensions(const QImage &in, const Args &a) {
    QImage out = premultiplied(in);
    QPainter p(&out);
    p.setRenderHint(QPainter::Antialiasing);
    const double w = in.width(), h = in.height(), t = a.i("width"), arrow = a.i("arrow"), margin = a.i("margin");
    const QFont font = pixelFont(a.s("font"), a.i("size"));
    const QFontMetricsF fm(font);
    static const char *const names[] = {"px", "in", "cm", "mm"};
    const int unit = std::clamp(a.i("unit"), 0, 3);
    const double inch = std::max(1, a.i("dpi")), perPixel[] = {1, 1 / inch, 2.54 / inch, 25.4 / inch};
    const auto label = [&](double pixels) {
        return a.context.locale.toString(pixels * perPixel[unit], 'f', unit == 0 ? 0 : a.i("decimals")) + ' ' + names[unit];
    };
    const QColor color = a.color("color");
    // Draws along x from 0 to `length`; the painter is rotated for the height.
    const auto measure = [&](double length, const QString &text) {
        const double tw = fm.horizontalAdvance(text) + fm.height() * 0.6, mid = length / 2;
        const bool inside = tw + 2 * arrow < length;   // otherwise the text sits beside the line
        p.setPen(QPen(color, t, Qt::SolidLine, Qt::FlatCap));
        for (double x : {t / 2, length - t / 2}) p.drawLine(QPointF(x, -arrow), QPointF(x, arrow));
        if (inside) {
            p.drawLine(QPointF(arrow * 0.8, 0), QPointF(mid - tw / 2, 0));
            p.drawLine(QPointF(mid + tw / 2, 0), QPointF(length - arrow * 0.8, 0));
        } else {
            p.drawLine(QPointF(arrow * 0.8, 0), QPointF(length - arrow * 0.8, 0));
        }
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        p.drawPolygon(QPolygonF({{t, 0}, {arrow, -arrow * 0.45}, {arrow, arrow * 0.45}}));
        p.drawPolygon(QPolygonF({{length - t, 0}, {length - arrow, -arrow * 0.45}, {length - arrow, arrow * 0.45}}));
        p.setPen(a.color("textColor"));
        p.setFont(font);
        p.drawText(QRectF(mid - tw / 2, inside ? -fm.height() / 2 : arrow * 0.5, tw, fm.height()), Qt::AlignCenter, text);
    };
    const int which = a.i("measure"), side = a.i("side");
    const double inset = margin + std::max(arrow, fm.height() / 2);
    if (which != 1) {
        p.save();
        p.translate(0, side == 0 ? h - inset : side == 1 ? inset : h / 2);
        measure(w, label(w));
        p.restore();
    }
    if (which != 0) {
        p.save();
        p.translate(side == 0 ? inset : side == 1 ? w - inset : w / 2, h);
        p.rotate(-90);
        measure(h, label(h));
        p.restore();
    }
    return out;
}

// ---- Gradients ----
QImage gradients(const QImage &in, const Args &a) {
    const float w = in.width(), h = in.height();
    const float cx = a.pct("centerX") * w, cy = a.pct("centerY") * h;
    const double angle = a.i("angle") * M_PI / 180;
    const float ux = float(std::cos(angle)), uy = float(-std::sin(angle));
    const int type = a.i("type"), repeat = a.i("repeat");
    // Half the image's extent along the gradient, so 100 % spans it exactly.
    const bool linear = type <= 1;
    const float extent = (linear ? (std::abs(ux) * w + std::abs(uy) * h) / 2 : std::hypot(w, h) / 2) * std::max(0.01, a.pct("size"));
    const Px c1 = toPx(a.color("color1")), c2 = toPx(a.color("color2")), c3 = toPx(a.color("color3"));
    const bool three = a.b("three"), dither = a.b("dither");
    const float opacity = a.pct("opacity");
    const auto blend = [](const Px &p, const Px &q, float t) {   // alpha-weighted, no dark fringes
        const float alpha = mix(p.a, q.a, t);
        return alpha <= 0 ? Px{} : withAlpha(mixRgb(p, q, t * q.a / alpha), alpha);
    };
    return mapPixels(in, [&](Px p, int x, int y) {
        const float dx = x + 0.5f - cx, dy = y + 0.5f - cy;
        const float u = dx * ux + dy * uy, v = -dx * uy + dy * ux;
        float t = 0;
        switch (type) {
        case 0: t = (u / extent + 1) / 2; break;
        case 1: t = std::abs(u) / extent; break;
        case 2: t = std::hypot(dx, dy) / extent; break;
        case 3: t = float(std::atan2(-v, u) / (2 * M_PI)); t -= std::floor(t); break;
        case 4: t = (std::abs(u) + std::abs(v)) / extent; break;
        case 5: t = std::max(std::abs(u), std::abs(v)) / extent; break;
        default: t = float(std::atan2(-v, u) / (2 * M_PI)) + std::hypot(dx, dy) / extent; t -= std::floor(t); break;
        }
        if (repeat == 1) t -= std::floor(t);
        if (repeat == 2) { t = std::fmod(std::abs(t), 2.f); if (t > 1) t = 2 - t; }
        t = clamp01(t);
        Px c = !three ? blend(c1, c2, t) : t < 0.5f ? blend(c1, c3, t * 2) : blend(c3, c2, t * 2 - 1);
        if (dither) {
            const float d = (hashNoise(x, y, 1) - 0.5f) / 255;
            c.r += d; c.g += d; c.b += d;
        }
        c.a *= opacity;
        return over(c, p);
    });
}

// ---- Grid / checkerboard ----
QImage gridPattern(const QImage &in, const Args &a) {
    const int cw = std::max(1, a.i("cellW")), ch = a.b("square") ? cw : std::max(1, a.i("cellH"));
    const int line = a.i("line"), ox = a.i("offsetX"), oy = a.i("offsetY"), type = a.i("type");
    const Px c1 = toPx(a.color("color1")), c2 = toPx(a.color("color2"));
    const bool fill = a.b("fill");
    const auto div = [](int v, int d) { return v >= 0 ? v / d : -((d - 1 - v) / d); };
    return mapPixels(in, [&](Px p, int x, int y) {
        const int i = div(x - ox, cw), j = div(y - oy, ch), mx = x - ox - i * cw, my = y - oy - j * ch;
        float on = 0;
        if (type == 0) on = mx < line || my < line;
        if (type == 1) on = ((i + j) & 1) == 0;
        if (type == 2) on = clamp01(line / 2.f + 0.5f - std::hypot(mx + 0.5f - cw / 2.f, my + 0.5f - ch / 2.f));
        const Px back = fill ? over(c2, p) : p;
        return over(withAlpha(c1, c1.a * on), back);
    });
}

// ---- Polygons and stars ----
QImage polygonStar(const QImage &in, const Args &a) {
    QImage out = premultiplied(in);
    QPainter p(&out);
    p.setRenderHint(QPainter::Antialiasing);
    const int n = std::max(3, a.i("points"));
    const bool star = a.i("type") == 1;
    const double w = in.width(), h = in.height(), r = a.pct("radius") * std::min(w, h) / 2;
    const QPointF c(a.pct("centerX") * w, a.pct("centerY") * h);
    QPolygonF shape;
    const int count = star ? 2 * n : n;
    for (int i = 0; i < count; ++i) {
        const double t = a.i("angle") * M_PI / 180 + 2 * M_PI * i / count - M_PI / 2;
        const double k = star && (i & 1) ? r * a.pct("inner") : r;
        shape << c + QPointF(k * std::cos(t), k * std::sin(t));
    }
    const int stroke = a.i("outline");
    p.setPen(stroke > 0 ? QPen(a.color("outlineColor"), stroke, Qt::SolidLine, Qt::SquareCap,
                               a.b("round") ? Qt::RoundJoin : Qt::MiterJoin) : QPen(Qt::NoPen));
    p.setBrush(a.b("fill") ? QBrush(a.color("color")) : QBrush(Qt::NoBrush));
    p.drawPolygon(shape);
    return out;
}

// ---- Text Fun Factory ----
QPainterPath mapped(const QPainterPath &path, const std::function<QPointF(QPointF)> &f) {
    QPainterPath out;
    out.setFillRule(Qt::WindingFill);
    QPointF from;
    for (int i = 0; i < path.elementCount(); ++i) {
        const auto e = path.elementAt(i);
        if (e.isMoveTo()) out.moveTo(f(e));
        else if (e.isLineTo()) {   // long edges have to bend too
            constexpr int parts = 8;
            for (int k = 1; k <= parts; ++k) out.lineTo(f(from + (QPointF(e) - from) * k / parts));
        } else if (e.isCurveTo()) {
            const QPointF c2 = path.elementAt(i + 1), to = path.elementAt(i + 2);
            out.cubicTo(f(e), f(c2), f(to));
            i += 2;
        }
        from = path.elementAt(i);
    }
    return out;
}

QImage textFunFactory(const QImage &in, const Args &a) {
    enum { Straight, ArcUp, ArcDown, Circle, Wave, Spiral, Stairs, Perspective, Bulge, Pinch, Trapezoid, Slant };
    const int shape = a.i("shape");
    const double amount = a.pct("amount"), w = in.width(), h = in.height();
    const QFont font = pixelFont(a.s("font"), a.i("size"), a.b("bold"), a.b("italic"));
    const QFontMetricsF fm(font);
    QString text = a.s("text");
    QPainterPath path;
    path.setFillRule(Qt::WindingFill);
    if (text.trimmed().isEmpty()) return in;

    if (shape >= ArcUp && shape <= Stairs) {   // one character after another along a curve
        text.replace('\n', ' ');
        QStringList glyphs;
        for (qsizetype i = 0; i < text.size();) {
            const int n = text[i].isHighSurrogate() && i + 1 < text.size() ? 2 : 1;
            glyphs << text.mid(i, n);
            i += n;
        }
        const double gap = a.i("spacing");
        double total = 0;
        for (const QString &g : glyphs) total += std::max(1.0, fm.horizontalAdvance(g) + gap);
        const double span = shape == Circle ? 2 * M_PI : std::max(0.02, amount * M_PI);
        const double arc = total / span, dir = shape == ArcDown ? -1 : 1;
        double s = 0, waveX = 0, radius = arc * (1 + amount), theta = 0, step = 0;
        for (const QString &g : glyphs) {
            const double adv = std::max(1.0, fm.horizontalAdvance(g) + gap), mid = s + adv / 2 - total / 2;
            QTransform t;
            if (shape == ArcUp || shape == ArcDown || shape == Circle) {
                const double q = mid / arc;
                t.translate(arc * std::sin(q), dir * -arc * std::cos(q));
                t.rotateRadians(dir * q);
            } else if (shape == Wave) {
                const double k = 4 * M_PI / total, height = amount * font.pixelSize() * 0.5;
                // Advance along the curve, so letters keep their distance on the slopes.
                const auto slope = [&](double x) { return height * k * std::cos(k * x); };
                const auto advance = [&](double d) { waveX += d / std::hypot(1, slope(waveX)); };
                advance(adv / 2);
                t.translate(waveX, height * std::sin(k * waveX));
                t.rotateRadians(std::atan(slope(waveX)));
                advance(adv / 2);
            } else if (shape == Spiral) {   // winds inwards by one line per turn
                const double r = std::max(font.pixelSize() * 0.6, radius - theta / (2 * M_PI) * fm.height());
                theta += adv / 2 / r;
                t.translate(r * std::sin(theta), -r * std::cos(theta));
                t.rotateRadians(theta);
                theta += adv / 2 / r;
            } else {
                t.translate(mid, step);
                step += amount * font.pixelSize() * 0.4;
            }
            QPainterPath glyph;
            glyph.addText(-fm.horizontalAdvance(g) / 2, 0, font, g);
            path.addPath(t.map(glyph));
            s += adv;
        }
    } else {
        QFont spaced = font;
        spaced.setLetterSpacing(QFont::AbsoluteSpacing, a.i("spacing"));
        path = textPath(text, spaced, 0);
        const QRectF box = path.boundingRect();
        if (!box.isEmpty() && shape != Straight) {
            path = mapped(path, [&](QPointF q) {
                const double u = (q.x() - box.center().x()) / (box.width() / 2);    // -1..1
                const double v = (q.y() - box.center().y()) / (box.height() / 2);
                double x = u, y = v;
                const double k = std::min(amount, 0.9);
                // Leaning by a share of the height: a long line would shear away otherwise.
                const double lean = k * std::min(1.0, 2.5 * box.height() / box.width());
                if (shape == Perspective) { x = u * (1 + lean * v); y = v + 0.3 * k * v * v; }
                if (shape == Bulge) y = v * (1 + amount * std::cos(u * M_PI / 2));
                if (shape == Pinch) y = v * (1 - k * std::cos(u * M_PI / 2));
                if (shape == Trapezoid) y = v * (1 + k * u);
                if (shape == Slant) y = v - amount * u * box.width() / box.height();
                return QPointF(x * box.width() / 2, y * box.height() / 2);
            });
        }
    }
    const QRectF box = path.boundingRect();
    if (box.isEmpty()) return in;
    const double stroke = a.i("outline");
    QTransform turn;
    turn.rotate(a.i("angle"));
    path = turn.map(path.translated(-box.center()));
    if (a.b("fit")) {
        const QRectF b = path.boundingRect();
        const double k = std::min((w - 2 * stroke) / b.width(), (h - 2 * stroke) / b.height()) * 0.96;
        if (k > 0) path = QTransform::fromScale(k, k).map(path.translated(-b.center()));
    }
    path.translate(w / 2 + a.i("offsetX"), h / 2 + a.i("offsetY"));

    QImage out = premultiplied(in);
    QPainter p(&out);
    p.setRenderHint(QPainter::Antialiasing);
    if (stroke > 0)
        p.strokePath(path, QPen(a.color("outlineColor"), stroke * 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    QBrush brush(a.color("color"));
    if (a.b("gradient")) {
        const QRectF b = path.boundingRect();
        QLinearGradient g(b.topLeft(), b.bottomLeft());
        g.setColorAt(0, a.color("color"));
        g.setColorAt(1, a.color("color2"));
        brush = g;
    }
    p.fillPath(path, brush);
    return out;
}

} // namespace

void addRender(std::vector<Definition> &list) {
    using Id = MenuIcons::Id;
    const QDate today = QDate::currentDate();
    const QColor white(Qt::white), black(Qt::black);
    list.push_back({"calendar", "Calendrier", Menu::Render, Id::Calendar,
        {intP("year", "Année", 1900, 2200, today.year()),
         choiceP("month", "Mois", {"Janvier", "Février", "Mars", "Avril", "Mai", "Juin", "Juillet", "Août",
                 "Septembre", "Octobre", "Novembre", "Décembre"}, today.month() - 1),
         choiceP("weekStart", "Début de semaine", {"Lundi", "Dimanche"}, 1), fontP(),
         choiceP("numbers", "Position des numéros", {"Centrer", "En haut à gauche"}),
         colorP("titleColor", "Couleur du titre", QColor(192, 57, 43)), colorP("textColor", "Couleur du texte", black),
         colorP("weekendColor", "Couleur du week-end", QColor(192, 57, 43)), boolP("grid", "Quadrillage", true),
         colorP("gridColor", "Couleur du quadrillage", QColor(170, 170, 170)),
         boolP("background", "Fond", true), colorP("backgroundColor", "Couleur du fond", white)},
        calendar});
    list.push_back({"flames", "Flammes", Menu::Render, Id::Flames,
        {intP("height", "Hauteur", 1, 200, 70, " %"), intP("scale", "Échelle", 10, 400, 100, " %"),
         intP("turbulence", "Turbulence", 0, 200, 80, " %"), intP("strength", "Intensité", 0, 200, 100, " %"),
         choiceP("palette", "Palette", {"Feu", "Gaz bleu", "Feu vert", "Personnalisée"}),
         colorP("color", "Couleur personnalisée", "@primary"), intP("seed", "Variation", 0, 999, 0)},
        flames});
    list.push_back({"chart", "Graphique", Menu::Render, Id::Chart,
        {choiceP("type", "Type", {"Colonnes", "Barres", "Courbe", "Aires", "Secteurs", "Anneau"}),
         textP("title", "Titre", ""), textP("data", "Données (nom ; valeur)", "A; 12\nB; 19\nC; 7\nD; 15", true),
         boolP("values", "Afficher les valeurs", true), boolP("multicolor", "Une couleur par valeur", true),
         colorP("color", "Couleur", QColor(52, 120, 200)), fontP(), intP("size", "Taille du texte", 1, 15, 4, " %"),
         colorP("textColor", "Couleur du texte", black), boolP("background", "Fond", true),
         colorP("backgroundColor", "Couleur du fond", white)},
        chart});
    list.push_back({"dimensions", "Cotes", Menu::Render, Id::Dimensions,
        {choiceP("measure", "Mesurer", {"Largeur", "Hauteur", "Largeur et hauteur"}, 2),
         choiceP("side", "Position", {"En bas / à gauche", "En haut / à droite", "Centrer"}),
         choiceP("unit", "Unité", {"Pixels", "Pouces", "Centimètres", "Millimètres"}),
         intP("dpi", "Résolution", 1, 1200, 96, " ppp"), intP("decimals", "Décimales", 0, 4, 2),
         intP("margin", "Marge", 0, 500, 6, " px"), intP("width", "Épaisseur du trait", 1, 50, 2, " px"),
         intP("arrow", "Taille des flèches", 2, 100, 12, " px"), fontP(), intP("size", "Taille du texte", 4, 200, 16, " px"),
         colorP("color", "Couleur du trait", "@primary"), colorP("textColor", "Couleur du texte", "@primary")},
        dimensions});
    list.push_back({"gradients", "Dégradés", Menu::Render, Id::Gradients,
        {choiceP("type", "Type", {"Linéaire", "Linéaire réfléchi", "Radial", "Conique", "Losange", "Carré", "Spirale"}),
         colorP("color1", "Couleur 1", "@primary"), colorP("color2", "Couleur 2", "@secondary"),
         boolP("three", "Couleur intermédiaire", false), colorP("color3", "Couleur du milieu", QColor(128, 128, 128)),
         intP("angle", "Angle", -180, 180, 0, "°"), intP("size", "Taille", 1, 400, 100, " %"),
         intP("centerX", "Centre X", 0, 100, 50, " %"), intP("centerY", "Centre Y", 0, 100, 50, " %"),
         choiceP("repeat", "Répétition", {"Aucune", "Répéter", "Répéter en miroir"}),
         intP("opacity", "Opacité", 0, 100, 100, " %"), boolP("dither", "Tramage", true)},
        gradients});
    list.push_back({"grid", "Grille / Damier", Menu::Render, Id::GridCheckerboard,
        {choiceP("type", "Type", {"Grille", "Damier", "Points"}),
         intP("cellW", "Largeur de cellule", 1, 1000, 32, " px"), intP("cellH", "Hauteur de cellule", 1, 1000, 32, " px"),
         boolP("square", "Cellules carrées", true), intP("line", "Épaisseur du trait / des points", 1, 200, 1, " px"),
         intP("offsetX", "Décalage X", -1000, 1000, 0, " px"), intP("offsetY", "Décalage Y", -1000, 1000, 0, " px"),
         colorP("color1", "Couleur 1", "@primary"), boolP("fill", "Remplir le fond", false),
         colorP("color2", "Couleur du fond", "@secondary")},
        gridPattern});
    list.push_back({"polygonStar", "Polygone / Étoile", Menu::Render, Id::PolygonStar,
        {choiceP("type", "Type", {"Polygone", "Étoile"}, 1), intP("points", "Nombre de pointes", 3, 100, 5),
         intP("radius", "Rayon", 1, 200, 90, " %"), intP("inner", "Rayon intérieur", 1, 100, 40, " %"),
         intP("angle", "Angle", -180, 180, 0, "°"),
         intP("centerX", "Centre X", 0, 100, 50, " %"), intP("centerY", "Centre Y", 0, 100, 50, " %"),
         boolP("fill", "Remplir", true), colorP("color", "Couleur", "@secondary"),
         intP("outline", "Épaisseur du contour", 0, 200, 3, " px"), colorP("outlineColor", "Couleur du contour", "@primary"),
         boolP("round", "Angles arrondis", false)},
        polygonStar});
    list.push_back({"textFunFactory", "Fabrique de texte", Menu::Text, Id::TextFunFactory,
        {textP("text", "Texte", "Votre texte ici", true), fontP(), intP("size", "Taille du texte", 4, 1000, 72, " px"),
         boolP("bold", "Gras", true), boolP("italic", "Italique", false),
         choiceP("shape", "Forme", {"Droit", "Arc vers le haut", "Arc vers le bas", "Cercle", "Vague", "Spirale",
                 "Escalier", "Perspective", "Bombé", "Pincé", "Trapèze", "Incliné"}, 1),
         intP("amount", "Déformation", 0, 200, 50, " %"), intP("spacing", "Espacement des lettres", -50, 200, 0, " px"),
         intP("angle", "Angle", -180, 180, 0, "°"), boolP("fit", "Ajuster à la zone", false),
         intP("offsetX", "Décalage X", -2000, 2000, 0, " px"), intP("offsetY", "Décalage Y", -2000, 2000, 0, " px"),
         colorP("color", "Couleur", "@primary"), boolP("gradient", "Dégradé", false),
         colorP("color2", "Couleur 2", "@secondary"), intP("outline", "Épaisseur du contour", 0, 100, 0, " px"),
         colorP("outlineColor", "Couleur du contour", "@secondary")},
        textFunFactory});
}

} // namespace Pack
