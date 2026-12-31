#pragma once

#include <QIcon>
#include <QString>

// Toolbar and panel icons: Font Awesome Free SVGs (CC BY 4.0, see
// assets/fa/LICENSE.txt), the same set openscope and wsi-viewer use, so the
// apps look alike and identical on every platform instead of borrowing
// each desktop's icon theme. Rendered on demand at the exact size and
// device pixel ratio and tinted with the palette's text color (like CSS
// currentColor), so they stay sharp and follow light and dark.
//
// `name` is a file in assets/fa without the extension, e.g. "folder-open".
QIcon faIcon(const QString &name);
