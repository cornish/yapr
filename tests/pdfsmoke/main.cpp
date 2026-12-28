// Renders every page of each PDF given on the command line with QtPdf.
// A broken PDF engine build crashes here (e.g. heap corruption decoding
// JPEG 2000), so a non-zero exit or a crash means "don't ship this QtPdf".
//
//   pdfsmoke file.pdf [more.pdf ...]
#include <QGuiApplication>
#include <QImage>
#include <QPdfDocument>
#include <cstdio>

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    std::printf("Qt %s\n", qVersion());
    int failures = 0;
    for (const QString &path : app.arguments().mid(1)) {
        QPdfDocument doc;
        if (doc.load(path) != QPdfDocument::Error::None) {
            std::printf("FAIL %s: could not load\n", qPrintable(path));
            ++failures;
            continue;
        }
        for (int i = 0; i < doc.pageCount(); ++i) {
            std::printf("render %s page %d...\n", qPrintable(path), i + 1);
            std::fflush(stdout);
            const QSize size = (doc.pagePointSize(i) * 2).toSize();
            const QImage image = doc.render(i, size);
            if (image.isNull()) {
                std::printf("FAIL %s page %d: null image\n", qPrintable(path), i + 1);
                ++failures;
            }
        }
        std::printf("ok %s (%d pages)\n", qPrintable(path), doc.pageCount());
        std::fflush(stdout);
    }
    return failures ? 1 : 0;
}
