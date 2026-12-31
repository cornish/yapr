#pragma once

#include <QWidget>

// The sidebar's frame. Expanded, it shows its contents; collapsed, a thin
// strip at the window's edge with » and the panel's name running down it,
// which slides the panel back out when clicked (as openscope's gallery
// does). While a slide width is set, the contents keep that width pinned to
// the right edge, so narrowing the frame moves them off to the left instead
// of squeezing them.
class SlidePanel : public QWidget
{
    Q_OBJECT

public:
    static constexpr int kStripWidth = 28;

    SlidePanel(QWidget *content, const QString &name, QWidget *parent = nullptr);

    bool isCollapsed() const { return m_collapsed; }
    void setCollapsed(bool collapsed);
    void setSlideWidth(int width); // 0: contents follow the frame's width
    void setPreferredWidth(int width); // the expanded width, for layout

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

signals:
    void expandRequested();

protected:
    bool event(QEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private:
    void layoutContent();

    QWidget *m_content;
    QString m_name;
    bool m_collapsed = false;
    int m_slideWidth = 0;
    int m_preferredWidth = 0;
};
