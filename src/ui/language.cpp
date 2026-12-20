#include "language.h"

namespace esgoto {

static Language g_language = Language::Portuguese;

void setLanguage(Language language) { g_language = language; }
Language language() { return g_language; }

Language chooseLanguage(const char* setting, bool systemIsPortuguese)
{
    const auto is = [&](char a, char b) { return (setting[0] | 32) == a && (setting[1] | 32) == b && !setting[2]; };
    if (setting[0] && is('p', 't')) return Language::Portuguese;
    if (setting[0] && is('e', 'n')) return Language::English;
    return systemIsPortuguese ? Language::Portuguese : Language::English;
}

}  // namespace esgoto
