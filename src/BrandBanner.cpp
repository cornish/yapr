#include "BrandBanner.h"

#include <QApplication>
#include <QDialog>
#include <QIcon>
#include <QPainter>
#include <QPainterPath>
#include <QStyle>
#include <QVBoxLayout>

namespace {
constexpr int kHeight = 124;
constexpr int kIconSize = 76;
constexpr int kAccentHeight = 4;

struct Brand {
    QColor navy;
    QColor cream;
    QColor accent;
    QString tagline;
};

Brand brand()
{
    if (QApplication::applicationName() == QLatin1String("yapr"))
        return {QColor(0x0d, 0x1b, 0x45), QColor(0xfc, 0xef, 0xdc), QColor(0xe9, 0x50, 0x2a),
                QStringLiteral("Yet Another PDF Reader")};
    return {QColor(0x06, 0x17, 0x4a), QColor(0xfc, 0xf2, 0xe3), QColor(0xf0, 0x5a, 0x28),
            QStringLiteral("Yet Another Markdown Reader")};
}

QColor withAlpha(QColor color, int alpha)
{
    color.setAlpha(alpha);
    return color;
}
} // namespace

BrandBanner::BrandBanner(QWidget *parent) : QWidget(parent)
{
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setAccessibleName(QApplication::applicationName() + QStringLiteral(", ") + brand().tagline);
}

QSize BrandBanner::sizeHint() const
{
    return {480, kHeight};
}

QVBoxLayout *BrandBanner::install(QDialog *dialog)
{
    auto *outer = new QVBoxLayout(dialog);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);
    outer->addWidget(new BrandBanner(dialog));

    auto *body = new QVBoxLayout;
    const QStyle *style = dialog->style();
    body->setContentsMargins(style->pixelMetric(QStyle::PM_LayoutLeftMargin),
                             style->pixelMetric(QStyle::PM_LayoutTopMargin) + 6,
                             style->pixelMetric(QStyle::PM_LayoutRightMargin),
                             style->pixelMetric(QStyle::PM_LayoutBottomMargin));
    body->setSpacing(style->pixelMetric(QStyle::PM_LayoutVerticalSpacing));
    outer->addLayout(body);
    return body;
}

void BrandBanner::paintEvent(QPaintEvent *)
{
    const Brand b = brand();
    const bool dark = palette().color(QPalette::Window).lightness() < 128;
    const QColor ground = dark ? b.navy : b.cream;
    const QColor ink = dark ? b.cream : b.navy;

    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF area(0, 0, width(), height() - kAccentHeight);

    // Ground, a touch lighter at the top.
    QLinearGradient fill(area.topLeft(), area.bottomLeft());
    fill.setColorAt(0, dark ? ground.lighter(135) : ground.lighter(103));
    fill.setColorAt(1, dark ? ground : ground.darker(103));
    p.fillRect(area, fill);

    // Two big soft rings off the right edge, for a little depth.
    p.save();
    p.setClipRect(area);
    p.setPen(Qt::NoPen);
    const qreal r = area.height() * 1.35;
    p.setBrush(withAlpha(b.accent, dark ? 46 : 34));
    p.drawEllipse(QPointF(area.right() - r * 0.15, area.top() - r * 0.25), r, r);
    p.setBrush(withAlpha(ink, dark ? 18 : 14));
    p.drawEllipse(QPointF(area.right() - r * 0.9, area.bottom() + r * 0.55), r, r);
    p.restore();

    // The icon, lifted off the ground by a soft shadow (and a faint halo on
    // navy, where its own navy square would otherwise vanish).
    const qreal iconX = 26;
    const QRectF iconRect(iconX, (area.height() - kIconSize) / 2.0, kIconSize, kIconSize);
    const qreal radius = kIconSize * 0.2;
    for (int i = 4; i >= 1; --i) {
        QPainterPath shadow;
        shadow.addRoundedRect(iconRect.adjusted(-i, -i + 2, i, i + 2), radius + i, radius + i);
        p.fillPath(shadow, withAlpha(dark ? b.cream : Qt::black, dark ? 10 : 9));
    }
    const QPixmap icon = QApplication::windowIcon().pixmap(QSize(kIconSize, kIconSize),
                                                           devicePixelRatioF());
    p.drawPixmap(iconRect.toRect(), icon);

    // Name: heavy serif, like the logo. Tagline beneath in the UI font.
    const qreal textX = iconRect.right() + 22;
    QFont nameFont(QStringList{QStringLiteral("Georgia"), QStringLiteral("DejaVu Serif"),
                               QStringLiteral("Noto Serif")});
    nameFont.setStyleHint(QFont::Serif);
    nameFont.setWeight(QFont::Black);
    nameFont.setPixelSize(50);
    QFont tagFont = font();
    tagFont.setPixelSize(15);
    tagFont.setLetterSpacing(QFont::AbsoluteSpacing, 0.6);

    const QFontMetricsF nameMetrics(nameFont);
    const QFontMetricsF tagMetrics(tagFont);
    const qreal gap = nameMetrics.descent() + 10; // well clear of y, p and g
    const qreal block = nameMetrics.ascent() + gap + tagMetrics.height();
    qreal y = (area.height() - block) / 2.0 + nameMetrics.ascent();
    p.setFont(nameFont);
    p.setPen(ink);
    p.drawText(QPointF(textX, y), QApplication::applicationName());
    y += gap + tagMetrics.ascent();
    p.setFont(tagFont);
    p.setPen(withAlpha(ink, 210));
    p.drawText(QPointF(textX + 2, y), b.tagline);

    // Version, quietly, top right.
    QFont versionFont = font();
    versionFont.setPixelSize(12);
    p.setFont(versionFont);
    p.setPen(withAlpha(ink, 150));
    p.drawText(area.adjusted(0, 10, -14, 0), Qt::AlignRight | Qt::AlignTop,
               tr("Version %1").arg(QApplication::applicationVersion()));

    // Accent rule along the bottom.
    p.fillRect(QRectF(0, height() - kAccentHeight, width(), kAccentHeight), b.accent);
}
