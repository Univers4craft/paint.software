#include "packdialog.h"
#include "../i18n.h"
#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFontComboBox>
#include <QGridLayout>
#include <QImageReader>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QSlider>
#include <QVBoxLayout>
#include <cmath>
#include <memory>

using Pack::Param;

PackDialog::PackDialog(const Pack::Definition &definition, const QVariantMap &defaults, QWidget *parent)
    : QDialog(parent) {
    setWindowTitle(TR(definition.title));
    auto *root = new QVBoxLayout(this);

    // Effects with many controls scroll rather than outgrow the screen.
    auto *page = new QWidget;
    auto *grid = new QGridLayout(page);
    int line = 0;
    for (const Param &p : definition.params) {
        QWidget *control = createControl(p, defaults.value(p.key));
        control->setObjectName(p.key);
        if (p.type == Param::Bool) {
            grid->addWidget(control, line++, 1);
            continue;
        }
        auto *label = new QLabel(TR(p.label));
        label->setBuddy(control);
        grid->addWidget(label, line, 0, p.multiLine ? Qt::AlignTop : Qt::AlignVCenter);
        grid->addWidget(control, line++, 1);
    }
    grid->setRowStretch(line, 1);
    grid->setColumnStretch(1, 1);
    auto *scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setWidget(page);
    const QSize hint = page->sizeHint();
    const int limit = screen() ? screen()->availableGeometry().height() * 6 / 10 : 600;
    scroll->setMinimumWidth(hint.width() + scroll->verticalScrollBar()->sizeHint().width() + 4);
    scroll->setMinimumHeight(std::min(hint.height() + 4, limit));
    root->addWidget(scroll);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel | QDialogButtonBox::Reset);
    root->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(buttons->button(QDialogButtonBox::Reset), &QPushButton::clicked, this,
            [this, defaults]() { setValues(defaults); });
}

QVariantMap PackDialog::values() const {
    QVariantMap map;
    for (const Control &c : m_controls) map.insert(c.key, c.get());
    return map;
}

void PackDialog::setValues(const QVariantMap &values) {
    {
        const QSignalBlocker block(this);   // one notification for the whole set
        for (const Control &c : m_controls)
            if (values.contains(c.key)) c.set(values.value(c.key));
    }
    emit parametersChanged();
}

QWidget *PackDialog::createControl(const Param &p, const QVariant &value) {
    const auto changed = [this]() { emit parametersChanged(); };
    switch (p.type) {
    case Param::Bool: {
        auto *box = new QCheckBox(TR(p.label));
        box->setChecked(value.toBool());
        connect(box, &QCheckBox::toggled, this, changed);
        m_controls.push_back({p.key, [box]() { return QVariant(box->isChecked()); },
                              [box](const QVariant &v) { box->setChecked(v.toBool()); }});
        return box;
    }
    case Param::Choice: {
        auto *box = new QComboBox;
        for (const QString &choice : p.choices) box->addItem(TR(choice));
        box->setCurrentIndex(value.toInt());
        connect(box, &QComboBox::currentIndexChanged, this, changed);
        m_controls.push_back({p.key, [box]() { return QVariant(box->currentIndex()); },
                              [box](const QVariant &v) { box->setCurrentIndex(v.toInt()); }});
        return box;
    }
    case Param::Font: {
        auto *box = new QFontComboBox;
        box->setCurrentFont(QFont(value.toString()));
        connect(box, &QFontComboBox::currentFontChanged, this, changed);
        m_controls.push_back({p.key, [box]() { return QVariant(box->currentFont().family()); },
                              [box](const QVariant &v) { box->setCurrentFont(QFont(v.toString())); }});
        return box;
    }
    case Param::Text: {
        if (!p.multiLine) {
            auto *edit = new QLineEdit(value.toString());
            connect(edit, &QLineEdit::textChanged, this, changed);
            m_controls.push_back({p.key, [edit]() { return QVariant(edit->text()); },
                                  [edit](const QVariant &v) { edit->setText(v.toString()); }});
            return edit;
        }
        auto *edit = new QPlainTextEdit(value.toString());
        edit->setTabChangesFocus(true);
        edit->setFixedHeight(edit->fontMetrics().lineSpacing() * 4 + 14);
        connect(edit, &QPlainTextEdit::textChanged, this, changed);
        m_controls.push_back({p.key, [edit]() { return QVariant(edit->toPlainText()); },
                              [edit](const QVariant &v) { edit->setPlainText(v.toString()); }});
        return edit;
    }
    case Param::File: {
        auto *holder = new QWidget;
        auto *box = new QHBoxLayout(holder);
        box->setContentsMargins(0, 0, 0, 0);
        auto *edit = new QLineEdit(value.toString());
        auto *browse = new QPushButton(TR("Parcourir..."));
        box->addWidget(edit, 1);
        box->addWidget(browse);
        connect(edit, &QLineEdit::textChanged, this, changed);
        connect(browse, &QPushButton::clicked, this, [this, edit]() {
            QStringList patterns;
            for (const QByteArray &format : QImageReader::supportedImageFormats())
                patterns << "*." + QString::fromLatin1(format);
            const QString path = QFileDialog::getOpenFileName(this, TR("Fichier image"), edit->text(),
                                                              TR("Images") + " (" + patterns.join(' ') + ")");
            if (!path.isEmpty()) edit->setText(path);
        });
        m_controls.push_back({p.key, [edit]() { return QVariant(edit->text()); },
                              [edit](const QVariant &v) { edit->setText(v.toString()); }});
        return holder;
    }
    case Param::Color: {
        auto *button = new QPushButton;
        auto color = std::make_shared<QColor>(value.value<QColor>());
        const auto show = [button, color]() {
            QPixmap swatch(48, 16);
            swatch.fill(Qt::white);
            QPainter painter(&swatch);
            painter.fillRect(swatch.rect(), QBrush(Qt::lightGray, Qt::Dense4Pattern));   // behind transparency
            painter.fillRect(swatch.rect(), *color);
            painter.end();
            button->setIcon(QIcon(swatch));
            button->setIconSize(swatch.size());
            button->setText(color->name(color->alpha() < 255 ? QColor::HexArgb : QColor::HexRgb).toUpper());
        };
        show();
        const auto assign = [this, color, show](const QColor &c) {
            if (!c.isValid() || c == *color) return;
            *color = c;
            show();
            emit parametersChanged();
        };
        connect(button, &QPushButton::clicked, this, [this, color, assign, title = TR(p.label)]() {
            assign(QColorDialog::getColor(*color, this, title, QColorDialog::ShowAlphaChannel));
        });
        m_controls.push_back({p.key, [color]() { return QVariant(*color); },
                              [assign](const QVariant &v) { assign(v.value<QColor>()); }});
        return button;
    }
    case Param::Int: break;
    }

    auto *holder = new QWidget;
    auto *box = new QHBoxLayout(holder);
    box->setContentsMargins(0, 0, 0, 0);
    auto *slider = new QSlider(Qt::Horizontal);
    slider->setRange(p.min, p.max);
    slider->setValue(value.toInt());
    slider->setMinimumWidth(180);
    auto *spin = new QDoubleSpinBox;
    const double unit = std::pow(10.0, p.decimals);
    spin->setDecimals(p.decimals);
    spin->setRange(p.min / unit, p.max / unit);
    spin->setSingleStep(p.decimals ? 0.1 : 1);
    spin->setValue(value.toInt() / unit);
    if (!p.suffix.isEmpty()) spin->setSuffix(TR(p.suffix));
    connect(slider, &QSlider::valueChanged, spin, [spin, unit](int v) { spin->setValue(v / unit); });
    connect(spin, &QDoubleSpinBox::valueChanged, slider, [slider, unit](double v) { slider->setValue(qRound(v * unit)); });
    connect(slider, &QSlider::valueChanged, this, changed);
    box->addWidget(slider, 1);
    box->addWidget(spin);
    m_controls.push_back({p.key, [slider]() { return QVariant(slider->value()); },
                          [slider](const QVariant &v) { slider->setValue(v.toInt()); }});
    return holder;
}
