#include "psynet_ui/version.h"

#define PSYNET_UI_TEXT_OF(x) #x
#define PSYNET_UI_TEXT(x) PSYNET_UI_TEXT_OF(x)

namespace psynet_ui {

const char* version() {
    return PSYNET_UI_TEXT(PSYNET_UI_VERSION_MAJOR) "." PSYNET_UI_TEXT(PSYNET_UI_VERSION_MINOR) "." PSYNET_UI_TEXT(PSYNET_UI_VERSION_PATCH);
}

} // namespace psynet_ui
