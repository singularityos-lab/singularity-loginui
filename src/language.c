#include <libintl.h>
#include <stdbool.h>

#include "internal.h"

const char *lui_text(const char *text) {
    static bool bound;
    if (!bound) {
        bound = true;
        bindtextdomain(LOGINUI_DOMAIN, LOGINUI_LOCALEDIR);
        bind_textdomain_codeset(LOGINUI_DOMAIN, "UTF-8");
    }
    return dgettext(LOGINUI_DOMAIN, text);
}
