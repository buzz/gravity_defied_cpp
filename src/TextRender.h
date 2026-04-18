#pragma once

#include <string>
#include <vector>
#include <memory>

#include "IGameMenuElement.h"

class Micro;
class Font;
class Graphics;

class TextRender : public IGameMenuElement {
private:
    std::string text;
    static inline std::shared_ptr<Font> defaultFont;
    std::shared_ptr<Font> font;
    int dx = 0;
    int maxWidth = 100;
    bool isDrawSprite;
    int spriteNo;
    Micro* micro;

public:
    TextRender(std::string text, Micro* micro);
    static int getBaselinePosition();
    void setFont(std::shared_ptr<Font> font);
    static void setDefaultFont(std::shared_ptr<Font> font);
    void setMaxWidth(int w);
    void setText(std::string text);
    bool isNotTextRender();
    void menuElemMethod(int index);
    void render(Graphics* graphics, int y, int x);
    static std::vector<std::unique_ptr<TextRender>> makeMultilineTextRenders(std::string text, Micro* micro, int maxWidth);
    void setDx(int dx);
    void setDrawSprite(bool isDrawSprite, int spriteNo);
};
