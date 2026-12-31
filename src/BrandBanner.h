#pragma once

#include <QWidget>

class QDialog;
class QVBoxLayout;

// The header of the welcome and About dialogs: app icon, name and tagline
// in the brand colors, cream on a light theme and navy on a dark one.
// Painted rather than an image so it's sharp at any scale and follows the
// theme live. Shared by yamr and yapr; the app name picks the brand.
class BrandBanner : public QWidget
{
    Q_OBJECT

public:
    explicit BrandBanner(QWidget *parent = nullptr);

    // Gives `dialog` the banner across its top and returns the layout to
    // fill below it (with the usual dialog margins).
    static QVBoxLayout *install(QDialog *dialog);

    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;
};
