#pragma once
// Idioma dos textos mostrados ao jogador.

namespace esgoto {

enum class Language { Portuguese, English };

void setLanguage(Language language);
Language language();

// O texto no idioma atual.
inline const char* tr(const char* portuguese, const char* english)
{
    return language() == Language::English ? english : portuguese;
}

// "pt", "en" ou qualquer outra coisa, que segue o idioma do sistema.
Language chooseLanguage(const char* setting, bool systemIsPortuguese);

}  // namespace esgoto
