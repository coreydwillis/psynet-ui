#pragma once

// CMakeLists.txt reads the version from here. It stays at 0 until both games have used the C ABI.
#define PSYNET_UI_VERSION_MAJOR 0
#define PSYNET_UI_VERSION_MINOR 1
#define PSYNET_UI_VERSION_PATCH 0

namespace psynet_ui {

// The version the library was built as, like "0.1.0". It can differ from the header's when they don't match.
const char* version();

} // namespace psynet_ui
