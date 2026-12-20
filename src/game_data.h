// game_data.h : the planets, the questions and the points.
// Change the words here to change the quiz. No other file needs editing.
#pragma once

enum PlanetId { MERCURY, VENUS, EARTH, MARS, JUPITER, SATURN, URANUS, NEPTUNE, PLANET_COUNT };

struct Planet {
    const char* name;
    float orbit;      // distance from the Sun in the scene (not to scale)
    float radius;     // size in the scene (right order, not to scale)
    float tilt;       // how far the planet leans, in degrees
    float spin;       // turning speed, degrees per second
    float orbitSpeed; // speed round the Sun on the map, degrees per second
    float startAngle; // where it starts on the map, in degrees
    float closeSize;  // radius in pixels when the player flies to it
    const char* fact; // shown after a wrong answer
};

static const Planet PLANETS[PLANET_COUNT] = {
    //  name       orbit  radius  tilt  spin  orbit  start  close  fact
    { "Mercury",   1.80f, 0.17f,   0,    8,   16,     20,    80, "Mercury is the smallest planet." },
    { "Venus",     2.50f, 0.28f,   3,   -6,   12,    140,    95, "Venus is the hottest planet." },
    { "Earth",     3.34f, 0.30f,  23,   20,   10,    250,   100, "Earth is our home." },
    { "Mars",      4.14f, 0.22f,  25,   19,    8,    330,    85, "Mars is called the red planet." },
    { "Jupiter",   5.55f, 0.85f,   3,   30,    5,    200,   150, "Jupiter has a giant storm called the Great Red Spot." },
    { "Saturn",    7.85f, 0.62f,  20,   28,    4,     40,   112, "Saturn has big bright rings." },
    { "Uranus",    9.85f, 0.43f,  98,   16,    3,    160,   108, "Uranus spins on its side." },
    { "Neptune",  11.30f, 0.41f,  28,   17,  2.5f,   300,   106, "Neptune has the fastest winds." },
};

// The moons are extra things to discover. They are never the answer to a question.
struct Moon {
    PlanetId    planet;
    const char* name;
    float distance;   // from its planet, 1 = the planet's own radius
    float size;       // 1 = the planet's own radius
    float speed;      // degrees per second round the planet (slow, so it can be clicked)
    float start;      // where it starts, in degrees
    float r, g, b;    // colour
    const char* fact;
};

static const int MOON_COUNT = 5;
static const Moon MOONS[MOON_COUNT] = {
    { EARTH,   "The Moon", 1.75f, 0.240f, 18,  30, 0.95f, 0.95f, 0.95f, "It goes round Earth in about 27 days." },
    { JUPITER, "Io",       1.22f, 0.050f, 26,   0, 1.00f, 0.88f, 0.48f, "It has more erupting volcanoes than any other moon." },
    { JUPITER, "Europa",   1.32f, 0.045f, 20, 100, 0.95f, 0.92f, 0.85f, "It is covered in ice. There may be a sea under it." },
    { JUPITER, "Ganymede", 1.43f, 0.065f, 14, 200, 0.80f, 0.74f, 0.66f, "It is the largest moon in the solar system." },
    { JUPITER, "Callisto", 1.55f, 0.060f, 10, 300, 0.62f, 0.56f, 0.50f, "It is covered in very old craters." },
};

struct Question {
    const char* text;
    PlanetId    answer;
    const char* correct;
    const char* fact;
    const char* tip;
    const char* found; // short label on the last screen
};

static const int QUESTION_COUNT = 3;
static const Question QUESTIONS[QUESTION_COUNT] = {
    { "Which planet has big bright rings?", SATURN,
      "Saturn has big bright rings.", "The rings are made of ice and rock.",
      "Look for a planet with a wide, flat ring around its middle.", "Big bright rings" },
    { "Find the largest planet.", JUPITER,
      "Jupiter is the largest planet.", "More than 1,000 Earths could fit inside it.",
      "Look at all the planets together and compare their sizes. If you are at one planet, press A first.", "Largest planet" },
    { "Find the planet closest to the Sun.", MERCURY,
      "Mercury is closest to the Sun.", "It goes around the Sun in only 88 days.",
      "Find the Sun first. Which planet is right beside it?", "Closest to the Sun" },
};

static const int POINTS_FIRST_TRY = 10;
static const int POINTS_LATER_TRY = 5;
