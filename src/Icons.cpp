#include "Icons.h"

#include <QApplication>
#include <QHash>
#include <QIconEngine>
#include <QPainter>
#include <QPalette>
#include <QSvgRenderer>

namespace {

class FaIconEngine : public QIconEngine
{
public:
    explicit FaIconEngine(QString name) : m_name(std::move(name)) {}

    QIconEngine *clone() const override { return new FaIconEngine(m_name); }

    void paint(QPainter *painter, const QRect &rect, QIcon::Mode mode, QIcon::State state) override
    {
        const qreal dpr = painter->device() ? painter->device()->devicePixelRatioF() : 1.0;
        painter->drawPixmap(rect, scaledPixmap(rect.size(), mode, state, dpr));
    }

    QPixmap pixmap(const QSize &size, QIcon::Mode mode, QIcon::State state) override
    {
        return scaledPixmap(size, mode, state, 1.0);
    }

    QPixmap scaledPixmap(const QSize &size, QIcon::Mode mode, QIcon::State, qreal scale) override
    {
        const QSize px = (QSizeF(size) * scale).toSize();
        if (px.isEmpty())
            return {};
        // The tint is part of the cache key, so icons follow a theme switch.
        const QPalette palette = QApplication::palette();
        const QColor color = mode == QIcon::Disabled
                                 ? palette.color(QPalette::Disabled, QPalette::ButtonText)
                             : mode == QIcon::Selected
                                 // Not HighlightedText: modern styles mark selection
                                 // with a light tint, where white would vanish.
                                 ? palette.color(QPalette::Text)
                                 : palette.color(QPalette::ButtonText);
        const QString key = QStringLiteral("%1x%2/%3/%4")
                                .arg(px.width()).arg(px.height()).arg(scale).arg(color.rgba());
        if (auto it = m_cache.constFind(key); it != m_cache.cend())
            return *it;

        QImage image(px, QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        {
            QSvgRenderer svg(QStringLiteral(":/fa/%1.svg").arg(m_name));
            // Font Awesome glyphs are 512 high with varying widths: fit, centered.
            QSizeF s = svg.defaultSize();
            s.scale(px, Qt::KeepAspectRatio);
            QPainter p(&image);
            p.setRenderHint(QPainter::Antialiasing);
            svg.render(&p, QRectF(QPointF((px.width() - s.width()) / 2,
                                          (px.height() - s.height()) / 2), s));
            p.setCompositionMode(QPainter::CompositionMode_SourceIn);
            p.fillRect(image.rect(), color);
        }
        QPixmap pixmap = QPixmap::fromImage(std::move(image));
        pixmap.setDevicePixelRatio(scale);
        m_cache.insert(key, pixmap);
        return pixmap;
    }

private:
    QString m_name;
    QHash<QString, QPixmap> m_cache;
};

} // namespace

QIcon faIcon(const QString &name)
{
    return QIcon(new FaIconEngine(name));
}
