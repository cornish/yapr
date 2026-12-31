#include "SlidePanel.h"
#include "Icons.h"

#include <QEvent>
#include <QMouseEvent>
#include <QPainter>

SlidePanel::SlidePanel(QWidget *content, const QString &name, QWidget *parent)
    : QWidget(parent), m_content(content), m_name(name)
{
    m_content->setParent(this);
    setAttribute(Qt::WA_Hover);
    setCollapsed(true);
}

void SlidePanel::setCollapsed(bool collapsed)
{
    m_collapsed = collapsed;
    m_content->setVisible(!collapsed);
    setFocusProxy(collapsed ? nullptr : m_content);
    setCursor(collapsed ? Qt::PointingHandCursor : Qt::ArrowCursor);
    setToolTip(collapsed ? tr("Show the sidebar (F9)") : QString());
    setMaximumWidth(collapsed ? kStripWidth : QWIDGETSIZE_MAX);
    updateGeometry();
    update();
}

void SlidePanel::setSlideWidth(int width)
{
    m_slideWidth = width;
    layoutContent();
}

void SlidePanel::setPreferredWidth(int width)
{
    m_preferredWidth = width;
    updateGeometry();
}

QSize SlidePanel::sizeHint() const
{
    if (m_collapsed)
        return {kStripWidth, m_content->sizeHint().height()};
    return {m_preferredWidth > 0 ? m_preferredWidth : m_content->sizeHint().width(),
            m_content->sizeHint().height()};
}

QSize SlidePanel::minimumSizeHint() const
{
    // Expanded, no minimum: the slide narrows it to the strip.
    return {m_collapsed ? kStripWidth : 0, 0};
}

bool SlidePanel::event(QEvent *event)
{
    if (m_collapsed && (event->type() == QEvent::HoverEnter || event->type() == QEvent::HoverLeave))
        update();
    return QWidget::event(event);
}

void SlidePanel::mousePressEvent(QMouseEvent *event)
{
    if (m_collapsed && event->button() == Qt::LeftButton)
        emit expandRequested();
    QWidget::mousePressEvent(event);
}

void SlidePanel::paintEvent(QPaintEvent *)
{
    if (!m_collapsed)
        return;
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), palette().color(underMouse() ? QPalette::AlternateBase : QPalette::Window));
    p.setPen(palette().color(QPalette::Mid));
    p.drawLine(width() - 1, 0, width() - 1, height());

    // » at the top, then the name reading downward.
    faIcon(QStringLiteral("angles-right")).paint(&p, QRect((width() - 12) / 2, 9, 12, 12));
    // The name is drawn level into a transparent image (always grayscale
    // antialiased) and turned a quarter, which moves pixels without
    // resampling: rotated text drawn directly gets ClearType color fringes.
    const QFontMetrics metrics(font());
    const qreal dpr = devicePixelRatioF();
    QImage label((QSizeF(metrics.horizontalAdvance(m_name) + 2, metrics.height()) * dpr).toSize(),
                 QImage::Format_ARGB32_Premultiplied);
    label.setDevicePixelRatio(dpr);
    label.fill(Qt::transparent);
    {
        QPainter lp(&label);
        lp.setFont(font());
        lp.setPen(palette().color(QPalette::WindowText));
        lp.drawText(QPointF(1, metrics.ascent()), m_name);
    }
    p.translate((width() + metrics.height()) / 2, 32); // whole pixels: no blur
    p.rotate(90);
    p.drawImage(QPointF(0, 0), label);
}

void SlidePanel::resizeEvent(QResizeEvent *)
{
    layoutContent();
}

void SlidePanel::layoutContent()
{
    const int width = m_slideWidth > 0 ? m_slideWidth : this->width();
    m_content->setGeometry(this->width() - width, 0, width, height());
}
