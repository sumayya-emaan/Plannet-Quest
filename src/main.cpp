// main.cpp : Planet Quest, a 3D planet quiz for children aged 8 to 10.
// CS-337 Lab 14. C++, GLFW, GLAD, OpenGL compatibility profile.
//
// Keys:  Left / Right fly    Enter choose or go on    A all planets
//        Space pause         M map       C contrast   T tip       H help
//        L look at moons     B back to the planet
//        S start again and Esc home (in the Pause panel)
#include <glad/glad.h>   // GLAD must come before GLFW
#include <GLFW/glfw3.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <string>
#include "game_data.h"
#include "scene.h"
#include "ui.h"

enum class Screen { Home, Question, Correct, Done };
enum class Panel  { None, Help, Pause, Tip, Wrong, Map };

struct Game {
    Screen screen = Screen::Home;
    Panel  open   = Panel::None;
    int question  = 0;
    int at        = -1;     // the planet the player is at, -1 = looking at all planets
    int moon      = -1;     // the moon the player is looking at, -1 = none
    int score     = 0;
    int wrong     = 0;      // wrong tries on this question
    int points    = 0;      // points won on this question
    int tips      = 0;
    float seconds = 0;      // time spent on this question, without pauses
    int player    = 0;      // counts rounds, for the log file

    Camera from = cameraAllPlanets(), now = cameraAllPlanets();
    bool   flyOver = false;
    float  fly  = 1;        // 0 = just took off, 1 = arrived
};

static Game  game;
static Scene scene;
static Ui    ui;
static int   viewX = 0, viewY = 0, viewW = 1280, viewH = 720; // the 16:9 area in the window
static const float FLY_SECONDS = 0.9f;

// ---------------------------------------------------------------- actions ---

static void startFlight() { game.from = game.now; game.fly = 0; game.flyOver = false; }

static void flyTo(int planet) { // -1 = all planets
    game.at = planet;
    game.moon = -1;
    sceneLookAtMoon(scene, -1);
    startFlight();
}
static void flyToMoon(int moon) { // -1 = back to its planet
    game.moon = moon;
    sceneLookAtMoon(scene, moon);
    startFlight();
    game.flyOver = true;
}
static int nextMoon() { // the next moon of this planet, or -1 if it has none in the game
    for (int k = 1; k <= MOON_COUNT; k++) {
        const int m = (game.moon + k + MOON_COUNT) % MOON_COUNT;
        if (MOONS[m].planet == game.at) return m;
    }
    return -1;
}
static void startQuestion(int q) {
    game.screen = Screen::Question;
    game.open = Panel::None;
    game.question = q;
    game.wrong = game.tips = 0;
    game.seconds = 0;
    flyTo(-1);
}
static void startRound() {
    game.score = 0;
    game.player++;
    startQuestion(0);
}
static void goHome() {
    game.screen = Screen::Home;
    game.open = Panel::None;
    game.score = 0;
    game.at = game.moon = -1;
    sceneLookAtMoon(scene, -1);
}
static void toggleContrast() {
    scene.highContrast = !scene.highContrast;
    ui.theme = scene.highContrast ? THEME_HIGH_CONTRAST : THEME_COLOUR;
}
// Saves one line for each question. Useful for the usability test table.
static void saveResult() {
    const char* name = "planet_quest_log.csv";
    FILE* f = std::fopen(name, "r");
    const bool isNew = f == nullptr;
    if (f) std::fclose(f);
    f = std::fopen(name, "a");
    if (!f) return;
    if (isNew) std::fprintf(f, "date and time,round,question,seconds,wrong tries,tips used,points,high contrast\n");
    char when[32];
    const std::time_t t = std::time(nullptr);
    std::strftime(when, sizeof when, "%Y-%m-%d %H:%M", std::localtime(&t));
    std::fprintf(f, "%s,%d,%d,%.1f,%d,%d,%d,%s\n", when, game.player, game.question + 1, game.seconds,
                 game.wrong, game.tips, game.points, scene.highContrast ? "on" : "off");
    std::fclose(f);
}
static void choosePlanet() {
    if (game.at == QUESTIONS[game.question].answer) {
        game.points = game.wrong == 0 ? POINTS_FIRST_TRY : POINTS_LATER_TRY;
        game.score += game.points;
        game.screen = Screen::Correct;
        saveResult();
        startFlight();      // the camera moves the planet to the left of the message
    } else {
        game.wrong++;
        game.open = Panel::Wrong;
    }
}
static void nextQuestion() {
    if (game.question + 1 < QUESTION_COUNT) startQuestion(game.question + 1);
    else game.screen = Screen::Done;
}

// ------------------------------------------------------------- movement ---

static void update(float dt) {
    const bool paused = game.open == Panel::Pause;   // Pause stops everything that moves
    if (!paused) sceneUpdate(scene, dt);
    if (game.screen == Screen::Question && !paused) game.seconds += dt;

    // The planets leave their line and spread out on their orbits while the map is open.
    const float goal = game.open == Panel::Map ? 1.0f : 0.0f;
    const float change = dt / 1.2f;
    scene.mapAmount += std::max(-change, std::min(change, goal - scene.mapAmount));
    scene.mapView = game.open == Panel::Map;         // orthographic for the map, else perspective

    // At a planet the others go darker. On the map and the first view all are bright.
    if (game.at >= 0) scene.focus = game.at;
    const float focusGoal = game.at >= 0 && !scene.mapView ? 1.0f : 0.0f;
    scene.focusAmount += std::max(-dt/0.6f, std::min(dt/0.6f, focusGoal - scene.focusAmount));

    // Camera flight. Smooth start and smooth stop.
    Camera to = cameraAllPlanets();
    if (game.at >= 0) {
        const float size = PLANETS[game.at].closeSize;
        if (game.screen == Screen::Correct) to = cameraAtPlanet(scene, game.at, 330, 370, size, 0);
        else if (game.moon >= 0)            to = cameraAtMoon(scene, game.moon, 640, 280, 110);
        else                                to = cameraAtPlanet(scene, game.at, 640, 300, size, 0);
    }
    if (!paused) game.fly = std::min(1.0f, game.fly + dt / FLY_SECONDS);
    const float t = game.fly * game.fly * (3 - 2 * game.fly);
    game.now = cameraMix(game.from, to, t);
    // On the way to or from a moon the camera rises a little, to fly over the planet.
    if (game.flyOver) game.now.eye.y += std::sin(3.14159f * t) * PLANETS[game.at].radius * 1.8f;
}

// ------------------------------------------------------- parts of the screen ---

static void drawTopBar() {
    const Theme& t = ui.theme;
    panel(24, 24, 800, 84, 16, t.surface, t.line, 2);
    text(ui, "Question " + std::to_string(game.question + 1) + " of " + std::to_string(QUESTION_COUNT), 46, 33, 18, BOLD, t.muted);
    text(ui, QUESTIONS[game.question].text, 46, 56, 30, BLACK, t.ink);
    panel(1056, 24, 200, 84, 16, t.surface, t.line, 2);
    text(ui, "Score", 1080, 51, 22, BOLD, t.muted);
    const std::string s = std::to_string(game.score);
    text(ui, s, 1232 - textWidth(ui, s, 36, BLACK), 41, 36, BLACK, t.ink);
}

static void drawControlBar() {
    float x = 24;
    const float y = 640, gap = 12;
    auto add = [&](const char* label, const char* keyName, int key) {
        const bool used = button(ui, label, keyName, key, x, y, false);
        x += buttonWidth(ui, label, keyName) + gap;
        return used;
    };
    if (add("Tip", "T", GLFW_KEY_T))           { game.open = Panel::Tip; game.tips++; }
    if (add("Map", "M", GLFW_KEY_M))           game.open = Panel::Map;
    if (add("Contrast", "C", GLFW_KEY_C))      toggleContrast();
    if (add("Pause", "Space", GLFW_KEY_SPACE)) game.open = Panel::Pause;
    if (add("Help", "H", GLFW_KEY_H))          game.open = Panel::Help;
    if (game.at >= 0 && add("All planets", "A", GLFW_KEY_A)) flyTo(-1);
    if (game.at >= 0 && nextMoon() >= 0) {
        const bool more = game.moon >= 0 && nextMoon() != game.moon;
        if (game.moon < 0 || more)
            if (add(more ? "Look at next moon" : "Look at moons", "L", GLFW_KEY_L)) flyToMoon(nextMoon());
    }
}

// Map and Contrast for the screens without the full control bar. They sit in the same
// place as in the full bar, so the player finds them where they were before.
static void drawMapAndContrast(bool withMap) {
    float x = 24 + buttonWidth(ui, "Tip", "T") + 12;
    if (withMap && button(ui, "Map", "M", GLFW_KEY_M, x, 640, false)) game.open = Panel::Map;
    x += buttonWidth(ui, "Map", "M") + 12;
    if (button(ui, "Contrast", "C", GLFW_KEY_C, x, 640, false)) toggleContrast();
}

// The planet under the mouse, or -1. Small planets get a bigger area, so they are easy to hit.
static int planetUnderMouse() {
    int best = -1;
    float bestDistance = 1e9f;
    for (int i = 0; i < PLANET_COUNT; i++) {
        const ScreenPoint p = planetOnScreen(i);
        const float d = std::hypot(ui.input.mouseX - p.x, ui.input.mouseY - p.y);
        if (d < std::max(28.0f, p.radius) && d < bestDistance) { best = i; bestDistance = d; }
    }
    return best;
}

// The moon under the mouse, or -1.
static int moonUnderMouse() {
    int best = -1;
    float bestDistance = 1e9f;
    for (int m = 0; m < MOON_COUNT; m++) {
        const ScreenPoint p = moonOnScreen(m);
        if (p.radius <= 0 || m == game.moon) continue;
        const float d = std::hypot(ui.input.mouseX - p.x, ui.input.mouseY - p.y);
        const float area = game.at >= 0 ? 22.0f : 9.0f;       // small in the first view, so planets stay easy to hit
        if (d < std::max(area, p.radius + 4) && d < bestDistance) { best = m; bestDistance = d; }
    }
    return best;
}
static std::string moonTitle(int m) {
    const std::string planet = PLANETS[MOONS[m].planet].name;
    if (MOONS[m].planet == EARTH) return std::string(MOONS[m].name) + ", Earth's only moon";
    return std::string(MOONS[m].name) + ", a moon of " + planet;
}
static void nameTag(const std::string& name, float cx, float y) {
    const float w = textWidth(ui, name, 18, BOLD);
    Colour back = ui.theme.background;
    back.a = 0.75f;
    panel(cx - w/2 - 8, y - 2, w + 16, 28, 8, back, back, 0);
    textCentred(ui, name, cx, y, 18, BOLD, ui.theme.ink);
}

static void drawQuestion() {
    const Theme& t = ui.theme;
    const bool arrived = game.fly >= 1;
    const bool playing = ui.active;

    if (game.at < 0) {                                        // all planets
        if (arrived) {
            for (int i = 0; i < PLANET_COUNT; i++) {
                const ScreenPoint p = planetOnScreen(i);
                const float lower = (i == VENUS || i == MARS) ? 26.0f : 6.0f; // keeps names apart
                textCentred(ui, PLANETS[i].name, p.x, p.y + p.radius + lower, 18, BOLD, t.ink);
            }
            const ScreenPoint sun = planetOnScreen(-1);
            text(ui, "Sun", 24, sun.y + sun.radius + 6, 22, BLACK, t.ink);
        }
        drawTopBar();
        drawControlBar();
        const float w = buttonWidth(ui, "Start flying", ">");
        if (button(ui, "Start flying", ">", GLFW_KEY_RIGHT, 1256 - w, 640, true)) flyTo(0);
    } else {                                                  // at one planet
        const int here = game.at;
        drawTopBar();
        drawControlBar();
        if (here > 0 && button(ui, PLANETS[here-1].name, "<", GLFW_KEY_LEFT, 24, 272, false)) flyTo(here - 1);
        if (here < PLANET_COUNT - 1) {
            const float w = buttonWidth(ui, PLANETS[here+1].name, ">");
            if (button(ui, PLANETS[here+1].name, ">", GLFW_KEY_RIGHT, 1256 - w, 272, false)) flyTo(here + 1);
        }
        if (arrived && game.moon < 0) {                       // names of the moons
            for (int m = 0, k = 0; m < MOON_COUNT; m++) {
                if (MOONS[m].planet != here) continue;
                const ScreenPoint p = moonOnScreen(m);
                const bool above = k++ % 2 == 1;              // every second name goes above, to keep them apart
                if (p.radius > 0) nameTag(MOONS[m].name, p.x, above ? p.y - p.radius - 30 : p.y + p.radius + 6);
            }
        }
        if (game.moon >= 0) {                                 // looking at a moon
            const Moon& moon = MOONS[game.moon];
            const std::string title = moonTitle(game.moon);
            const float w = std::max(textWidth(ui, title, 30, BLACK), textWidth(ui, moon.fact, 22, BOLD)) + 56;
            panel(640 - w/2, 436, w, 96, 16, t.surface, t.line, 2);
            textCentred(ui, title, 640, 446, 30, BLACK, t.ink);
            textCentred(ui, moon.fact, 640, 490, 22, BOLD, t.muted);
            const std::string back = std::string("Back to ") + PLANETS[here].name;
            if (button(ui, back, "B", GLFW_KEY_B, 640 - buttonWidth(ui, back, "B")/2, 550, true)) flyToMoon(-1);
        } else {
        const std::string place = std::string(arrived ? "You are at " : "Flying to ") + PLANETS[here].name;
        const float pw = textWidth(ui, place, 30, BLACK);
        panel(640 - pw/2 - 18, 476, pw + 36, 46, 14, t.background, t.background, 0);
        textCentred(ui, place, 640, 478, 30, BLACK, t.ink);
        const std::string choose = std::string("Choose ") + PLANETS[here].name;
        if (button(ui, choose, "Enter", GLFW_KEY_ENTER, 640 - buttonWidth(ui, choose, "Enter")/2, 534, true)
            && game.at == here) choosePlanet();
        }
    }

    // Clicking on the planets themselves. This comes after the buttons, so a button wins.
    if (!playing || game.open != Panel::None || game.screen != Screen::Question) return;
    const int moon = moonUnderMouse();
    if (moon >= 0) {
        ui.hovering = true;
        const ScreenPoint p = moonOnScreen(moon);
        if (game.at < 0) nameTag(moonTitle(moon), p.x, p.y - p.radius - 34);
        if (ui.input.clicked) {
            ui.input.clicked = false;
            if (game.at == MOONS[moon].planet) flyToMoon(moon);
            else flyTo(MOONS[moon].planet);                   // first go to its planet
        }
        return;
    }
    const int under = planetUnderMouse();
    if (under >= 0) ui.hovering = true;
    if (under >= 0 && ui.input.clicked) {
        ui.input.clicked = false;
        if (game.moon >= 0 && under == game.at) flyToMoon(-1);
        else if (under != game.at) flyTo(under);
        else if (arrived) choosePlanet(); // a quick double click must not choose by accident
    }
}

static void drawTag(const std::string& label, float x, float y, Colour fill, bool withTick) {
    const float left = withTick ? 46.0f : 16.0f;
    panel(x, y, left + textWidth(ui, label, 24, BLACK) + 16, 48, 12, fill, fill, 0);
    if (withTick) tick(x + 16, y + 15, ui.theme.onFeedback);
    text(ui, label, x + left, y + 8, 24, BLACK, ui.theme.onFeedback);
}

static void drawCorrect() {
    const Theme& t = ui.theme;
    const Question& q = QUESTIONS[game.question];
    drawTopBar();
    const float x = 680, w = 576, in = x + 32, width = w - 64;
    const float titleH = textWrapped(ui, q.correct, 0, 0, width, 34, BLACK, t.ink, false);
    const float factH  = textWrapped(ui, q.fact, 0, 0, width, 22, BOLD, t.muted, false);
    const float h = 32 + 48 + 18 + titleH + 12 + factH + 18 + 33 + 22 + 56 + 32;
    float y = 370 - h/2;
    panel(x, y, w, h, 24, t.surface, t.line, 2);
    y += 32;       drawTag("Correct!", in, y, t.good, true);
    y += 48 + 18;  textWrapped(ui, q.correct, in, y, width, 34, BLACK, t.ink);
    y += titleH + 12; textWrapped(ui, q.fact, in, y, width, 22, BOLD, t.muted);
    y += factH + 18;  text(ui, "You won " + std::to_string(game.points) + " points", in, y, 24, BLACK, t.ink);
    y += 33 + 22;
    const bool last = game.question + 1 == QUESTION_COUNT;
    if (button(ui, last ? "See my score" : "Next question", "Enter", GLFW_KEY_ENTER, in, y, true)) nextQuestion();
    drawMapAndContrast(true);
}

static void drawHome() {
    const Theme& t = ui.theme;
    text(ui, "Planet Quest", 72, 150, 84, BLACK, t.ink);
    textWrapped(ui, "Read the question, fly to the right planet and choose it.", 76, 270, 480, 26, BOLD, t.muted);
    if (button(ui, "Start", "Enter", GLFW_KEY_ENTER, 76, 380, true)) startRound();
    if (button(ui, "How to play", "H", GLFW_KEY_H, 76, 456, false))  game.open = Panel::Help;
    if (button(ui, scene.highContrast ? "High contrast: On" : "High contrast: Off", "C", GLFW_KEY_C, 76, 532, false)) toggleContrast();
}

static void drawDone() {
    const Theme& t = ui.theme;
    textCentred(ui, "Mission complete!", 640, 72, 64, BLACK, t.ink);
    const std::string a = "Your score ", b = std::to_string(game.score), c = " out of " + std::to_string(QUESTION_COUNT * POINTS_FIRST_TRY);
    const float wa = textWidth(ui, a, 30, BLACK), wb = textWidth(ui, b, 48, BLACK), wc = textWidth(ui, c, 30, BLACK);
    float x = 640 - (wa + wb + wc)/2;
    text(ui, a, x, 185, 30, BLACK, t.muted);
    text(ui, b, x + wa, 167, 48, BLACK, t.ink);
    text(ui, c, x + wa + wb, 185, 30, BLACK, t.muted);
    for (int i = 0; i < QUESTION_COUNT; i++) {
        const float cx = 300 + i * 340.0f;
        textCentred(ui, PLANETS[QUESTIONS[i].answer].name, cx, 478, 26, BLACK, t.ink);
        textCentred(ui, QUESTIONS[i].found, cx, 514, 20, BOLD, t.muted);
    }
    const float w1 = buttonWidth(ui, "Play again", "Enter"), w2 = buttonWidth(ui, "Home", "Esc");
    x = 640 - (w1 + 16 + w2)/2;
    if (button(ui, "Play again", "Enter", GLFW_KEY_ENTER, x, 562, true)) startRound();
    if (button(ui, "Home", "Esc", GLFW_KEY_ESCAPE, x + w1 + 16, 562, false)) goHome();
    drawMapAndContrast(true);
}

// --------------------------------------------------------- panels on top ---

static void drawHelpPanel() {
    const Theme& t = ui.theme;
    static const char* rows[][2] = {
        { "<>", "Fly to the planet before or after" }, { "Enter", "Choose the planet you are at" },
        { "A", "Go back and see all planets" },        { "T", "Get a tip" },
        { "M", "See the map from above" },             { "C", "Turn high contrast on or off" },
        { "Space", "Pause" },                          { "L", "Look at the moons of Earth and Jupiter" } };
    panel(260, 62, 760, 596, 24, t.surface, t.line, 3);
    text(ui, "How to play", 296, 96, 36, BLACK, t.ink);
    float y = 160;
    for (auto& r : rows) {
        keyCap(ui, r[0], 296, y, 96, 36, 20, t.ink);
        text(ui, r[1], 412, y + 3, 22, BOLD, t.ink);
        y += 45;
    }
    text(ui, "With a mouse: click a planet to fly to it, then click it again to choose it.", 296, y, 20, BOLD, t.muted);
    if (button(ui, "Got it", "Enter", GLFW_KEY_ENTER, 296, 566, true)) game.open = Panel::None;
}

static void drawPausePanel() {
    const Theme& t = ui.theme;
    panel(360, 98, 560, 524, 24, t.surface, t.line, 3);
    text(ui, "Paused", 396, 130, 36, BLACK, t.ink);
    text(ui, "The planets have stopped. Your score is safe.", 396, 190, 22, BOLD, t.muted);
    if (button(ui, "Resume", "Space", GLFW_KEY_SPACE, 396, 242, true))      game.open = Panel::None;
    if (button(ui, "How to play", "H", GLFW_KEY_H, 396, 318, false))        game.open = Panel::Help;
    if (button(ui, "Start again", "S", GLFW_KEY_S, 396, 394, false))        startRound();
    if (button(ui, "Go to home", "Esc", GLFW_KEY_ESCAPE, 396, 470, false))  goHome();
    textWrapped(ui, "Start again and Go to home set your score back to 0.", 396, 548, 490, 20, BOLD, t.muted);
}

static void drawTipPanel() {
    const Theme& t = ui.theme;
    const char* tip = QUESTIONS[game.question].tip;
    const float bodyH = textWrapped(ui, tip, 0, 0, 548, 22, BOLD, t.muted, false);
    const float h = 36 + 50 + 16 + bodyH + 22 + 56 + 36, y = 360 - h/2;
    panel(330, y, 620, h, 24, t.surface, t.line, 3);
    text(ui, "Tip", 366, y + 34, 36, BLACK, t.ink);
    textWrapped(ui, tip, 366, y + 102, 548, 22, BOLD, t.muted);
    if (button(ui, "Got it", "Enter", GLFW_KEY_ENTER, 366, y + 102 + bodyH + 22, true)) game.open = Panel::None;
}

static void drawWrongPanel() {
    const Theme& t = ui.theme;
    const std::string body = std::string(PLANETS[game.at].fact) + " You can still win "
                           + std::to_string(POINTS_LATER_TRY) + " points. Press T if you want a tip.";
    const float bodyH = textWrapped(ui, body, 0, 0, 568, 22, BOLD, t.muted, false);
    const float h = 36 + 48 + 18 + 50 + 14 + bodyH + 22 + 56 + 36;
    float y = 360 - h/2;
    panel(320, y, 640, h, 24, t.surface, t.line, 3);
    y += 36;      drawTag("Not this one", 356, y, t.retry, false);
    y += 48 + 18; text(ui, std::string("That is ") + PLANETS[game.at].name + ".", 356, y, 36, BLACK, t.ink);
    y += 50 + 14; textWrapped(ui, body, 356, y, 568, 22, BOLD, t.muted);
    y += bodyH + 22;
    if (button(ui, "Try again", "Enter", GLFW_KEY_ENTER, 356, y, true)) game.open = Panel::None;
    if (button(ui, "Tip", "T", GLFW_KEY_T, 356 + buttonWidth(ui, "Try again", "Enter") + 14, y, false)) { game.open = Panel::Tip; game.tips++; }
}

static void drawMapPanel() {
    const Theme& t = ui.theme;
    const ScreenPoint sun = planetOnScreen(-1);
    float boxX[PLANET_COUNT], boxY[PLANET_COUNT], boxW[PLANET_COUNT]; // where the names are
    for (int i = 0; i < PLANET_COUNT; i++) {              // names go on the side away from the Sun
        const ScreenPoint p = planetOnScreen(i);
        const float gap = p.radius * (i == SATURN ? 2.0f : 1.0f) + 6;
        const float w = textWidth(ui, PLANETS[i].name, 18, BLACK);
        float x = p.x >= sun.x ? p.x + gap : p.x - gap - w, y = p.y - 12;
        // If this name would touch one that is already there, move it up or down.
        for (int tries = 0; tries < 2; tries++)
            for (int k = 0; k < i; k++)
                if (x < boxX[k] + boxW[k] + 4 && boxX[k] < x + w + 4 && std::fabs(y - boxY[k]) < 21)
                    y = y >= boxY[k] ? boxY[k] + 21 : boxY[k] - 21;
        boxX[i] = x; boxY[i] = y; boxW[i] = w;
        text(ui, PLANETS[i].name, x, y, 18, BLACK, t.ink);
    }
    textCentred(ui, "Sun", sun.x, sun.y - 12, 18, BLACK, scene.highContrast ? t.ink : t.onPrimary);
    text(ui, "Map from above", 32, 24, 36, BLACK, t.ink);
    textWrapped(ui, "This view is flat. It shows the planets going round the Sun.", 32, 80, 250, 20, BOLD, t.muted);
    const float w = buttonWidth(ui, "Back to game", "M");
    if (button(ui, "Back to game", "M", GLFW_KEY_M, 1256 - w, 640, true)) game.open = Panel::None;
    drawMapAndContrast(false);
}

// ------------------------------------------------------------- one frame ---

static void draw() {
    const Colour b = ui.theme.background;
    glViewport(viewX, viewY, viewW, viewH);
    glClearColor(b.r, b.g, b.b, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    // 3D first
    if (game.screen == Screen::Home) {
        drawStars(scene);
        drawPlanetAt(scene, SATURN, 920, 340, 140);
        drawPlanetAt(scene, EARTH, 1130, 590, 50);
        drawPlanetAt(scene, MERCURY, 700, 600, 28);
        drawPlanetAt(scene, NEPTUNE, 1160, 100, 45);
    } else if (game.screen == Screen::Done && game.open != Panel::Map) {
        drawStars(scene);
        for (int i = 0; i < QUESTION_COUNT; i++) {
            const int p = QUESTIONS[i].answer;
            drawPlanetAt(scene, p, 300 + i * 340.0f, 360, PLANETS[p].radius * 100); // same sizes as in the game
        }
    } else {
        drawSpace(scene, game.now);
    }

    // then the flat 2D layer
    uiBegin(ui);
    const Panel open = game.open;        // a button may change game.open while we draw
    ui.active = open == Panel::None;
    if (open != Panel::Map) {
        switch (game.screen) {
            case Screen::Home:     drawHome();     break;
            case Screen::Question: drawQuestion(); break;
            case Screen::Correct:  drawCorrect();  break;
            case Screen::Done:     drawDone();     break;
        }
    }
    ui.active = true;
    if (open != Panel::None && open != Panel::Map) dim(0.65f);
    switch (open) {
        case Panel::Help:  drawHelpPanel();  break;
        case Panel::Pause: drawPausePanel(); break;
        case Panel::Tip:   drawTipPanel();   break;
        case Panel::Wrong: drawWrongPanel(); break;
        case Panel::Map:   drawMapPanel();   break;
        case Panel::None:  break;
    }

    // C also works on screens that have no Contrast button.
    if (ui.input.key == GLFW_KEY_C) { ui.input.key = 0; toggleContrast(); }
}

// -------------------------------------------------------- window and input ---

static void onKey(GLFWwindow*, int key, int, int action, int) {
    if (action == GLFW_PRESS) ui.input.key = key;
}
static void onMouseButton(GLFWwindow*, int button, int action, int) {
    if (button == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_PRESS) ui.input.clicked = true;
}
static void onError(int, const char* message) { std::fprintf(stderr, "GLFW error: %s\n", message); }

// Keeps the picture 16:9 when the window is resized, and turns mouse pixels into layout units.
static void updateView(GLFWwindow* window) {
    int fw, fh, ww, wh;
    glfwGetFramebufferSize(window, &fw, &fh);
    glfwGetWindowSize(window, &ww, &wh);
    if (fw <= 0 || fh <= 0 || ww <= 0 || wh <= 0) return; // minimised
    const float scale = std::min(fw / VIEW_W, fh / VIEW_H);
    viewW = (int)(VIEW_W * scale);
    viewH = (int)(VIEW_H * scale);
    viewX = (fw - viewW) / 2;
    viewY = (fh - viewH) / 2;
    if (scale != ui.scale) { ui.scale = scale; uiClearFonts(); }
    double mx, my;
    glfwGetCursorPos(window, &mx, &my);
    ui.input.mouseX = ((float)mx * fw / ww - viewX) / scale;
    ui.input.mouseY = ((float)my * fh / wh - viewY) / scale;
}

int main() {
    glfwSetErrorCallback(onError);
    if (!glfwInit()) return 1;

    // Version 2.1 has both the classic functions from the lectures and textures.
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 2);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 1);
    glfwWindowHint(GLFW_SAMPLES, 4); // smooth edges

    // Open as a 16:9 window that fits the screen.
    int wx, wy, ww = 1280, wh = 800;
    if (GLFWmonitor* monitor = glfwGetPrimaryMonitor()) glfwGetMonitorWorkarea(monitor, &wx, &wy, &ww, &wh);
    const float fit = std::min(ww * 0.9f / VIEW_W, wh * 0.88f / VIEW_H);
    GLFWwindow* window = glfwCreateWindow((int)(VIEW_W * fit), (int)(VIEW_H * fit), "Planet Quest", nullptr, nullptr);
    if (!window) { glfwTerminate(); return 1; }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::fprintf(stderr, "Could not load OpenGL.\n");
        glfwTerminate();
        return 1;
    }
    glfwSetKeyCallback(window, onKey);
    glfwSetMouseButtonCallback(window, onMouseButton);
    glfwSetWindowAspectRatio(window, 16, 9);
    GLFWcursor* hand = glfwCreateStandardCursor(GLFW_HAND_CURSOR);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_MULTISAMPLE);
    ui.theme = THEME_COLOUR;
    sceneInit();

    double last = glfwGetTime();
    while (!glfwWindowShouldClose(window)) {
        const double time = glfwGetTime();
        const float dt = std::min(0.1f, (float)(time - last)); // same speed on a slow or fast computer
        last = time;

        ui.input.key = 0;
        ui.input.clicked = false;
        glfwPollEvents();
        updateView(window);
        update(dt);
        draw();
        glfwSetCursor(window, ui.hovering ? hand : nullptr);
        glfwSwapBuffers(window);
    }
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
