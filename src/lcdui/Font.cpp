#include "Font.h"

#include <stdexcept>
#include <mutex>

CMRC_DECLARE(assets);

Font::FontResource::FontResource()
{
    cmrc::embedded_filesystem internalFs = cmrc::assets::get_filesystem();
    cmrc::file fileData = internalFs.open("FontSansSerif.ttf");
    SDL_RWops* raw = SDL_RWFromConstMem(fileData.begin(), fileData.size());
    if (!raw) {
        throw std::runtime_error(SDL_GetError());
    }
    rwOps = raw;
}

Font::FontResource::~FontResource()
{
    if (rwOps) {
        SDL_FreeRW(rwOps);
        rwOps = nullptr;
    }
}

std::shared_ptr<Font::FontResource>& Font::getFontResource()
{
    // Thread-safe static local initialization (Meyers singleton)
    static std::shared_ptr<FontResource> instance = std::make_shared<FontResource>();
    return instance;
}

Font::Font(FontStyle style, FontSize pointSize)
{
    fontResource = getFontResource();

    int realSize = getRealFontSize(pointSize);
    // Use SDL_FALSE so TTF_CloseFont doesn't free the RWops
    // The RWops is managed by FontResource shared_ptr
    TTF_Font* font = TTF_OpenFontRW(fontResource->get(), SDL_FALSE, realSize);
    if (!font) {
        throw std::runtime_error(TTF_GetError());
    }
    TTF_SetFontStyle(font, style);
    this->ttfFont = font;
    this->height = realSize;
}

Font::~Font()
{
    TTF_CloseFont(ttfFont);
    // fontResource shared_ptr automatically manages cleanup
    // When last Font is destroyed, fontResourceInstance will be freed
    // and FontResource destructor will clean up rwOps
}

int Font::getBaselinePosition() const
{
    return height;
}

int Font::getHeight() const
{
    return height;
}

TTF_Font* Font::getTtfFont() const
{
    return ttfFont;
}

int Font::charWidth(char c)
{
    return stringWidth(std::string(1, c));
}

int Font::stringWidth(const std::string& s)
{
    int width, height;
    if (TTF_SizeText(ttfFont, s.c_str(), &width, &height) == -1)
        throw std::runtime_error(TTF_GetError());
    return width;
}

int Font::substringWidth(const std::string& string, int offset, int len)
{
    return stringWidth(string.substr(offset, len));
}

int Font::getRealFontSize(FontSize size)
{
    switch (size) {
    case SIZE_LARGE:
        return 32;
    case SIZE_MEDIUM:
        return 16;
    case SIZE_SMALL:
        return 12;
    default:
        throw std::runtime_error("unknown font size: " + std::to_string(size));
    }
}
