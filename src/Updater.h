#pragma once

#include <QObject>
#include <QPointer>
#include <QUrl>
#include <QVersionNumber>

class QNetworkAccessManager;
class QNetworkReply;
class QWidget;

// Checks GitHub for a newer release and, where the app can replace itself,
// downloads and installs it: the Windows installer build runs the new
// setup.exe, the Linux AppImage swaps in the new AppImage. Everything else
// (the portable zip, macOS, a local build) gets the download page.
//
// The network is only touched when asked: Check for Updates in the menu,
// or the opt-in startup check (at most once a day). Downloads are verified
// against the release's SHA256SUMS.txt before anything runs.
//
// The same file is used by yamr and yapr; the app name comes from
// QCoreApplication::applicationName().
class Updater : public QObject
{
    Q_OBJECT

public:
    explicit Updater(QWidget *window);

    // From the menu: always reports the outcome.
    void checkNow();
    // At startup: only if enabled and not checked in the last day; quiet
    // unless there is a release it hasn't mentioned before.
    void checkIfDue();

    static bool startupCheckEnabled();
    static void setStartupCheckEnabled(bool on);

signals:
    // A short status line for a toast.
    void message(const QString &text);

private:
    enum class Mode { DownloadPage, WindowsInstaller, AppImage };

    struct Release
    {
        QVersionNumber version;
        QString notes;
        QUrl page;
        QString assetName;
        QUrl assetUrl;
        QUrl checksumsUrl;
    };

    static Mode selfUpdateMode();
    void check(bool interactive);
    void checkFinished(QNetworkReply *reply, bool interactive);
    void offer(const Release &release);
    void fetchChecksums(const Release &release);
    void download(const Release &release, const QByteArray &expectedSha256);
    void installDownloaded(const QString &path);
    void fail(const QString &text);

    QWidget *m_window;
    QNetworkAccessManager *m_network;
    bool m_busy = false;
};
