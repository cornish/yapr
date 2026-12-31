#include "Updater.h"

#include <QApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QProgressDialog>
#include <QPushButton>
#include <QRegularExpression>
#include <QSettings>
#include <QTextBrowser>
#include <QTimer>
#include <QVBoxLayout>

#include <cstdio>
#include <memory>

namespace {
const QString kStartupCheckKey = QStringLiteral("updates/checkAtStartup");
const QString kLastCheckKey = QStringLiteral("updates/lastCheck");
const QString kAnnouncedKey = QStringLiteral("updates/announced");
const QString kChecksumsName = QStringLiteral("SHA256SUMS.txt");
constexpr qint64 kCheckIntervalSecs = 20 * 60 * 60; // "daily", with some slack
constexpr int kCheckTimeoutMs = 30000;
constexpr int kDownloadStallMs = 60000; // abort if no data arrives for this long

QString appName()
{
    return QCoreApplication::applicationName();
}

QVersionNumber currentVersion()
{
    return QVersionNumber::fromString(QCoreApplication::applicationVersion());
}

QUrl feedUrl()
{
#ifdef UPDATE_FEED_URL
    // Test builds can point at a local feed (see CMakeLists.txt).
    return QUrl(QStringLiteral(UPDATE_FEED_URL));
#else
    return QUrl(QStringLiteral("https://api.github.com/repos/cornish/%1/releases/latest")
                    .arg(appName()));
#endif
}

QNetworkRequest makeRequest(const QUrl &url, int timeoutMs)
{
    QNetworkRequest request(url);
    // GitHub's API requires a User-Agent; only the app's own name goes out.
    request.setHeader(QNetworkRequest::UserAgentHeader,
                      QStringLiteral("%1/%2").arg(appName(),
                                                  QCoreApplication::applicationVersion()));
    request.setRawHeader("Accept", "application/vnd.github+json");
    request.setTransferTimeout(timeoutMs);
    return request;
}

// The release asset this build can install itself from.
QString assetSuffix()
{
#if defined(Q_OS_WIN)
    return QStringLiteral("-windows-x64-setup.exe");
#elif defined(Q_OS_LINUX)
    return QStringLiteral("-linux-x86_64.AppImage");
#else
    return QString();
#endif
}

// The notes as written, minus the Download table and the first-launch
// instructions that every release repeats.
QString trimNotes(QString notes)
{
    notes.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    const int download = notes.indexOf(QRegularExpression(QStringLiteral("^## Download"),
                                                          QRegularExpression::MultilineOption));
    if (download >= 0)
        notes.truncate(download);
    return notes.trimmed();
}
} // namespace

Updater::Updater(QWidget *window)
    : QObject(window)
    , m_window(window)
    , m_network(new QNetworkAccessManager(this))
{
}

bool Updater::startupCheckEnabled()
{
    return QSettings().value(kStartupCheckKey, false).toBool();
}

void Updater::setStartupCheckEnabled(bool on)
{
    QSettings().setValue(kStartupCheckKey, on);
}

Updater::Mode Updater::selfUpdateMode()
{
#if defined(Q_OS_WIN)
    // Installed by setup.exe, which leaves its uninstaller beside the exe;
    // the portable zip and local builds have none.
    if (QDir(QCoreApplication::applicationDirPath()).exists(QStringLiteral("unins000.exe")))
        return Mode::WindowsInstaller;
#elif defined(Q_OS_LINUX)
    // The AppImage runtime sets $APPIMAGE to the file being run.
    const QFileInfo appImage(qEnvironmentVariable("APPIMAGE"));
    if (appImage.isFile() && QFileInfo(appImage.absolutePath()).isWritable())
        return Mode::AppImage;
#endif
    return Mode::DownloadPage;
}

void Updater::checkNow()
{
    if (m_busy) {
        emit message(tr("Already checking for updates."));
        return;
    }
    emit message(tr("Checking for updates..."));
    check(true);
}

void Updater::checkIfDue()
{
    if (m_busy || !startupCheckEnabled())
        return;
    const QDateTime last = QDateTime::fromString(QSettings().value(kLastCheckKey).toString(),
                                                 Qt::ISODate);
    if (last.isValid() && last.secsTo(QDateTime::currentDateTimeUtc()) < kCheckIntervalSecs)
        return;
    check(false);
}

void Updater::check(bool interactive)
{
    m_busy = true;
    QSettings().setValue(kLastCheckKey,
                         QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
    QNetworkReply *reply = m_network->get(makeRequest(feedUrl(), kCheckTimeoutMs));
    connect(reply, &QNetworkReply::finished, this, [this, reply, interactive] {
        checkFinished(reply, interactive);
    });
}

void Updater::checkFinished(QNetworkReply *reply, bool interactive)
{
    reply->deleteLater();
    m_busy = false;
    if (reply->error() != QNetworkReply::NoError) {
        if (interactive)
            fail(tr("Couldn't check for updates:\n%1").arg(reply->errorString()));
        return;
    }

    const QJsonObject json = QJsonDocument::fromJson(reply->readAll()).object();
    QString tag = json.value(QStringLiteral("tag_name")).toString();
    if (tag.startsWith(QLatin1Char('v')))
        tag.remove(0, 1);

    Release release;
    release.version = QVersionNumber::fromString(tag);
    release.notes = trimNotes(json.value(QStringLiteral("body")).toString());
    release.page = QUrl(json.value(QStringLiteral("html_url")).toString());
    if (release.version.isNull() || !release.page.isValid()) {
        if (interactive)
            fail(tr("Couldn't check for updates: GitHub sent an unexpected reply."));
        return;
    }
    const QString suffix = assetSuffix();
    const QJsonArray assets = json.value(QStringLiteral("assets")).toArray();
    for (const QJsonValue &value : assets) {
        const QJsonObject asset = value.toObject();
        const QString name = asset.value(QStringLiteral("name")).toString();
        const QUrl url(asset.value(QStringLiteral("browser_download_url")).toString());
        if (name == kChecksumsName) {
            release.checksumsUrl = url;
        } else if (!suffix.isEmpty() && name.endsWith(suffix)) {
            release.assetName = name;
            release.assetUrl = url;
        }
    }

    const QVersionNumber current = currentVersion();
    if (release.version <= current) {
        if (interactive)
            emit message(tr("%1 %2 is the latest version.").arg(appName(), current.toString()));
        return;
    }
    if (!interactive) {
        // The startup check mentions each release once; the menu item
        // still finds it any time.
        QSettings settings;
        if (settings.value(kAnnouncedKey).toString() == release.version.toString())
            return;
        settings.setValue(kAnnouncedKey, release.version.toString());
    }
    // Out of the network callback before opening a dialog.
    QTimer::singleShot(0, this, [this, release] { offer(release); });
}

void Updater::offer(const Release &release)
{
    const Mode mode = selfUpdateMode();
    const bool canInstall = mode != Mode::DownloadPage && release.assetUrl.isValid()
        && release.checksumsUrl.isValid();

    QDialog dialog(m_window);
    dialog.setWindowTitle(tr("Update Available"));

    auto *heading = new QLabel(tr("<b>%1 %2 is available.</b> You have %3.")
                                   .arg(appName(), release.version.toString(),
                                        currentVersion().toString()),
                               &dialog);
    auto *notes = new QTextBrowser(&dialog);
    notes->setOpenExternalLinks(true);
    notes->setMarkdown(release.notes);
    notes->setVisible(!release.notes.isEmpty());

    QString how;
    if (canInstall && mode == Mode::WindowsInstaller)
        how = tr("Update Now downloads the installer, closes %1, and reopens it "
                 "with your tabs when the update is done.").arg(appName());
    else if (canInstall && mode == Mode::AppImage)
        how = tr("Update Now downloads the new AppImage, replaces this one, and "
                 "restarts %1 with your tabs.").arg(appName());
    auto *hint = new QLabel(how, &dialog);
    hint->setWordWrap(true);
    hint->setVisible(!how.isEmpty());

    auto *buttons = new QDialogButtonBox(&dialog);
    QPushButton *update = nullptr;
    if (canInstall)
        update = buttons->addButton(tr("&Update Now"), QDialogButtonBox::AcceptRole);
    QPushButton *page = buttons->addButton(tr("Open &Download Page"),
                                           canInstall ? QDialogButtonBox::ActionRole
                                                      : QDialogButtonBox::AcceptRole);
    buttons->addButton(tr("&Later"), QDialogButtonBox::RejectRole);
    (update ? update : page)->setDefault(true);

    QAbstractButton *chosen = nullptr;
    connect(buttons, &QDialogButtonBox::clicked, &dialog, [&](QAbstractButton *button) {
        chosen = button;
        dialog.done(button == update || button == page ? QDialog::Accepted : QDialog::Rejected);
    });

    auto *layout = new QVBoxLayout(&dialog);
    layout->addWidget(heading);
    layout->addWidget(notes, 1);
    layout->addWidget(hint);
    layout->addWidget(buttons);
    dialog.resize(560, release.notes.isEmpty() ? 160 : 440);

    if (dialog.exec() != QDialog::Accepted)
        return;
    if (chosen == page)
        QDesktopServices::openUrl(release.page);
    else if (chosen == update)
        fetchChecksums(release);
}

void Updater::fetchChecksums(const Release &release)
{
    m_busy = true;
    QNetworkReply *reply = m_network->get(makeRequest(release.checksumsUrl, kCheckTimeoutMs));
    connect(reply, &QNetworkReply::finished, this, [this, reply, release] {
        reply->deleteLater();
        m_busy = false;
        if (reply->error() != QNetworkReply::NoError) {
            fail(tr("Couldn't download the update:\n%1").arg(reply->errorString()));
            return;
        }
        // sha256sum's format: "<hex>  <name>" (or "<hex> *<name>").
        QByteArray expected;
        const QList<QByteArray> lines = reply->readAll().split('\n');
        for (const QByteArray &line : lines) {
            const QList<QByteArray> fields = line.simplified().split(' ');
            if (fields.size() != 2)
                continue;
            QByteArray name = fields[1];
            if (name.startsWith('*'))
                name.remove(0, 1);
            if (QString::fromUtf8(name) == release.assetName && fields[0].size() == 64)
                expected = QByteArray::fromHex(fields[0]);
        }
        if (expected.size() != 32) {
            fail(tr("The release has no checksum for %1, so it wasn't installed.")
                     .arg(release.assetName));
            return;
        }
        download(release, expected);
    });
}

void Updater::download(const Release &release, const QByteArray &expectedSha256)
{
    QString path;
    if (selfUpdateMode() == Mode::WindowsInstaller) {
        QDir dir(QDir::temp().filePath(appName() + QStringLiteral("-update")));
        dir.removeRecursively(); // an earlier update's installer
        QDir().mkpath(dir.path());
        path = dir.filePath(release.assetName);
    } else {
        // Beside the AppImage, so the finished file can be renamed into place.
        const QFileInfo appImage(qEnvironmentVariable("APPIMAGE"));
        path = appImage.dir().filePath(QLatin1Char('.') + release.assetName
                                       + QStringLiteral(".part"));
    }

    auto file = std::make_shared<QFile>(path);
    if (!file->open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        fail(tr("Couldn't save the update to %1:\n%2")
                 .arg(QDir::toNativeSeparators(path), file->errorString()));
        return;
    }
    auto hash = std::make_shared<QCryptographicHash>(QCryptographicHash::Sha256);
    auto writeFailed = std::make_shared<bool>(false);

    auto *progress = new QProgressDialog(
        tr("Downloading %1 %2...").arg(appName(), release.version.toString()),
        tr("Cancel"), 0, 0, m_window);
    progress->setWindowTitle(tr("Updating %1").arg(appName()));
    progress->setWindowModality(Qt::WindowModal);
    progress->setMinimumWidth(380);
    progress->setMinimumDuration(0);
    progress->setAutoClose(false);
    progress->setAutoReset(false);
    progress->show();

    m_busy = true;
    QNetworkReply *reply = m_network->get(makeRequest(release.assetUrl, kDownloadStallMs));
    connect(progress, &QProgressDialog::canceled, reply, &QNetworkReply::abort);
    connect(reply, &QNetworkReply::downloadProgress, progress,
            [progress](qint64 received, qint64 total) {
                if (total > 0)
                    progress->setMaximum(int(total / 1024));
                progress->setValue(int(received / 1024));
            });
    connect(reply, &QNetworkReply::readyRead, this, [reply, file, hash, writeFailed] {
        const QByteArray data = reply->readAll();
        hash->addData(data);
        if (file->write(data) != data.size()) {
            *writeFailed = true;
            reply->abort();
        }
    });
    connect(reply, &QNetworkReply::finished, this,
            [this, reply, progress, file, hash, writeFailed, expectedSha256] {
                reply->deleteLater();
                progress->hide(); // before any error box, not after it
                progress->deleteLater();
                m_busy = false;
                const QByteArray rest = reply->readAll();
                hash->addData(rest);
                file->write(rest);
                file->close();
                if (*writeFailed) {
                    file->remove();
                    fail(tr("Couldn't save the update:\n%1").arg(file->errorString()));
                    return;
                }
                if (reply->error() != QNetworkReply::NoError) {
                    file->remove();
                    if (reply->error() != QNetworkReply::OperationCanceledError)
                        fail(tr("Couldn't download the update:\n%1").arg(reply->errorString()));
                    return;
                }
                if (hash->result() != expectedSha256) {
                    file->remove();
                    fail(tr("The download didn't match its published checksum, so it "
                            "wasn't installed. Try again later."));
                    return;
                }
                installDownloaded(file->fileName());
            });
}

void Updater::installDownloaded(const QString &path)
{
    if (selfUpdateMode() == Mode::WindowsInstaller) {
        // /RELAUNCH is ours (see yamr.iss / yapr.iss): reopen the app once
        // the files are replaced. The installer closes this instance if it
        // is still running when it gets there.
        const QStringList args = {QStringLiteral("/SILENT"), QStringLiteral("/SP-"),
                                  QStringLiteral("/SUPPRESSMSGBOXES"),
                                  QStringLiteral("/NORESTART"), QStringLiteral("/RELAUNCH")};
        if (!QProcess::startDetached(path, args)) {
            fail(tr("Couldn't start the installer at %1.").arg(QDir::toNativeSeparators(path)));
            return;
        }
        QTimer::singleShot(0, qApp, &QCoreApplication::quit);
        return;
    }

    // AppImage. A file still named as released (app-X.Y.Z-linux-x86_64.AppImage)
    // takes the new release's name; a renamed one keeps its name, so
    // launchers pointing at it keep working.
    const QFileInfo current(qEnvironmentVariable("APPIMAGE"));
    const QString releasedName = appName() + QLatin1Char('-') + currentVersion().toString()
        + assetSuffix();
    QString newName = current.fileName();
    if (current.fileName() == releasedName) {
        newName = QFileInfo(path).fileName(); // ".<asset>.part"
        newName.chop(5);
        newName.remove(0, 1);
    }
    const QString target = current.dir().filePath(newName);

    QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner
                                    | QFileDevice::ExeOwner | QFileDevice::ReadGroup
                                    | QFileDevice::ExeGroup | QFileDevice::ReadOther
                                    | QFileDevice::ExeOther);
    // rename() replaces atomically; the running AppImage stays mounted.
    if (std::rename(QFile::encodeName(path).constData(), QFile::encodeName(target).constData())
        != 0) {
        QFile::remove(path);
        fail(tr("Couldn't replace %1.").arg(current.filePath()));
        return;
    }
    if (target != current.absoluteFilePath())
        QFile::remove(current.absoluteFilePath());

    // Start the new one once this instance has let go of the single-instance
    // socket (main() closes it on aboutToQuit, before this runs).
    connect(qApp, &QCoreApplication::aboutToQuit, qApp, [target] {
        // The new AppImage's runtime sets its own; don't hand it ours.
        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        for (const char *name : {"APPIMAGE", "APPDIR", "ARGV0", "OWD"})
            env.remove(QString::fromLatin1(name));
        QProcess process;
        process.setProgram(target);
        process.setProcessEnvironment(env);
        process.startDetached();
    });
    QTimer::singleShot(0, qApp, &QCoreApplication::quit);
}

void Updater::fail(const QString &text)
{
    QMessageBox::warning(m_window, tr("Update"), text);
}
