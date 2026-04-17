#pragma once

#include <string>
#include <memory>
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>

#include <cmrc/cmrc.hpp>

class Font {
public:
    enum FontSize {
        SIZE_SMALL = 8,
        SIZE_MEDIUM = 0,
        SIZE_LARGE = 16
    };

    enum FontStyle {
        STYLE_PLAIN = TTF_STYLE_NORMAL,
        STYLE_BOLD = TTF_STYLE_BOLD,
        STYLE_ITALIC = TTF_STYLE_ITALIC
    };

    enum FontFace {
        FACE_SYSTEM = 0
    };

    Font(FontStyle style, FontSize pointSize);
    ~Font();

    int getBaselinePosition() const;
    int getHeight() const;
    TTF_Font* getTtfFont() const;
    int charWidth(char c);
    int stringWidth(const std::string& s);
    int substringWidth(const std::string& string, int offset, int len);

private:
    // RAII wrapper for static SDL_RWops resource
    struct FontResource {
        SDL_RWops* rwOps = nullptr;

        FontResource();
        ~FontResource();

        // Non-copyable
        FontResource(const FontResource&) = delete;
        FontResource& operator=(const FontResource&) = delete;

        SDL_RWops* get() const { return rwOps; }
    };

    static std::shared_ptr<FontResource>& getFontResource();

    std::shared_ptr<FontResource> fontResource; // Shared ownership of static resource
    TTF_Font* ttfFont;
    int height;

    static int getRealFontSize(FontSize size);
};