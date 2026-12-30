#pragma once

class QApplication;

namespace Theme {
// Applies the same style, palette, font and style sheet on every platform.
void apply(QApplication& app);
}
