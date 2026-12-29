#pragma once

#include "../effects/pack/pack.h"
#include <QDialog>
#include <functional>
#include <vector>

// Controls for one extended effect, generated from its parameter list. It has no
// preview of its own: the caller shows the result on the canvas (parametersChanged).
class PackDialog : public QDialog {
    Q_OBJECT
public:
    PackDialog(const Pack::Definition &definition, const QVariantMap &defaults, QWidget *parent = nullptr);

    QVariantMap values() const;
    void setValues(const QVariantMap &values);

signals:
    void parametersChanged();

private:
    struct Control {
        QString key;
        std::function<QVariant()> get;
        std::function<void(const QVariant &)> set;
    };
    QWidget *createControl(const Pack::Param &param, const QVariant &value);

    std::vector<Control> m_controls;
};
