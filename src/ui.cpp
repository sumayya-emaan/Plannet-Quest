// ui.cpp : flat 2D drawing on top of the 3D scene.
#include "ui.h"
#include "scene.h"
#include "nunito_font.h"
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <algorithm>
#include <cmath>
#include <map>
#include <sstream>
#include <vector>

#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"

static Colour rgb(int h, float a = 1) { return { ((h>>16)&255)/255.0f, ((h>>8)&255)/255.0f, (h&255)/255.0f, a }; }

const Theme THEME_COLOUR = { rgb(0x0B1437), rgb(0x1C2A5E), rgb(0xFFFFFF), rgb(0xC5CEEB), rgb(0xC5CEEB),
                             rgb(0xFFD23F), rgb(0x0B1437), rgb(0x2EC4B6), rgb(0xFF8C42), rgb(0x0B1437) };
const Theme THEME_HIGH_CONTRAST = { rgb(0x000000), rgb(0x000000), rgb(0xFFFFFF), rgb(0xFFFFFF), rgb(0xFFFFFF),
                                    rgb(0xFFFF00), rgb(0x000000), rgb(0xFFFFFF), rgb(0xFFFFFF), rgb(0x000000) };

// -------------------------------------------------------------------- text ---

// A picture of all the letters at one size.
struct Font { GLuint tex = 0; int size = 0; float pixels = 0, ascent = 0; stbtt_bakedchar letters[95]; };
static std::map<std::pair<int,int>, Font> fonts;

static Font& getFont(const Ui& ui, float size, Weight w) {
    int px = std::max(6, (int)std::lround(size * ui.scale));
    Font& f = fonts[{ (int)w, px }];
    if (f.tex) return f;
    const unsigned char* data = w == BOLD ? kNunitoBold : kNunitoBlack;
    f.size = 256;
    while (f.size < px * 11) f.size *= 2;
    std::vector<unsigned char> img(f.size * f.size);
    stbtt_fontinfo info;
    stbtt_InitFont(&info, data, 0);
    f.pixels = (float)px * stbtt_ScaleForMappingEmToPixels(&info, 1) / stbtt_ScaleForPixelHeight(&info, 1);
    stbtt_BakeFontBitmap(data, 0, f.pixels, img.data(), f.size, f.size, 32, 95, f.letters);
    int asc, desc, gap;
    stbtt_GetFontVMetrics(&info, &asc, &desc, &gap);
    f.ascent = asc * stbtt_ScaleForPixelHeight(&info, f.pixels);
    glGenTextures(1, &f.tex);
    glBindTexture(GL_TEXTURE_2D, f.tex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_ALPHA, f.size, f.size, 0, GL_ALPHA, GL_UNSIGNED_BYTE, img.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    return f;
}
void uiClearFonts() {
    for (auto& f : fonts) glDeleteTextures(1, &f.second.tex);
    fonts.clear();
}

float textWidth(const Ui& ui, const std::string& s, float size, Weight w) {
    Font& f = getFont(ui, size, w);
    float x = 0;
    for (char c : s) if (c >= 32 && c < 127) x += f.letters[c-32].xadvance;
    return x / ui.scale;
}

// (x, y) is the top left corner of the line of text.
void text(Ui& ui, const std::string& s, float x, float y, float size, Weight w, Colour c) {
    Font& f = getFont(ui, size, w);
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, f.tex);
    glColor4f(c.r, c.g, c.b, c.a);
    float px = std::round(x * ui.scale), py = std::round(y * ui.scale + f.ascent);
    glBegin(GL_QUADS);
    for (char ch : s) {
        if (ch < 32 || ch >= 127) continue;
        stbtt_aligned_quad q;
        stbtt_GetBakedQuad(f.letters, f.size, f.size, ch-32, &px, &py, &q, 1);
        glTexCoord2f(q.s0, q.t0); glVertex2f(q.x0/ui.scale, q.y0/ui.scale);
        glTexCoord2f(q.s1, q.t0); glVertex2f(q.x1/ui.scale, q.y0/ui.scale);
        glTexCoord2f(q.s1, q.t1); glVertex2f(q.x1/ui.scale, q.y1/ui.scale);
        glTexCoord2f(q.s0, q.t1); glVertex2f(q.x0/ui.scale, q.y1/ui.scale);
    }
    glEnd();
    glDisable(GL_TEXTURE_2D);
}
void textCentred(Ui& ui, const std::string& s, float cx, float y, float size, Weight w, Colour c) {
    text(ui, s, cx - textWidth(ui, s, size, w)/2, y, size, w, c);
}
float textWrapped(Ui& ui, const std::string& s, float x, float y, float width, float size, Weight w, Colour c, bool draw) {
    const float lineHeight = size * 1.36f, top = y;
    std::istringstream words(s);
    std::string word, line;
    while (words >> word) {
        std::string longer = line.empty() ? word : line + " " + word;
        if (!line.empty() && textWidth(ui, longer, size, w) > width) {
            if (draw) text(ui, line, x, y, size, w, c);
            y += lineHeight;
            line = word;
        } else line = longer;
    }
    if (draw) text(ui, line, x, y, size, w, c);
    return y + lineHeight - top;
}

// ------------------------------------------------------------------ shapes ---

void uiBegin(Ui& ui) {
    glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, VIEW_W, VIEW_H, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);  glLoadIdentity();
    ui.hovering = false;
}

static void roundedShape(float x, float y, float w, float h, float r, GLenum mode) {
    const float PI = 3.14159265f;
    r = std::min(r, std::min(w, h)/2);
    glBegin(mode);
    for (int corner = 0; corner < 4; corner++) {
        float cx = (corner == 0 || corner == 3) ? x+w-r : x+r;
        float cy = corner < 2 ? y+h-r : y+r;
        for (int i = 0; i <= 8; i++) {
            float a = (corner + i/8.0f) * PI/2;
            glVertex2f(cx + r*std::cos(a), cy + r*std::sin(a));
        }
    }
    glEnd();
}
void panel(float x, float y, float w, float h, float r, Colour fill, Colour line, float lw) {
    glColor4f(line.r, line.g, line.b, line.a); // the edge, then the inside on top of it
    roundedShape(x, y, w, h, r, GL_POLYGON);
    glColor4f(fill.r, fill.g, fill.b, fill.a);
    roundedShape(x+lw, y+lw, w-2*lw, h-2*lw, r-lw, GL_POLYGON);
}
void dim(float amount) {
    glColor4f(0, 0, 0, amount);
    glRectf(0, 0, VIEW_W, VIEW_H);
}
static void thickLine(float x1, float y1, float x2, float y2, float w) {
    float dx = x2-x1, dy = y2-y1, l = std::sqrt(dx*dx+dy*dy);
    dx *= w/2/l; dy *= w/2/l;
    glBegin(GL_QUADS);
    glVertex2f(x1-dy, y1+dx); glVertex2f(x2-dy, y2+dx); glVertex2f(x2+dy, y2-dx); glVertex2f(x1+dy, y1-dx);
    glEnd();
}
void tick(float x, float y, Colour c) {
    glColor4f(c.r, c.g, c.b, c.a);
    thickLine(x, y+9, x+8, y+17, 4);
    thickLine(x+6.6f, y+17, x+20, y+1, 4);
}
static void arrow(float cx, float cy, bool left, Colour c) {
    glColor4f(c.r, c.g, c.b, c.a);
    float d = left ? -1.0f : 1.0f;
    thickLine(cx-7, cy, cx+7, cy, 2.4f);
    thickLine(cx+d*7.8f, cy+0.8f, cx+d*2, cy-5, 2.4f);
    thickLine(cx+d*7.8f, cy-0.8f, cx+d*2, cy+5, 2.4f);
}

// ----------------------------------------------------------------- buttons ---

static const float BUTTON_H = 56;

static float keyWidth(const Ui& ui, const std::string& key) {
    return key[0] == '<' || key[0] == '>' ? 32 : textWidth(ui, key, 16, BOLD) + 16;
}
float buttonWidth(const Ui& ui, const std::string& label, const std::string& key) {
    return 36 + textWidth(ui, label, 20, BLACK) + 10 + keyWidth(ui, key);
}
// "<" and ">" mean the left and right arrow keys.
void keyCap(Ui& ui, const std::string& key, float x, float y, float w, float h, float size, Colour c) {
    glColor4f(c.r, c.g, c.b, c.a);
    glLineWidth(1.5f * ui.scale);
    roundedShape(x, y, w, h, 6, GL_LINE_LOOP);
    if (key == "<" || key == ">") arrow(x + w/2, y + h/2, key == "<", c);
    else if (key == "<>") { arrow(x + w/2 - 17, y + h/2, true, c); arrow(x + w/2 + 17, y + h/2, false, c); }
    else textCentred(ui, key, x + w/2, y + h/2 - size*0.69f, size, BOLD, c);
}

bool button(Ui& ui, const std::string& label, const std::string& keyName, int key, float x, float y, bool primary) {
    const Theme& t = ui.theme;
    const float w = buttonWidth(ui, label, keyName);
    const bool over = ui.active && ui.input.mouseX >= x && ui.input.mouseX <= x+w
                                && ui.input.mouseY >= y && ui.input.mouseY <= y+BUTTON_H;
    if (over) {
        ui.hovering = true;
        panel(x-5, y-5, w+10, BUTTON_H+10, 21, t.background, t.ink, 3); // ring shows what a click will hit
    }
    const Colour ink = primary ? t.onPrimary : t.ink;
    panel(x, y, w, BUTTON_H, 16, primary ? t.primary : t.surface, primary ? t.primary : t.line, 2);
    text(ui, label, x+18, y+14, 20, BLACK, ink);
    const float kw = keyWidth(ui, keyName);
    keyCap(ui, keyName, x+w-18-kw, y+14, kw, 28, 16, ink);

    if (!ui.active) return false;
    if (over && ui.input.clicked) { ui.input.clicked = false; return true; }
    const bool enterPad = key == GLFW_KEY_ENTER && ui.input.key == GLFW_KEY_KP_ENTER;
    if (ui.input.key && (ui.input.key == key || enterPad)) { ui.input.key = 0; return true; }
    return false;
}
