// scene.h : everything in 3D (camera, light, Sun, planets, moons, rings, stars).
#pragma once
#include "game_data.h"

struct Vec3 { float x, y, z; };

// The picture is always laid out as 1280 x 720, like the Figma frames.
static const float VIEW_W = 1280.0f;
static const float VIEW_H = 720.0f;

struct Camera {
    Vec3 eye;    // where the camera is
    Vec3 target; // the point it looks at
};

struct ScreenPoint { float x, y, radius; };

struct Scene {
    float time = 0;          // seconds of movement so far (stops when paused)
    float moonTime = 0;      // the same for the moons, which slow down while one is looked at
    float mapAmount = 0;     // 0 = planets in a line, 1 = planets on their orbits
    int   focus = -1;        // the planet the player is at
    int   focusMoon = -1;    // the moon the player is looking at, -1 = none
    float moonTurn = 0;      // the side the camera looks at that moon from, in degrees
    float focusAmount = 0;   // 1 = the other planets are darkened, so that one stands out
    bool  highContrast = false;
    bool  mapView = false;   // true = orthographic, false = perspective
};

void sceneInit();                              // make textures and the sphere
void sceneUpdate(Scene& s, float dt);          // move everything by dt seconds

Camera cameraAllPlanets();
Camera cameraAtPlanet(const Scene& s, int planet, float screenX, float screenY, float sizePx, float turnDeg);
void   sceneLookAtMoon(Scene& s, int moon);                  // pick a moon, -1 = none
Camera cameraAtMoon(const Scene& s, int moon, float screenX, float screenY, float sizePx);
Camera cameraMix(const Camera& a, const Camera& b, float t); // t from 0 to 1

void drawSpace(const Scene& s, const Camera& cam);           // the whole solar system
void drawStars(const Scene& s);
// Draws one planet on its own at a place on the screen (home and last screen).
void drawPlanetAt(const Scene& s, int planet, float px, float py, float radiusPx);

// Where a planet (or the Sun, with planet = -1) was drawn, for labels and mouse clicks.
ScreenPoint planetOnScreen(int planet);
ScreenPoint moonOnScreen(int moon);  // radius 0 = hidden behind its planet
