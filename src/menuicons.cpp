#include "menuicons.h"
#include "theme.h"
#include "toolicons.h"
#include <QAction>
#include <QPainter>
#include <QPainterPath>
#include <QVariant>
#include <cmath>

namespace {

constexpr int kSize = 16;
constexpr char kIdProperty[] = "menuIconId";

using P = QPointF;
using R = QRectF;

// Paints on a 16x16 grid. Colours adapt to the scheme.
struct Glyph {
    QPainter &p;
    const bool dark = Theme::isDark();
    const QColor ink    = dark ? QColor(214, 218, 224) : QColor(70, 78, 90);
    const QColor paper  = dark ? QColor(84, 92, 106)   : QColor(250, 251, 253);
    const QColor pale   = dark ? QColor(70, 104, 146)  : QColor(178, 210, 238);
    const QColor blue   = dark ? QColor(104, 166, 240) : QColor(48, 112, 196);
    const QColor green  = dark ? QColor(98, 200, 110)  : QColor(48, 152, 66);
    const QColor red    = dark ? QColor(240, 112, 104) : QColor(208, 60, 54);
    const QColor yellow = dark ? QColor(250, 206, 88)  : QColor(238, 176, 34);
    const QColor violet = dark ? QColor(186, 146, 240) : QColor(134, 84, 200);

    void pen(const QColor &c, qreal w = 1.0, Qt::PenStyle style = Qt::SolidLine) {
        p.setPen(QPen(c, w, style, style == Qt::SolidLine ? Qt::RoundCap : Qt::FlatCap, Qt::RoundJoin));
        p.setBrush(Qt::NoBrush);
    }
    void fill(const QBrush &b) { p.setPen(Qt::NoPen); p.setBrush(b); }
    void both(const QColor &c, const QBrush &b, qreal w = 1.0) { pen(c, w); p.setBrush(b); }

    void line(qreal x1, qreal y1, qreal x2, qreal y2) { p.drawLine(P(x1, y1), P(x2, y2)); }
    void rect(qreal x, qreal y, qreal w, qreal h) { p.drawRect(R(x, y, w, h)); }
    void circle(qreal cx, qreal cy, qreal r) { p.drawEllipse(P(cx, cy), r, r); }
    void poly(const QPolygonF &pts) { p.drawPolygon(pts); }
    void curve(P a, P c1, P c2, P b) {
        QPainterPath path(a);
        path.cubicTo(c1, c2, b);
        p.drawPath(path);
    }

    // Filled arrow head at `tip`, pointing towards `deg` (0 = right, 90 = down).
    void head(P tip, qreal deg, const QColor &c, qreal s = 3.6) {
        p.save();
        p.translate(tip);
        p.rotate(deg);
        fill(c);
        poly({P(0, 0), P(-s, -s * 0.75), P(-s, s * 0.75)});
        p.restore();
    }
    void arrow(P from, P to, const QColor &c, qreal w = 1.4, qreal s = 3.6) {
        const qreal a = std::atan2(to.y() - from.y(), to.x() - from.x());
        pen(c, w);
        p.drawLine(from, to - P(std::cos(a), std::sin(a)) * (s * 0.7));
        head(to, a * 180.0 / M_PI, c, s);
    }

    void doc(qreal x, qreal y, qreal w, qreal h) {
        both(ink, paper);
        poly({P(x, y), P(x + w - 3, y), P(x + w, y + 3), P(x + w, y + h), P(x, y + h)});
        line(x + w - 3, y, x + w - 3, y + 3);
        line(x + w - 3, y + 3, x + w, y + 3);
    }
    void floppy() {
        both(blue.darker(130), blue);
        poly({P(1.5, 1.5), P(12, 1.5), P(14.5, 4), P(14.5, 14.5), P(1.5, 14.5)});
        fill(QColor(236, 241, 247));
        rect(4.5, 2, 6, 4);
        rect(4, 9, 8, 5);
        fill(blue.darker(150));
        rect(8.2, 2.7, 1.5, 2.6);
    }
    void folder() {
        both(yellow.darker(150), yellow);
        poly({P(1.5, 3.5), P(6, 3.5), P(7.5, 5), P(14.5, 5), P(14.5, 13.5), P(1.5, 13.5)});
        fill(yellow.lighter(125));
        rect(2, 7, 12, 6);
    }
    void clipboard() {
        both(ink, dark ? QColor(150, 112, 66) : QColor(222, 184, 130));
        p.drawRoundedRect(R(1.5, 2.5, 10, 12), 1, 1);
        both(ink, paper);
        rect(4.5, 1.5, 4, 2.5);
        fill(paper);
        rect(3.5, 5.5, 6, 7);
    }
    void picture(R r) {
        both(ink, pale);
        p.drawRect(r);
        p.save();
        p.setClipRect(r.adjusted(0.5, 0.5, -0.5, -0.5));
        fill(green);
        poly({r.bottomLeft(), P(r.left() + r.width() * 0.38, r.top() + r.height() * 0.42),
              P(r.left() + r.width() * 0.6, r.top() + r.height() * 0.72),
              P(r.left() + r.width() * 0.74, r.top() + r.height() * 0.56), r.bottomRight()});
        fill(yellow);
        circle(r.right() - r.width() * 0.24, r.top() + r.height() * 0.26, r.width() * 0.11);
        p.restore();
    }
    // One sheet of a layer stack, seen at an angle.
    void sheet(qreal cy, const QColor &c, qreal cx = 8, qreal hw = 6.5, qreal hh = 3) {
        both(ink, c);
        poly({P(cx - hw, cy), P(cx, cy - hh), P(cx + hw, cy), P(cx, cy + hh)});
    }
    void layers() { sheet(10.5, paper, 6.5, 5, 2.8); sheet(6.5, pale, 6.5, 5, 2.8); }
    void ants(R r, const QBrush &b = Qt::NoBrush) {
        fill(b);
        p.drawRect(r);
        p.setPen(QPen(ink, 1, Qt::CustomDashLine, Qt::FlatCap));
        QPen pn = p.pen();
        pn.setDashPattern({2, 1.5});
        p.setPen(pn);
        p.setBrush(Qt::NoBrush);
        p.drawRect(r);
    }
    void pencil(P tip, const QColor &c, qreal len = 8) {
        p.save();
        p.translate(tip);
        p.rotate(-45);
        both(ink, c, 0.8);
        poly({P(0, 0), P(2.4, -1.5), P(len, -1.5), P(len, 1.5), P(2.4, 1.5)});
        fill(ink);
        poly({P(0, 0), P(1.3, -0.8), P(1.3, 0.8)});
        p.restore();
    }
    void plus(qreal cx, qreal cy, const QColor &c, qreal r = 2.7) {
        pen(c, 2);
        line(cx - r, cy, cx + r, cy);
        line(cx, cy - r, cx, cy + r);
    }
    void cross(qreal cx, qreal cy, const QColor &c, qreal r = 2.3) {
        pen(c, 2);
        line(cx - r, cy - r, cx + r, cy + r);
        line(cx + r, cy - r, cx - r, cy + r);
    }
    void magnifier() {
        pen(ink, 2.4);
        line(10.5, 10.5, 14, 14);
        both(ink, dark ? QColor(60, 84, 112) : QColor(226, 240, 252), 1.3);
        circle(6.5, 6.5, 5);
    }
    void text(const QString &s, int px, const QColor &c) {
        QFont f("Sans");
        f.setPixelSize(px);
        f.setBold(true);
        p.setFont(f);
        p.setPen(c);
        p.drawText(R(-4, 0, 24, 16), Qt::AlignCenter, s);
    }
    // Arc with an arrow head at its end; angles as in head().
    void turn(P c, qreal r, qreal from, qreal sweep, const QColor &col, qreal w = 1.7) {
        pen(col, w);
        p.drawArc(R(c.x() - r, c.y() - r, 2 * r, 2 * r), qRound(-from * 16), qRound(-sweep * 16));
        const qreal end = (from + sweep) * M_PI / 180.0;
        const qreal dir = from + sweep + (sweep > 0 ? 90 : -90);
        const qreal d = dir * M_PI / 180.0;
        head(P(c.x() + r * std::cos(end), c.y() + r * std::sin(end)) + P(std::cos(d), std::sin(d)) * 2.4,
             dir, col, 4.4);
    }
    void flip(bool vertical) {
        p.save();
        if (vertical) { p.translate(16, 0); p.rotate(90); }
        both(blue, blue);
        poly({P(6, 3), P(6, 13), P(1.5, 13)});
        both(blue, paper);
        poly({P(10, 3), P(10, 13), P(14.5, 13)});
        pen(ink, 1, Qt::DashLine);
        line(8, 1, 8, 15);
        p.restore();
    }
    void soft(P c, qreal r, const QColor &col, qreal core = 0.15) {
        QRadialGradient g(c, r);
        QColor out = col;
        out.setAlpha(0);
        g.setColorAt(0, col);
        g.setColorAt(core, col);
        g.setColorAt(1, out);
        fill(g);
        circle(c.x(), c.y(), r);
    }
    void drop() {
        QPainterPath d(P(8, 1.5));
        d.cubicTo(P(9.5, 5), P(13, 7.5), P(13, 10.2));
        d.cubicTo(P(13, 13), P(10.8, 14.7), P(8, 14.7));
        d.cubicTo(P(5.2, 14.7), P(3, 13), P(3, 10.2));
        d.cubicTo(P(3, 7.5), P(6.5, 5), P(8, 1.5));
        both(blue.darker(125), blue);
        p.drawPath(d);
        pen(QColor(255, 255, 255, 190), 1.3);
        p.drawArc(R(5, 7, 6, 6), 190 * 16, 70 * 16);
    }
    void dots(int step, const QList<QColor> &cols) {
        int n = 0;
        for (int y = 2; y < 15; y += step)
            for (int x = 2; x < 15; x += step, ++n) {
                const int h = (x * 7 + y * 13 + x * y * 5) % 11;
                if (h < 3) continue;
                fill(cols[(h + n) % cols.size()]);
                rect(x + (h % 2) * 0.6, y + (h % 3) * 0.5, 1.7, 1.7);
            }
    }
    void star(P c, qreal r, const QColor &col) {
        QPolygonF s;
        for (int i = 0; i < 8; ++i) {
            const qreal a = i * M_PI / 4, k = i % 2 ? r * 0.32 : r;
            s << c + P(std::sin(a), -std::cos(a)) * k;
        }
        fill(col);
        poly(s);
    }
    void frame(const QBrush &b) { both(ink, b); rect(1.5, 1.5, 13, 13); }
    void bars(const QList<int> &heights, const QColor &c) {
        fill(c);
        for (int i = 0; i < heights.size(); ++i) rect(1.5 + i * 2.2, 11 - heights[i], 1.8, heights[i]);
    }
    void puzzle(const QColor &c) {
        QPainterPath a;
        a.addRect(R(2, 5.5, 9, 9));
        QPainterPath knobs;
        knobs.addEllipse(P(6.5, 4.4), 2.1, 2.1);
        knobs.addEllipse(P(12, 10), 2.1, 2.1);
        QPainterPath hole;
        hole.addEllipse(P(2.6, 10), 1.8, 1.8);
        both(c.darker(135), c);
        p.drawPath(a.united(knobs).subtracted(hole));
    }

    void draw(MenuIcons::Id id);
};

void Glyph::draw(MenuIcons::Id id) {
    using Id = MenuIcons::Id;
    const QColor black(28, 30, 34), white(250, 250, 250), grey(136, 142, 150);

    switch (id) {
    // ---- File ----
    case Id::Recent:
        folder();
        both(ink, paper);
        circle(11, 10.5, 4.3);
        pen(ink, 1.2);
        line(11, 8, 11, 10.5);
        line(11, 10.5, 13, 11.3);
        break;
    case Id::RecentFile:
        doc(3.5, 1.5, 9, 13);
        fill(pale);
        rect(5.5, 7, 5, 5);
        break;
    case Id::ClearList:
        pen(ink, 1.4);
        line(2, 3.5, 13, 3.5); line(2, 7, 9, 7); line(2, 10.5, 7, 10.5);
        cross(11.5, 11.5, red);
        break;
    case Id::Save: floppy(); break;
    case Id::SaveAs:
        floppy();
        pencil(P(6.5, 14.8), yellow, 10);
        break;
    case Id::CloseImage:
        picture(R(1.5, 2.5, 11, 9));
        cross(12, 12, red);
        break;
    case Id::Quit:
        both(ink, paper);
        rect(1.5, 1.5, 8, 13);
        arrow(P(5.5, 8), P(15, 8), red, 2, 4.4);
        break;

    // ---- Edit ----
    case Id::Undo:
    case Id::Redo:
        if (id == Id::Redo) { p.translate(16, 0); p.scale(-1, 1); }
        pen(blue, 2);
        curve(P(4, 5.5), P(11, 4.5), P(14.5, 7), P(12, 13.5));
        head(P(1, 5.7), 180, blue, 5.5);
        break;
    case Id::CopyMerged:
        doc(1.5, 1.5, 8, 10);
        sheet(12.2, paper, 10.5, 4.8, 2.4);
        sheet(9.5, pale, 10.5, 4.8, 2.4);
        break;
    case Id::PasteNewLayer:
        clipboard();
        sheet(12.2, paper, 10.5, 4.8, 2.4);
        sheet(9.5, pale, 10.5, 4.8, 2.4);
        break;
    case Id::PasteNewImage:
        clipboard();
        picture(R(6.5, 7.5, 8, 7));
        break;
    case Id::Delete:
        both(red.darker(125), red);
        poly({P(3.5, 5), P(12.5, 5), P(11.7, 14.5), P(4.3, 14.5)});
        pen(red.darker(125), 1.6);
        line(2.2, 3.7, 13.8, 3.7); line(6.3, 1.8, 9.7, 1.8);
        pen(white, 1);
        line(6.5, 7, 6.7, 12.5); line(9.5, 7, 9.3, 12.5);
        break;
    case Id::SelectAll: ants(R(1.5, 1.5, 13, 13), pale); break;
    case Id::InvertSelection:
        ants(R(1.5, 1.5, 13, 13), pale);
        both(ink, paper);
        rect(5, 5, 6, 6);
        break;
    case Id::ModifySelection:
        ants(R(1.5, 1.5, 11, 11), pale);
        pencil(P(6, 14.5), yellow, 10);
        break;
    case Id::Grow:
    case Id::Shrink:
        ants(id == Id::Grow ? R(5, 5, 6, 6) : R(1.5, 1.5, 13, 13), id == Id::Grow ? pale : QBrush());
        for (int i = 0; i < 4; ++i) {
            p.save();
            p.translate(8, 8);
            p.rotate(45 + i * 90);
            if (id == Id::Grow) arrow(P(4.5, 0), P(9.8, 0), blue, 1.4, 3.8);
            else                arrow(P(7.5, 0), P(1.8, 0), blue, 1.4, 3.6);
            p.restore();
        }
        break;
    case Id::Feather:
        soft(P(8, 8), 6.5, blue, 0.3);
        ants(R(1.5, 1.5, 13, 13));
        break;

    // ---- View ----
    case Id::ZoomIn:
    case Id::ZoomOut:
        magnifier();
        pen(blue, 1.7);
        line(4, 6.5, 9, 6.5);
        if (id == Id::ZoomIn) line(6.5, 4, 6.5, 9);
        break;
    case Id::ZoomFit:
        picture(R(4.5, 5, 7, 6));
        pen(blue, 1.6);
        for (int i = 0; i < 4; ++i) {
            const qreal x = i % 2 ? 14.5 : 1.5, y = i / 2 ? 14 : 2, dx = i % 2 ? -3 : 3, dy = i / 2 ? -3 : 3;
            line(x, y, x + dx, y);
            line(x, y, x, y + dy);
        }
        break;
    case Id::ZoomSelection:
        magnifier();
        ants(R(4, 4.5, 5, 4), pale);
        break;
    case Id::ActualSize:
        both(ink, paper);
        p.drawRoundedRect(R(0.5, 2.5, 15, 11), 1.5, 1.5);
        text("1:1", 8, blue);
        break;
    case Id::Units:
        both(ink, dark ? QColor(150, 128, 60) : QColor(250, 232, 160));
        poly({P(1.5, 1.5), P(14.5, 14.5), P(1.5, 14.5)});
        both(ink, paper);
        poly({P(4.5, 8.5), P(7.5, 11.5), P(4.5, 11.5)});
        break;
    case Id::Pixels: text("px", 11, blue); break;
    case Id::Inches: text("in", 11, blue); break;
    case Id::Centimeters: text("cm", 9, blue); break;

    // ---- Image ----
    case Id::Resize:
        picture(R(1.5, 6.5, 8, 8));
        arrow(P(8, 8), P(14.8, 1.2), blue, 1.7, 5);
        break;
    case Id::CanvasSize:
        ants(R(1.5, 1.5, 13, 13));
        picture(R(4.5, 4.5, 7, 7));
        break;
    case Id::RotateCw:  turn(P(8, 8.5), 5.3, 180, 250, blue); break;
    case Id::RotateCcw: turn(P(8, 8.5), 5.3, 0, -250, blue); break;
    case Id::Rotate180:
        turn(P(8, 8), 5.6, 190, 125, blue);
        turn(P(8, 8), 5.6, 10, 125, blue);
        break;
    case Id::FlipHorizontal: flip(false); break;
    case Id::FlipVertical: flip(true); break;
    case Id::Flatten:
        sheet(12, pale, 8, 6.5, 2.6);
        arrow(P(8, 1), P(8, 9.5), blue, 1.8, 4.6);
        break;

    // ---- Layers ----
    case Id::AddLayer:    layers(); plus(12.2, 12.2, green); break;
    case Id::DeleteLayer: layers(); cross(12.2, 12.2, red); break;
    case Id::DuplicateLayer:
        both(ink, paper);
        rect(1.5, 1.5, 9, 9);
        both(ink, pale);
        rect(5.5, 5.5, 9, 9);
        break;
    case Id::MergeDown:
        sheet(12, paper, 8, 6.5, 2.6);
        sheet(4, pale, 8, 6.5, 2.6);
        arrow(P(8, 4), P(8, 12.5), blue, 1.8, 4.4);
        break;
    case Id::ImportLayer:
        folder();
        sheet(12.2, paper, 10.5, 4.8, 2.4);
        sheet(9.5, pale, 10.5, 4.8, 2.4);
        break;
    case Id::LayerUp:   layers(); arrow(P(13, 14.5), P(13, 6), blue, 1.8, 4.4); break;
    case Id::LayerDown: layers(); arrow(P(13, 6.5), P(13, 15), blue, 1.8, 4.4); break;
    case Id::FlipLayer:
        sheet(5.5, pale, 8, 6.5, 2.8);
        arrow(P(8, 12.5), P(1.5, 12.5), blue, 1.6, 4);
        arrow(P(8, 12.5), P(14.5, 12.5), blue, 1.6, 4);
        break;
    case Id::RotateZoomLayer:
        turn(P(8, 8), 6, 200, 270, blue, 1.5);
        sheet(8, pale, 8, 3.8, 2);
        break;
    case Id::LayerProperties:
        layers();
        pencil(P(7.5, 14.8), yellow, 9);
        break;
    case Id::LayerVisibility: {
        QPainterPath eye(P(1, 8));
        eye.quadTo(P(8, 0.5), P(15, 8));
        eye.quadTo(P(8, 15.5), P(1, 8));
        both(ink, dark ? QColor(236, 240, 245) : white, 1.2);
        p.drawPath(eye);
        fill(blue);
        circle(8, 8, 2.9);
        fill(black);
        circle(8, 8, 1.3);
        break;
    }

    // ---- Adjustments ----
    case Id::Levels:
        bars({2, 5, 8, 9, 6, 3}, ink);
        fill(black);  poly({P(2.5, 12), P(4.5, 15), P(0.5, 15)});
        fill(grey);   poly({P(8, 12), P(10, 15), P(6, 15)});
        both(ink, white, 0.7); poly({P(13.5, 12), P(15.3, 15), P(11.7, 15)});
        break;
    case Id::AutoLevel:
        p.translate(0, 3.5);
        bars({2, 4, 6, 8, 5, 3}, ink);
        p.translate(0, -3.5);
        star(P(12, 4.2), 4, yellow);
        break;
    case Id::BrightnessContrast:
        pen(yellow, 1.5);
        for (int i = 0; i < 8; ++i) {
            const qreal a = i * M_PI / 4;
            line(8 + 5.6 * std::cos(a), 8 + 5.6 * std::sin(a), 8 + 7 * std::cos(a), 8 + 7 * std::sin(a));
        }
        fill(black);
        circle(8, 8, 3.8);
        fill(yellow);
        p.drawPie(R(4.2, 4.2, 7.6, 7.6), 90 * 16, 180 * 16);
        pen(yellow, 1);
        circle(8, 8, 3.8);
        break;
    case Id::HueSaturation: {
        QConicalGradient g(P(8, 8), 90);
        for (int i = 0; i <= 6; ++i) g.setColorAt(i / 6.0, QColor::fromHsv((i % 6) * 60, 210, 240));
        both(ink, g);
        circle(8, 8, 6.5);
        both(ink, paper);
        circle(8, 8, 2.3);
        break;
    }
    case Id::Curves:
        frame(paper);
        pen(grey, 0.6);
        line(1.5, 8, 14.5, 8); line(8, 1.5, 8, 14.5);
        pen(blue, 1.7);
        curve(P(2, 14), P(9, 13), P(7, 3), P(14, 2));
        break;
    case Id::InvertColors:
        both(ink, white);
        circle(8, 8, 6.5);
        fill(black);
        p.drawPie(R(1.5, 1.5, 13, 13), 90 * 16, -180 * 16);
        p.drawPie(R(5, 5, 6, 6), 90 * 16, 180 * 16);
        fill(white);
        p.drawPie(R(5, 5, 6, 6), 90 * 16, -180 * 16);
        pen(ink);
        circle(8, 8, 6.5);
        break;
    case Id::Sepia:
        both(QColor(122, 82, 44), QColor(240, 214, 170));
        rect(1.5, 2.5, 13, 11);
        fill(QColor(160, 108, 58));
        poly({P(2, 13), P(6.5, 7), P(9.5, 10.5), P(11.3, 8.8), P(14, 13)});
        circle(11, 5.6, 1.4);
        break;
    case Id::Posterize:
        for (int i = 0; i < 4; ++i) {
            fill(QColor::fromHsv(212, 235 - i * 60, 120 + i * 42));
            rect(1.5 + i * 3.25, 1.5, 3.25, 13);
        }
        pen(ink);
        rect(1.5, 1.5, 13, 13);
        break;
    case Id::BlackAndWhite: {
        QLinearGradient g(1.5, 0, 14.5, 0);
        g.setColorAt(0, Qt::black);
        g.setColorAt(1, Qt::white);
        frame(g);
        break;
    }
    case Id::Threshold:
        frame(white);
        fill(black);
        poly({P(2, 14), P(2, 9), P(6, 9), P(6, 5.5), P(10, 5.5), P(10, 11), P(14, 11), P(14, 14)});
        break;
    case Id::ColorBalance: {
        const QColor c[] = {red, green, blue};
        const qreal knob[] = {10.5, 5, 8.5};
        for (int i = 0; i < 3; ++i) {
            const qreal y = 3 + i * 5;
            pen(c[i], 1.5);
            line(1.5, y, 14.5, y);
            both(ink, c[i]);
            circle(knob[i], y, 1.9);
        }
        break;
    }
    case Id::Exposure:
        frame(white);
        fill(black);
        poly({P(14.5, 1.5), P(14.5, 14.5), P(1.5, 14.5)});
        pen(black, 1.4);
        line(3.2, 5.3, 7.2, 5.3); line(5.2, 3.3, 5.2, 7.3);
        pen(white, 1.4);
        line(8.8, 11.3, 12.6, 11.3);
        pen(ink);
        rect(1.5, 1.5, 13, 13);
        break;
    case Id::HighlightsShadows: {
        QRadialGradient g(P(5.5, 5), 10);
        g.setColorAt(0, white);
        g.setColorAt(0.45, grey);
        g.setColorAt(1, black);
        both(ink, g);
        circle(8, 8, 6.5);
        break;
    }
    case Id::TemperatureTint:
        both(ink, white);
        p.drawRoundedRect(R(4, 1.5, 4, 10), 2, 2);
        both(ink, red);
        circle(6, 12, 2.7);
        fill(red);
        rect(5.2, 5, 1.7, 6);
        pen(red, 1.4);    line(11, 3.5, 14, 3.5);
        pen(yellow, 1.4); line(11, 6.5, 14, 6.5);
        pen(blue, 1.4);   line(11, 9.5, 14, 9.5);
        break;
    case Id::InvertAlpha:
        fill(white);
        rect(1.5, 1.5, 13, 13);
        fill(grey);
        for (int y = 0; y < 4; ++y)
            for (int x = y % 2; x < 4; x += 2) rect(1.5 + x * 3.25, 1.5 + y * 3.25, 3.25, 3.25);
        fill(blue);
        poly({P(1.5, 1.5), P(14.5, 1.5), P(1.5, 14.5)});
        pen(ink);
        rect(1.5, 1.5, 13, 13);
        break;

    // ---- Effects ----
    case Id::RepeatEffect:
        turn(P(8, 8.5), 5.5, -60, 285, green);
        star(P(8, 8.5), 3.4, yellow);
        break;

    case Id::Artistic:
        both(ink, dark ? QColor(150, 112, 66) : QColor(232, 200, 150));
        p.drawEllipse(R(1.5, 2.5, 13, 11));
        fill(red);    circle(5, 6, 1.4);
        fill(yellow); circle(8.5, 4.9, 1.4);
        fill(green);  circle(11.8, 7, 1.4);
        fill(blue);   circle(4.8, 9.8, 1.4);
        both(ink, paper, 0.8);
        circle(9.5, 10.3, 1.6);
        break;
    case Id::InkSketch:
        both(ink, grey);
        poly({P(2, 14), P(3.8, 7), P(8, 4), P(12, 8), P(9, 12.2)});
        both(ink, blue);
        poly({P(8, 4), P(10.3, 1.7), P(14.3, 5.7), P(12, 8)});
        pen(black, 1);
        line(2, 14, 7, 9);
        break;
    case Id::Fragment:
        for (int i = 0; i < 4; ++i) {
            QColor c = i % 3 ? blue : violet;
            c.setAlpha(120);
            both(ink, c, 0.7);
            rect(i % 2 ? 6.5 : 1.5, i / 2 ? 6.5 : 1.5, 8, 8);
        }
        break;
    case Id::GaussianBlur: soft(P(8, 8), 7.8, blue); break;
    case Id::MotionBlur:
        for (int i = 0; i < 4; ++i) {
            QLinearGradient g(1, 0, 11, 0);
            QColor c = blue;
            c.setAlpha(20);
            g.setColorAt(0, c);
            g.setColorAt(1, blue);
            fill(g);
            rect(i % 2 ? 1 : 3, 4 + i * 2.2, 9, 1.3);
        }
        fill(blue);
        circle(11, 8, 4);
        break;
    case Id::RadialBlur:
        for (int i = 0; i < 3; ++i) {
            QColor c = blue;
            c.setAlpha(255 - i * 55);
            pen(c, 1.5);
            const qreal r = 2 + i * 2.4;
            p.drawArc(R(8 - r, 8 - r, 2 * r, 2 * r), (20 + i * 35) * 16, 130 * 16);
            p.drawArc(R(8 - r, 8 - r, 2 * r, 2 * r), (200 + i * 35) * 16, 130 * 16);
        }
        break;
    case Id::SurfaceBlur:
        p.save();
        p.setClipRect(R(2, 2, 12, 12));
        soft(P(8, 8), 9, blue);
        p.restore();
        pen(ink, 1.3);
        rect(1.5, 1.5, 13, 13);
        break;
    case Id::Blurs: drop(); break;
    case Id::Blur:
        soft(P(5.5, 8), 5, blue, 0.3);
        soft(P(10.5, 8), 5, violet, 0.3);
        break;
    case Id::ZoomBlur:
        for (int i = 0; i < 12; ++i) {
            const qreal a = i * M_PI / 6, r1 = i % 2 ? 4.5 : 3;
            pen(i % 2 ? pale : blue, 1.4);
            line(8 + r1 * std::cos(a), 8 + r1 * std::sin(a), 8 + 7 * std::cos(a), 8 + 7 * std::sin(a));
        }
        fill(blue);
        circle(8, 8, 1.4);
        break;

    case Id::Distort:
        pen(violet, 1.3);
        for (int i = 0; i < 3; ++i) {
            const qreal o = 3 + i * 5;
            curve(P(1.5, o), P(6, o - 3), P(10, o + 3), P(14.5, o));
            curve(P(o, 1.5), P(o - 3, 6), P(o + 3, 10), P(o, 14.5));
        }
        break;
    case Id::Bulge:
        both(violet, paper, 1.2);
        circle(8, 8, 6.5);
        p.drawEllipse(P(8, 8), 3, 6.5);
        p.drawEllipse(P(8, 8), 6.5, 3);
        break;
    case Id::Crystalize:
        both(violet.darker(130), violet);
        poly({P(8, 1), P(14, 5), P(8, 7)});
        p.setBrush(violet.lighter(135));
        poly({P(8, 1), P(2, 5), P(8, 7)});
        p.setBrush(pale);
        poly({P(2, 5), P(8, 7), P(8, 15), P(3, 11)});
        p.setBrush(violet.darker(115));
        poly({P(14, 5), P(8, 7), P(8, 15), P(13, 11)});
        break;
    case Id::Dents:
        both(violet.darker(130), violet.lighter(130));
        {
            QPainterPath d(P(1.5, 3));
            d.lineTo(5, 3);
            d.cubicTo(P(5, 9), P(11, 9), P(11, 3));
            d.lineTo(14.5, 3);
            d.lineTo(14.5, 13.5);
            d.lineTo(1.5, 13.5);
            d.closeSubpath();
            p.drawPath(d);
        }
        break;
    case Id::FrostedGlass:
        frame(pale);
        pen(white, 1.3);
        for (int i = 0; i < 3; ++i) {
            p.save();
            p.translate(8, 8);
            p.rotate(i * 60);
            line(-4.8, 0, 4.8, 0);
            line(3, 0, 4.2, -1.5); line(3, 0, 4.2, 1.5);
            line(-3, 0, -4.2, -1.5); line(-3, 0, -4.2, 1.5);
            p.restore();
        }
        break;
    case Id::Pixelate: {
        const int v[] = {0, 1, 1, 0, 1, 3, 2, 1, 1, 2, 3, 1, 0, 1, 1, 0};
        for (int i = 0; i < 16; ++i) {
            fill(QColor::fromHsv(268, 40 + v[i] * 45, 245 - v[i] * 28));
            rect(1 + (i % 4) * 3.5, 1 + (i / 4) * 3.5, 3.5, 3.5);
        }
        break;
    }
    case Id::PolarInversion:
        pen(violet, 1.4);
        circle(8, 8, 3);
        for (int i = 0; i < 4; ++i) {
            p.save();
            p.translate(8, 8);
            p.rotate(i * 90);
            arrow(P(3.5, 0), P(7.8, 0), violet, 1.3, 3.4);
            p.restore();
        }
        break;
    case Id::TileReflection:
        for (int i = 0; i < 4; ++i) {
            p.save();
            p.translate(8, 8);
            p.scale(i % 2 ? -1 : 1, i / 2 ? -1 : 1);
            both(violet, paper, 0.9);
            rect(0.8, 0.8, 5.8, 5.8);
            fill(violet);
            poly({P(0.8, 0.8), P(6.6, 0.8), P(0.8, 6.6)});
            p.restore();
        }
        break;
    case Id::Twist: {
        QPainterPath s(P(8, 8));
        for (int i = 1; i <= 80; ++i) {
            const qreal a = i * 0.17, r = i * 0.085;
            s.lineTo(8 + r * std::cos(a), 8 + r * std::sin(a));
        }
        pen(violet, 1.5);
        p.drawPath(s);
        break;
    }

    case Id::Noise: dots(3, {ink}); break;
    case Id::AddNoise:
        dots(3, {red, green, blue});
        fill(dark ? QColor(51, 51, 51) : white);
        circle(12, 12, 4);
        plus(12, 12, green);
        break;
    case Id::Median:
        bars({3, 7, 5, 9, 4, 6}, grey);
        pen(red, 1.5);
        line(1, 5.5, 15, 5.5);
        pen(ink);
        line(1, 12.5, 15, 12.5);
        break;
    case Id::Quantize: {
        const QColor c[] = {red, yellow, green, blue};
        for (int i = 0; i < 4; ++i) {
            both(ink, c[i], 0.8);
            rect(i % 2 ? 8.5 : 1.5, i / 2 ? 8.5 : 1.5, 6, 6);
        }
        break;
    }
    case Id::ReduceNoise:
        p.save();
        p.setClipRect(R(0, 0, 8, 16));
        dots(3, {ink});
        p.restore();
        fill(pale);
        rect(8, 1.5, 6.5, 13);
        pen(ink);
        line(8, 1, 8, 15);
        break;

    case Id::Object:
        both(ink, pale);
        poly({P(8, 1.5), P(14, 4.5), P(8, 7.5), P(2, 4.5)});
        p.setBrush(blue);
        poly({P(2, 4.5), P(8, 7.5), P(8, 14.5), P(2, 11.5)});
        p.setBrush(blue.darker(135));
        poly({P(14, 4.5), P(8, 7.5), P(8, 14.5), P(14, 11.5)});
        break;
    case Id::DropShadow:
        fill(dark ? QColor(0, 0, 0, 170) : QColor(0, 0, 0, 95));
        rect(5, 5, 10, 10);
        both(ink, pale);
        rect(1.5, 1.5, 9.5, 9.5);
        break;

    case Id::Photo:
        both(ink, grey);
        p.drawRoundedRect(R(1, 4.5, 14, 9), 1.5, 1.5);
        rect(5, 2.5, 5, 2);
        both(ink, pale, 1.2);
        circle(8, 9, 3);
        break;
    case Id::Glow:
        soft(P(8, 8), 8, yellow, 0.25);
        fill(QColor(255, 250, 220));
        circle(8, 8, 2.6);
        break;
    case Id::RedEye: {
        QPainterPath eye(P(1, 8));
        eye.quadTo(P(8, 0.5), P(15, 8));
        eye.quadTo(P(8, 15.5), P(1, 8));
        both(ink, white, 1.2);
        p.drawPath(eye);
        fill(QColor(225, 40, 40));
        circle(8, 8, 3);
        fill(white);
        circle(9, 7, 0.9);
        break;
    }
    case Id::Sharpen:
        both(ink, pale);
        poly({P(8, 1.5), P(8, 14), P(1.5, 14)});
        p.setBrush(blue);
        poly({P(8, 1.5), P(14.5, 14), P(8, 14)});
        break;
    case Id::SoftenPortrait:
        soft(P(8, 8), 8, yellow, 0.4);
        both(QColor(150, 100, 70), QColor(246, 208, 176));
        circle(8, 5.8, 3.2);
        both(blue.darker(125), blue);
        p.drawChord(R(2.5, 10, 11, 10), 0, 180 * 16);
        break;
    case Id::Vignette: {
        QRadialGradient g(P(8, 8), 8.5);
        g.setColorAt(0, white);
        g.setColorAt(0.45, QColor(215, 220, 228));
        g.setColorAt(1, black);
        frame(g);
        break;
    }

    case Id::Render:
        frame(dark ? QColor(48, 58, 84) : QColor(58, 72, 108));
        star(P(6.5, 8.5), 5, yellow);
        star(P(11.8, 4.5), 2.6, white);
        break;
    case Id::Clouds: {
        QPainterPath c;
        c.setFillRule(Qt::WindingFill);
        c.addEllipse(P(4.7, 9.8), 3.2, 3);
        c.addEllipse(P(8, 7), 3.8, 3.8);
        c.addEllipse(P(11.6, 9.6), 3, 3.1);
        c.addRect(R(4.7, 9, 7, 3.7));
        both(blue, dark ? QColor(210, 226, 244) : QColor(232, 242, 252), 1.1);
        p.drawPath(c.simplified());
        break;
    }
    case Id::JuliaFractal:
    case Id::MandelbrotFractal: {
        // The real sets, sampled on a fine grid.
        const bool julia = id == Id::JuliaFractal;
        for (int py = 0; py < 32; ++py)
            for (int px = 0; px < 32; ++px) {
                qreal x = julia ? (px - 15.5) / 10.5 : (px - 21.5) / 11.5;
                qreal y = julia ? (py - 15.5) / 10.5 : (py - 15.5) / 11.5;
                const qreal cx = julia ? -0.75 : x, cy = julia ? 0.11 : y;
                if (!julia) x = y = 0;
                int n = 0;
                for (; n < 30 && x * x + y * y < 4; ++n) {
                    const qreal t = x * x - y * y + cx;
                    y = 2 * x * y + cy;
                    x = t;
                }
                if (n < 5) continue;
                fill(n >= 30 ? (julia ? violet : blue) : n > 9 ? yellow : pale);
                p.setRenderHint(QPainter::Antialiasing, false);
                rect(px * 0.5, py * 0.5, 0.5, 0.5);
            }
        break;
    }
    case Id::Turbulence:
        for (int i = 0; i < 3; ++i) {
            pen(i == 1 ? violet : blue, 1.6);
            const qreal y = 4 + i * 4;
            curve(P(1.5, y), P(5, y - 5), P(7, y + 5), P(9.5, y));
            curve(P(9.5, y), P(11, y - 3), P(13, y - 2), P(14.5, y));
        }
        break;

    case Id::Stylize:
        pen(ink, 2.4);
        line(2, 14, 9.5, 6.5);
        star(P(11, 5), 4.6, yellow);
        star(P(4, 4), 2.4, violet);
        break;
    case Id::EdgeDetect:
        frame(black);
        pen(white, 1.2);
        p.drawPolyline(QPolygonF({P(2.5, 12), P(6, 6.5), P(9, 10.5), P(11, 8.5), P(13.5, 12)}));
        circle(11, 4.8, 1.4);
        break;
    case Id::Emboss:
        frame(grey);
        pen(black, 1.8);
        line(5.3, 11.7, 11.7, 11.7); line(11.7, 5.3, 11.7, 11.7);
        pen(white, 1.8);
        line(4.3, 4.3, 11, 4.3); line(4.3, 4.3, 4.3, 11);
        break;
    case Id::Morphology:
        fill(pale);
        circle(8, 8, 7);
        fill(blue);
        circle(8, 8, 3.6);
        pen(ink, 1, Qt::DashLine);
        circle(8, 8, 6.5);
        break;
    case Id::Outline: {
        QPolygonF s;
        for (int i = 0; i < 10; ++i) {
            const qreal a = i * M_PI / 5, r = i % 2 ? 3 : 6.8;
            s << P(8 + r * std::sin(a), 8.6 - r * std::cos(a));
        }
        pen(red, 1.7);
        poly(s);
        break;
    }
    case Id::Relief:
        fill(grey.lighter(125));
        poly({P(1, 14), P(6, 3), P(8.5, 14)});
        poly({P(7, 14), P(11, 6.5), P(12.3, 14)});
        fill(dark ? QColor(96, 102, 112) : QColor(76, 82, 92));
        poly({P(6, 3), P(11, 14), P(8, 14)});
        poly({P(11, 6.5), P(15, 14), P(12, 14)});
        break;

    // ---- Extended effects ----
    case Id::BlackWhitePlus:
        both(ink, white); circle(7, 8, 5.5);
        fill(black); p.drawPie(R(1.5, 2.5, 11, 11), 90 * 16, 180 * 16);
        plus(13, 13, green, 2);
        break;
    case Id::ColorBalancePlus:
        for (int i = 0; i < 3; ++i) {
            pen(QList<QColor>{red, green, blue}[i], 1.8);
            line(1.5, 3 + i * 4, 11, 3 + i * 4);
            fill(ink); circle(4 + (i * 5) % 8, 3 + i * 4, 1.6);
        }
        plus(13, 13, green, 2);
        break;
    case Id::CombinedAdjustments:
        for (int i = 0; i < 4; ++i) {
            pen(ink, 1.2); line(2.5 + i * 3.7, 1.5, 2.5 + i * 3.7, 14.5);
            fill(QList<QColor>{red, yellow, green, blue}[i]);
            circle(2.5 + i * 3.7, 4 + (i * 5) % 9, 1.8);
        }
        break;
    case Id::Transparency:
        for (int i = 0; i < 16; ++i) { fill((i + i / 4) % 2 ? grey : white); rect(1 + i % 4 * 3.5, 1 + i / 4 * 3.5, 3.5, 3.5); }
        { QLinearGradient g(1, 0, 15, 0); QColor c = blue; g.setColorAt(0, c); c.setAlpha(0); g.setColorAt(1, c); fill(g); rect(1, 1, 14, 14); }
        break;
    case Id::HueSaturationPlus: {
        QConicalGradient g(P(7.5, 7.5), 0);
        for (int i = 0; i <= 6; ++i) g.setColorAt(i / 6.0, QColor::fromHsv(i % 6 * 60, 220, 240));
        fill(g); circle(7.5, 7.5, 6.5);
        fill(paper); circle(7.5, 7.5, 2.5);
        plus(13, 13, ink, 2);
        break;
    }
    case Id::Dream:
        soft(P(8, 8), 8, violet, 0.2);
        star(P(8, 8), 5, white);
        break;
    case Id::OilPaintPlus:
        pencil(P(2, 14), red, 12);
        fill(blue); circle(3.5, 4, 2.2);
        plus(13, 13, green, 2);
        break;
    case Id::Pastel:
        for (int i = 0; i < 3; ++i) { pen(QList<QColor>{red, yellow, blue}[i].lighter(125), 3); line(2.5 + i * 4, 13.5, 5.5 + i * 4, 2.5); }
        break;
    case Id::GaussianBlurPlus:
        soft(P(7, 7), 7, blue);
        plus(13, 13, green, 2);
        break;
    case Id::ColorEffects:
        fill(red); circle(8, 5, 3.6); fill(green); circle(5, 10.5, 3.6); fill(blue); circle(11, 10.5, 3.6);
        break;
    case Id::ComplementaryColors:
        fill(QColor(240, 140, 40)); p.drawPie(R(1.5, 1.5, 13, 13), 45 * 16, 180 * 16);
        fill(QColor(40, 120, 220)); p.drawPie(R(1.5, 1.5, 13, 13), 225 * 16, 180 * 16);
        break;
    case Id::Fill:
        both(ink, blue); rect(2, 2, 12, 12);
        fill(pale); rect(5, 5, 6, 6);
        break;
    case Id::FillClipboard:
        clipboard();
        p.setPen(Qt::NoPen); p.setBrush(blue); rect(3.5, 5.5, 6, 7);
        drop();
        break;
    case Id::FillFile:
        folder(); picture(R(5.5, 6.5, 9, 7.5));
        break;
    case Id::ApplyAlphaMask:
        both(ink, black); rect(1.5, 1.5, 13, 13);
        fill(white); circle(8, 8, 4.5);
        break;
    case Id::PasteAlpha:
        clipboard();
        both(ink, black); rect(7, 7, 8, 8); fill(white); circle(11, 11, 2.6);
        break;
    case Id::AlphaToGray:
    case Id::GrayToAlpha: {
        const bool toGray = id == Id::AlphaToGray;
        both(ink, white); rect(toGray ? 1 : 9.5, 5, 5.5, 6);
        fill(grey); rect(toGray ? 1.5 : 10, 5.5, 2.5, 2.5); rect(toGray ? 4 : 12.5, 8, 2, 2.5);
        both(ink, grey); rect(toGray ? 9.5 : 1, 5, 5.5, 6);
        arrow(P(6, 2.8), P(11, 2.8), blue, 1.2, 3);
        break;
    }
    case Id::BevelObject:
    case Id::BevelSelection: {
        const qreal o = 1.5, e = 14.5, i = 4.5, j = 11.5;
        fill(white); poly({P(o, o), P(e, o), P(j, i), P(i, i), P(i, j), P(o, e)});
        fill(ink); poly({P(e, e), P(e, o), P(j, i), P(j, j), P(i, j), P(o, e)});
        fill(blue); rect(i, i, 7, 7);
        if (id == Id::BevelSelection) ants(R(o, o, 13, 13)); else { pen(ink); rect(o, o, 13, 13); }
        break;
    }
    case Id::FeatherObject:
        soft(P(8, 8), 7.5, blue, 0.45);
        break;
    case Id::FeatherSelectionEdge:
        soft(P(8, 8), 7.5, green, 0.35); ants(R(1.5, 1.5, 13, 13));
        break;
    case Id::InnerShadowObject:
    case Id::InnerShadowSelection:
        fill(pale); rect(1.5, 1.5, 13, 13);
        fill(QColor(0, 0, 0, 130)); poly({P(1.5, 1.5), P(14.5, 1.5), P(14.5, 5), P(5, 5), P(5, 14.5), P(1.5, 14.5)});
        if (id == Id::InnerShadowSelection) ants(R(1.5, 1.5, 13, 13)); else { pen(ink); rect(1.5, 1.5, 13, 13); }
        break;
    case Id::OutlineObject:
        both(red, pale, 2.4); circle(8, 8, 5.8);
        break;
    case Id::OutlineSelection:
        both(red, pale, 2); rect(3.5, 3.5, 9, 9); ants(R(1, 1, 14, 14));
        break;
    case Id::BlurSelectionEdge:
        soft(P(8, 8), 6, violet, 0.1); ants(R(2.5, 2.5, 11, 11));
        break;
    case Id::DropShadowPlus:
        soft(P(9, 9.5), 6.5, black, 0.5);
        both(ink, blue); circle(6, 6, 4.5);
        plus(13, 13, green, 2);
        break;
    case Id::LevelHorizon:
        fill(pale); rect(1, 2, 14, 12);
        fill(green); poly({P(1, 11), P(15, 6), P(15, 14), P(1, 14)});
        pen(red, 1.3); line(1, 9, 15, 9);
        break;
    case Id::MemeMaker:
        picture(R(1, 1.5, 14, 13));
        pen(white, 2.4); line(4, 4, 12, 4); line(4, 12, 12, 12);
        pen(black, 1); line(4, 4, 12, 4); line(4, 12, 12, 12);
        break;
    case Id::PhotoAdjustments:
        picture(R(1, 1.5, 14, 8));
        pen(ink, 1.2); line(1.5, 13, 14.5, 13);
        fill(blue); circle(10, 13, 2);
        break;
    case Id::RemoveDust:
        picture(R(1, 3, 13, 11));
        cross(11.5, 4.5, red, 2.5);
        break;
    case Id::VignettePlus: {
        QRadialGradient g(P(7, 7), 8);
        g.setColorAt(0.3, white); g.setColorAt(1, violet.darker(180));
        frame(g); plus(12.5, 12.5, green, 2);
        break;
    }
    case Id::SharpenClassic:
        both(ink, blue); poly({P(8, 1.5), P(14.5, 8), P(8, 14.5), P(1.5, 8)});
        fill(pale); poly({P(8, 1.5), P(8, 14.5), P(1.5, 8)});
        break;
    case Id::SharpenLandscape:
        both(ink, green); poly({P(1, 13.5), P(6, 4), P(9, 9), P(11, 6.5), P(15, 13.5)});
        fill(yellow); circle(12, 3.5, 2);
        break;
    case Id::SeamCarving:
        picture(R(1.5, 2.5, 13, 11));
        pen(red, 1.6); curve(P(8, 1), P(4, 6), P(12, 9), P(8, 15));
        break;
    case Id::Calendar:
        both(ink, paper); rect(1.5, 2.5, 13, 12);
        fill(red); rect(2, 3, 12, 3);
        fill(ink); for (int i = 0; i < 6; ++i) rect(3.5 + i % 3 * 3.6, 8 + i / 3 * 3, 1.8, 1.6);
        break;
    case Id::Flames: {
        QPainterPath f(P(8, 1));
        f.cubicTo(P(9, 5), P(14, 7), P(13, 11)); f.cubicTo(P(12, 15.5), P(4, 15.5), P(3, 11));
        f.cubicTo(P(2.5, 8), P(6, 6), P(8, 1));
        fill(red); p.drawPath(f);
        fill(yellow); p.drawEllipse(P(8, 11.5), 2.4, 3);
        break;
    }
    case Id::Chart:
        fill(blue); rect(3, 8, 3, 6); fill(green); rect(7, 3, 3, 11); fill(yellow); rect(11, 6, 3, 8);
        pen(ink, 1.2); line(1.5, 1.5, 1.5, 14.5); line(1.5, 14.5, 15, 14.5);
        break;
    case Id::Dimensions:
        pen(ink, 1.2); line(1.5, 3, 1.5, 13); line(14.5, 3, 14.5, 13);
        arrow(P(8, 8), P(2, 8), blue, 1.3, 3.4); arrow(P(8, 8), P(14, 8), blue, 1.3, 3.4);
        break;
    case Id::Gradients: {
        QLinearGradient g(1, 1, 15, 15);
        g.setColorAt(0, yellow); g.setColorAt(0.5, red); g.setColorAt(1, blue);
        frame(g);
        break;
    }
    case Id::GridCheckerboard:
        for (int i = 0; i < 16; ++i) { fill((i + i / 4) % 2 ? ink : paper); rect(1 + i % 4 * 3.5, 1 + i / 4 * 3.5, 3.5, 3.5); }
        break;
    case Id::PolygonStar: {
        QPolygonF s;
        for (int i = 0; i < 6; ++i) s << P(8 + 7 * std::sin(i * M_PI / 3), 8 - 7 * std::cos(i * M_PI / 3));
        both(blue, pale, 1.2); poly(s);
        star(P(8, 8), 4.5, yellow);
        break;
    }
    case Id::SelectionEffects:
        ants(R(1.5, 1.5, 11, 11)); star(P(11, 11), 4.5, yellow);
        break;
    case Id::EdgeDetectClassic:
        frame(white); pen(black, 1.2); circle(6.5, 8, 3.2); rect(8, 4.5, 4.5, 6);
        break;
    case Id::FloydSteinberg:
        fill(ink);
        for (int y = 0; y < 7; ++y)
            for (int x = 0; x < 7; ++x)
                if ((x * 5 + y * 3) % 7 >= y) rect(1 + x * 2, 1 + y * 2, 1.5, 1.5);
        break;
    case Id::TextEffects:
        text("T", 13, violet);
        break;
    case Id::TextFunFactory:
        pen(blue, 1.6); p.drawArc(R(2, 9, 12, 10), 30 * 16, 120 * 16);
        p.translate(0, -2.5); text("A", 11, red);
        break;

    case Id::Plugins:
    case Id::Plugin: puzzle(id == Id::Plugins ? green : blue); break;
    case Id::PluginsFolder:
        folder();
        p.translate(6, 6);
        p.scale(0.6, 0.6);
        puzzle(green);
        break;

    default: break;   // drawn by ToolIcons, see icon()
    }
}

} // namespace

namespace MenuIcons {

QIcon icon(Id id) {
    // Commands that already have a toolbar or tool icon keep the same one.
    switch (id) {
    case Id::New:           return ToolIcons::newDoc();
    case Id::Open:          return ToolIcons::openDoc();
    case Id::Print:         return ToolIcons::printAction();
    case Id::Cut:           return ToolIcons::cutAction();
    case Id::Copy:          return ToolIcons::copyAction();
    case Id::Paste:         return ToolIcons::pasteAction();
    case Id::Deselect:      return ToolIcons::deselectAction();
    case Id::Crop:          return ToolIcons::cropAction();
    case Id::PixelGrid:     return ToolIcons::pixelGridAction();
    case Id::Rulers:        return ToolIcons::rulersAction();
    case Id::FillSelection: return ToolIcons::forTool(ToolType::Fill);
    case Id::OilPainting:   return ToolIcons::forTool(ToolType::Brush);
    case Id::PencilSketch:  return ToolIcons::forTool(ToolType::Pencil);
    default: break;
    }

    QIcon result;
    for (int scale : {1, 2, 3}) {   // sharp on high-resolution screens too
        QPixmap pm(kSize * scale, kSize * scale);
        pm.setDevicePixelRatio(scale);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        Glyph{p}.draw(id);
        p.end();
        result.addPixmap(pm);
    }
    return result;
}

QAction *assign(QAction *action, Id id) {
    action->setProperty(kIdProperty, static_cast<int>(id));
    action->setIcon(icon(id));
    // Some desktops hide menu icons by default.
    action->setIconVisibleInMenu(true);
    return action;
}

void refresh(QObject *root) {
    for (QAction *action : root->findChildren<QAction *>()) {
        const QVariant id = action->property(kIdProperty);
        if (id.isValid()) action->setIcon(icon(static_cast<Id>(id.toInt())));
    }
}

} // namespace MenuIcons
