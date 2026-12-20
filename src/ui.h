// ui.h : text, panels and buttons. Positions are in the 1280 x 720 layout from Figma.
#pragma once
#include <string>

struct Colour { float r, g, b, a = 1; };

// The colours of the Figma "Colour" and "High contrast" modes.
struct Theme { Colour background, surface, ink, muted, line, primary, onPrimary, good, retry, onFeedback; };
extern const Theme THEME_COLOUR, THEME_HIGH_CONTRAST;

enum Weight { BOLD, BLACK };

// What the player did since the last frame. A key or a click is used once, then cleared.
struct Input {
    float mouseX = 0, mouseY = 0;
    bool  clicked = false;
    int   key = 0;        // GLFW key, 0 = none
};

struct Ui {
    Theme theme;
    Input input;
    bool  active = true;  // false for the buttons under an open panel
    bool  hovering = false;
    float scale = 1;      // window pixels per layout pixel, for sharp text
};

void  uiBegin(Ui& ui);    // switch OpenGL to flat 2D drawing
void  uiClearFonts();     // call when the window size changes

float textWidth(const Ui& ui, const std::string& s, float size, Weight w);
void  text(Ui& ui, const std::string& s, float x, float y, float size, Weight w, Colour c);
void  textCentred(Ui& ui, const std::string& s, float cx, float y, float size, Weight w, Colour c);
// Breaks long text into lines. Returns the height used. draw = false only measures.
float textWrapped(Ui& ui, const std::string& s, float x, float y, float width, float size, Weight w, Colour c, bool draw = true);

void  panel(float x, float y, float w, float h, float radius, Colour fill, Colour line, float lineWidth);
void  dim(float amount);  // darkens the game behind an open panel
void  tick(float x, float y, Colour c);

// A button that shows its key. Returns true if it was clicked OR its key was pressed,
// so the mouse and the keyboard can never do different things.
float buttonWidth(const Ui& ui, const std::string& label, const std::string& key);
bool  button(Ui& ui, const std::string& label, const std::string& keyName, int key, float x, float y, bool primary);
void  keyCap(Ui& ui, const std::string& keyName, float x, float y, float w, float h, float size, Colour c);
