#pragma once

#include <QDialog>

class QButtonGroup;
class QCheckBox;

// Shown once, the first time a version with it runs (new installs and
// upgrades alike): the few choices worth making up front. Everything in it
// is also in Preferences or the View menu.
class WelcomeDialog : public QDialog
{
    Q_OBJECT

public:
    explicit WelcomeDialog(QWidget *parent = nullptr);

    // False once the dialog has been shown, however it was closed.
    static bool pending();
    static void setShown();

    Qt::ColorScheme colorScheme() const;
    bool checkForUpdates() const;

signals:
    // A theme was picked: applied straight away, as a preview.
    void colorSchemeChosen(Qt::ColorScheme scheme);

private:
    QButtonGroup *m_theme = nullptr;
    QCheckBox *m_updates = nullptr;
};
