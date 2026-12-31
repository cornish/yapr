#include "WelcomeDialog.h"
#include "Updater.h"

#include <QApplication>
#include <QButtonGroup>
#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QRadioButton>
#include <QSettings>
#include <QStyle>
#include <QVBoxLayout>

namespace {
const QString kShownKey = QStringLiteral("welcome/shown");

QLabel *sectionLabel(const QString &text, QWidget *parent)
{
    auto *label = new QLabel(QStringLiteral("<b>%1</b>").arg(text), parent);
    label->setContentsMargins(0, 8, 0, 0);
    return label;
}

QLabel *noteLabel(const QString &text, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setWordWrap(true);
    label->setEnabled(false); // the palette's quieter text
    return label;
}
} // namespace

bool WelcomeDialog::pending()
{
    return !QSettings().value(kShownKey, false).toBool();
}

void WelcomeDialog::setShown()
{
    QSettings().setValue(kShownKey, true);
}

WelcomeDialog::WelcomeDialog(QWidget *parent) : QDialog(parent)
{
    const QString app = QApplication::applicationName();
    setWindowTitle(tr("Welcome to %1").arg(app));
    setMinimumWidth(520);

    auto *title = new QLabel(tr("Welcome to %1 %2").arg(app, QApplication::applicationVersion()), this);
    QFont titleFont = title->font();
    titleFont.setPointSizeF(titleFont.pointSizeF() * 1.4);
    titleFont.setBold(true);
    title->setFont(titleFont);
    auto *intro = new QLabel(tr("A few choices before you start reading."), this);

    // Theme: the same three choices as View > Theme, previewed as you pick.
    m_theme = new QButtonGroup(this);
    auto *themeRow = new QHBoxLayout;
    const auto addTheme = [&](const QString &text, Qt::ColorScheme scheme) {
        auto *button = new QRadioButton(text, this);
        m_theme->addButton(button, int(scheme));
        themeRow->addWidget(button);
    };
    addTheme(tr("&System"), Qt::ColorScheme::Unknown);
    addTheme(tr("&Light"), Qt::ColorScheme::Light);
    addTheme(tr("&Dark"), Qt::ColorScheme::Dark);
    themeRow->addStretch();
    const int saved = QSettings().value(QStringLiteral("ui/colorScheme"),
                                        int(Qt::ColorScheme::Unknown)).toInt();
    if (QAbstractButton *button = m_theme->button(saved))
        button->setChecked(true);
    else
        m_theme->button(int(Qt::ColorScheme::Unknown))->setChecked(true);
    connect(m_theme, &QButtonGroup::idClicked, this, [this](int id) {
        emit colorSchemeChosen(Qt::ColorScheme(id));
    });


    m_updates = new QCheckBox(tr("Check for &updates when %1 starts").arg(app), this);
    m_updates->setChecked(Updater::startupCheckEnabled());
    auto *updatesNote = noteLabel(
        tr("At most once a day, %1 asks GitHub whether there's a newer release. "
           "It doesn't go online otherwise. You can also check any time from the menu.")
            .arg(app), this);
    // Line the note up with the checkbox's text, not its box.
    const int indent = style()->pixelMetric(QStyle::PM_IndicatorWidth, nullptr, m_updates)
                       + style()->pixelMetric(QStyle::PM_CheckBoxLabelSpacing, nullptr, m_updates);
    updatesNote->setContentsMargins(indent, 0, 0, 0);

    auto *rule = new QFrame(this);
    rule->setFrameShape(QFrame::HLine);
    rule->setFrameShadow(QFrame::Sunken);
    auto *later = noteLabel(
        tr("You can change these any time: the theme in View > Theme, "
           "the rest in Preferences (both in the ☰ menu)."), this);

    auto *buttons = new QDialogButtonBox(this);
    QPushButton *done = buttons->addButton(tr("Done"), QDialogButtonBox::AcceptRole);
    buttons->addButton(tr("Skip"), QDialogButtonBox::RejectRole);
    done->setDefault(true);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(title);
    layout->addWidget(intro);
    layout->addWidget(sectionLabel(tr("Theme"), this));
    layout->addLayout(themeRow);
    layout->addWidget(sectionLabel(tr("Updates"), this));
    layout->addWidget(m_updates);
    layout->addWidget(updatesNote);
    layout->addSpacing(8);
    layout->addWidget(rule);
    layout->addWidget(later);
    layout->addWidget(buttons);

    done->setFocus();
}

Qt::ColorScheme WelcomeDialog::colorScheme() const
{
    return Qt::ColorScheme(m_theme->checkedId());
}

bool WelcomeDialog::checkForUpdates() const
{
    return m_updates->isChecked();
}
