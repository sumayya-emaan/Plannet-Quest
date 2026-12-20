// scene.cpp : draws the 3D world with classic OpenGL.
#include "scene.h"
#include <glad/glad.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <vector>

static const float PI = 3.14159265f;
static const float FOV_Y = 30.0f; // degrees, top to bottom
static float rad(float deg) { return deg * PI / 180.0f; }
static float mixf(float a, float b, float t) { return a + (b - a) * t; }

static GLuint sphereList = 0;
static GLuint planetTex[PLANET_COUNT], planetTexHC[PLANET_COUNT], sunTex, ringTex, ringTexHC, moonTex, moonTexHC;
static std::vector<Vec3> stars;
static ScreenPoint planetPoint[PLANET_COUNT], sunPoint, moonPoint[MOON_COUNT];
static bool moonIsBehind[MOON_COUNT];

// ---------------------------------------------------------------- textures ---

struct RGB { float r, g, b; };
static RGB mixc(RGB a, RGB b, float t) { return { mixf(a.r,b.r,t), mixf(a.g,b.g,t), mixf(a.b,b.b,t) }; }
static RGB hex(int h) { return { ((h>>16)&255)/255.0f, ((h>>8)&255)/255.0f, (h&255)/255.0f }; }

static float hash3(int x, int y, int z) {
    unsigned n = (unsigned)x * 374761393u + (unsigned)y * 668265263u + (unsigned)z * 2147483647u;
    n = (n ^ (n >> 13)) * 1274126177u;
    return ((n ^ (n >> 16)) & 0xffff) / 65535.0f;
}
// Smooth random values in 3D. Sampling on the sphere itself leaves no seam.
static float noise(float x, float y, float z) {
    int X = (int)std::floor(x), Y = (int)std::floor(y), Z = (int)std::floor(z);
    float fx = x - X, fy = y - Y, fz = z - Z;
    fx = fx*fx*(3-2*fx); fy = fy*fy*(3-2*fy); fz = fz*fz*(3-2*fz);
    float v[2];
    for (int k = 0; k < 2; k++)
        v[k] = mixf(mixf(hash3(X,Y,Z+k),   hash3(X+1,Y,Z+k),   fx),
                    mixf(hash3(X,Y+1,Z+k), hash3(X+1,Y+1,Z+k), fx), fy);
    return mixf(v[0], v[1], fz);
}
static float fbm(float x, float y, float z) { // several layers of noise
    float sum = 0, amp = 0.5f;
    for (int i = 0; i < 5; i++) { sum += amp * noise(x, y, z); x *= 2; y *= 2; z *= 2; amp *= 0.5f; }
    return sum / 0.97f;
}
static float step(float a, float b, float v) { // 0 below a, 1 above b, smooth between
    float t = std::min(1.0f, std::max(0.0f, (v - a) / (b - a)));
    return t * t * (3 - 2 * t);
}

// Colour of one point of a planet. p is on a sphere of radius 1, u and v are 0 to 1.
// "mark" is how much this point belongs to the planet's pattern (high contrast uses only that).
static RGB planetColour(int id, Vec3 p, float u, float v, float& mark) {
    float n = fbm(p.x*3+10, p.y*3+10, p.z*3+10);
    RGB c = {1,1,1};
    if (id == MERCURY) {
        mark = step(0.56f, 0.64f, fbm(p.x*4+30, p.y*4, p.z*4));
        c = mixc(hex(0xC9C3BB), hex(0x7F776F), mark);
        c = mixc(c, hex(0xE5E0D8), 0.5f * step(0.6f, 0.75f, n));
    } else if (id == VENUS) {
        mark = step(0.47f, 0.53f, 0.5f + 0.5f*std::sin(p.y*9 + n*5));
        c = mixc(hex(0xF0C987), hex(0xD9A35A), mark);
    } else if (id == EARTH) {
        mark = step(0.52f, 0.54f, fbm(p.x*1.7f+5, p.y*1.7f+3, p.z*1.7f+8));
        c = mixc(hex(0x2F7FC8), hex(0x3BA567), mark);
        c = mixc(c, hex(0xFFFFFF), step(0.86f, 0.90f, std::fabs(p.y) + n*0.06f));
        c = mixc(c, hex(0xFFFFFF), 0.8f * step(0.56f, 0.68f, fbm(p.x*2.5f+50, p.y*5+50, p.z*2.5f+50)));
    } else if (id == MARS) {
        mark = step(0.52f, 0.60f, n);
        c = mixc(hex(0xE4713F), hex(0xA9481F), mark);
        float cap = step(0.90f, 0.93f, std::fabs(p.y) + n*0.05f);
        c = mixc(c, hex(0xFFF4EC), cap);
        mark = std::max(mark, cap);
    } else if (id == JUPITER) {
        float wave = std::sin(p.y*15 + (n-0.5f)*1.6f);
        mark = step(0.1f, 0.35f, wave);
        c = mixc(hex(0xF0D6B8), hex(0xB9794A), mark);
        c = mixc(c, hex(0xFFF3E2), 0.35f * step(0.5f, 0.7f, fbm(p.x*3, p.y*14, p.z*3)));
        float dx = (u-0.5f)/0.065f, dy = (v-0.62f)/0.055f, d = dx*dx + dy*dy; // Great Red Spot
        c = mixc(c, hex(0xF7E3CD), 1 - step(1.2f, 1.7f, d));
        c = mixc(c, hex(0xC8472B), 1 - step(0.8f, 1.1f, d));
        if (d < 1.9f) mark = d < 1.0f ? 1.0f : 0.0f;
    } else if (id == SATURN) {
        mark = step(0.5f, 0.75f, std::sin(p.y*13 + n*0.5f));
        c = mixc(hex(0xF2D49B), hex(0xD0A662), mark);
    } else if (id == URANUS) {
        mark = step(0.75f, 0.95f, std::sin(p.y*10));
        c = mixc(hex(0xA6E3E9), hex(0x7CCBD4), mark);
    } else if (id == NEPTUNE) {
        mark = step(0.7f, 0.9f, std::sin(p.y*9 + n*2));
        c = mixc(hex(0x5C7DF0), hex(0x3E5CC4), mark);
        float dx = (u-0.5f)/0.06f, dy = (v-0.58f)/0.045f;
        float spot = 1 - step(0.8f, 1.2f, dx*dx + dy*dy);
        c = mixc(c, hex(0x2B429C), spot);
        mark = std::max(mark, spot);
    }
    return c;
}

static GLuint makeTexture(int w, int h, const std::vector<unsigned char>& px) {
    GLuint t;
    glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_2D, t);
    glTexParameteri(GL_TEXTURE_2D, GL_GENERATE_MIPMAP, GL_TRUE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    return t;
}
static unsigned char byte(float v) { return (unsigned char)(std::min(1.0f, std::max(0.0f, v)) * 255); }

static void makePlanetTextures() {
    const int W = 512, H = 256;
    std::vector<unsigned char> a(W*H*4), b(W*H*4);
    // Numbers after the planets: the Sun and the moons.
    for (int id = 0; id < PLANET_COUNT + 2; id++) {
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
            float u = (x+0.5f)/W, v = (y+0.5f)/H, lon = u*2*PI, lat = PI/2 - v*PI;
            Vec3 p = { std::cos(lat)*std::cos(lon), std::sin(lat), std::cos(lat)*std::sin(lon) };
            float mark = 0;
            RGB c;
            if (id < PLANET_COUNT)       c = planetColour(id, p, u, v, mark);
            else if (id == PLANET_COUNT) c = mixc(hex(0xFFD23F), hex(0xFF9A2E), step(0.4f, 0.75f, fbm(p.x*5+9, p.y*5+9, p.z*5+9)));
            else { mark = step(0.48f, 0.58f, fbm(p.x*3+20, p.y*3, p.z*3)); c = mixc(hex(0xF4F4F4), hex(0x9C9C9C), mark); }
            unsigned char* q = &a[(y*W+x)*4];
            q[0] = byte(c.r); q[1] = byte(c.g); q[2] = byte(c.b); q[3] = 255;
            q = &b[(y*W+x)*4];
            q[0] = q[1] = q[2] = mark > 0.5f ? 255 : 0; q[3] = 255;
        }
        if (id < PLANET_COUNT) { planetTex[id] = makeTexture(W, H, a); planetTexHC[id] = makeTexture(W, H, b); }
        else if (id == PLANET_COUNT) sunTex = makeTexture(W, H, a);
        else { moonTex = makeTexture(W, H, a); moonTexHC = makeTexture(W, H, b); }
    }
    // Saturn's ring: one line of colour from the inner edge to the outer edge.
    const int R = 256;
    std::vector<unsigned char> r(R*4), rh(R*4);
    for (int i = 0; i < R; i++) {
        float t = (i+0.5f)/R, n = noise(t*40, 3, 7);
        bool gap = t > 0.66f && t < 0.71f; // the Cassini gap
        RGB c = mixc(hex(0xB98F55), hex(0xF6E3BC), 0.25f + 0.75f*n);
        float alpha = gap ? 0.08f : 0.95f * step(0.0f, 0.06f, t) * (1 - step(0.95f, 1.0f, t));
        unsigned char* q = &r[i*4];
        q[0] = byte(c.r); q[1] = byte(c.g); q[2] = byte(c.b); q[3] = byte(alpha);
        q = &rh[i*4];
        q[0] = q[1] = q[2] = 255; q[3] = gap ? 0 : 255;
    }
    ringTex = makeTexture(R, 1, r);
    ringTexHC = makeTexture(R, 1, rh);
}

// ------------------------------------------------------------------ shapes ---

// A sphere of radius 1 from thin bands of triangles. It is stored in a display
// list, so every planet, moon and the Sun reuse the same shape.
static void makeSphere() {
    const int STACKS = 48, SLICES = 72;
    sphereList = glGenLists(1);
    glNewList(sphereList, GL_COMPILE);
    for (int i = 0; i < STACKS; i++) {
        glBegin(GL_TRIANGLE_STRIP);
        for (int j = 0; j <= SLICES; j++)
            for (int k = 0; k < 2; k++) {
                float v = (float)(i + k) / STACKS, u = (float)j / SLICES;
                float lat = PI/2 - v*PI, lon = -u*2*PI;
                float x = std::cos(lat)*std::cos(lon), y = std::sin(lat), z = std::cos(lat)*std::sin(lon);
                glNormal3f(x, y, z);   // the normal of a sphere points straight out
                glTexCoord2f(u, v);
                glVertex3f(x, y, z);
            }
        glEnd();
    }
    glEndList();
}

static void drawRing(float inner, float outer) {
    glBegin(GL_TRIANGLE_STRIP);
    glNormal3f(0, 1, 0);
    for (int i = 0; i <= 120; i++) {
        float a = i * 2*PI / 120;
        glTexCoord2f(0, 0.5f); glVertex3f(inner*std::cos(a), 0, inner*std::sin(a));
        glTexCoord2f(1, 0.5f); glVertex3f(outer*std::cos(a), 0, outer*std::sin(a));
    }
    glEnd();
}

void sceneInit() {
    makePlanetTextures();
    makeSphere();
    std::srand(7);
    for (int i = 0; i < 260; i++)
        stars.push_back({ std::rand() % 1280 + 0.5f, std::rand() % 720 + 0.5f, (std::rand() % 100) / 100.0f });
}

// ------------------------------------------------------- animation and camera ---

void sceneUpdate(Scene& s, float dt) {
    s.time += dt;
    s.moonTime += s.focusMoon >= 0 ? dt * 0.08f : dt;
}

// On the question screen the planets stand in a line, so their sizes are easy to compare.
// On the map each planet is at its own angle and moves round the Sun.
static float orbitAngle(const Scene& s, int i) {
    float a = std::fmod(PLANETS[i].startAngle + PLANETS[i].orbitSpeed * s.time, 360.0f);
    if (a > 180) a -= 360; // take the short way round when leaving the line
    return a * s.mapAmount;
}
static Vec3 planetPosition(const Scene& s, int i) {
    float a = rad(orbitAngle(s, i));
    return { PLANETS[i].orbit * std::cos(a), 0, -PLANETS[i].orbit * std::sin(a) };
}

Camera cameraAllPlanets() {
    float dist = (VIEW_H / 200.0f) / std::tan(rad(FOV_Y/2)); // 100 pixels = 1 unit
    return { { 6.4f, 1.6f, dist }, { 6.4f, -0.1f, 0 } };
}

Camera cameraAtPlanet(const Scene& s, int i, float sx, float sy, float sizePx, float turnDeg) {
    Vec3 p = planetPosition(s, i);
    float unitsPerPx = PLANETS[i].radius / sizePx;
    float dist = unitsPerPx * (VIEW_H/2) / std::tan(rad(FOV_Y/2));
    // Move sideways so that the planet lands at (sx, sy) instead of the centre.
    float right = (VIEW_W/2 - sx) * unitsPerPx, up = (sy - VIEW_H/2) * unitsPerPx;
    float a = rad(turnDeg);
    Vec3 t = { p.x + right*std::cos(a), p.y + up, p.z - right*std::sin(a) };
    return { { t.x + dist*std::sin(a), t.y + dist*0.10f, t.z + dist*std::cos(a) }, t };
}

// Where a moon is. This follows the same steps as the matrices in drawPlanet:
// turn round the planet, move out, then lean with the planet.
static Vec3 moonPosition(const Scene& s, int m) {
    const Moon& moon = MOONS[m];
    const Planet& p = PLANETS[moon.planet];
    const float a = rad(moon.start + moon.speed * s.moonTime), d = moon.distance * p.radius, lean = rad(-p.tilt);
    const float x = d * std::cos(a), z = -d * std::sin(a);
    const Vec3 c = planetPosition(s, moon.planet);
    return { c.x + x * std::cos(lean), c.y + x * std::sin(lean), c.z + z };
}
// The planets stand in a line, so the space in front of the line and behind it is free.
// The camera looks from the side the moon is on. Then no planet can be in the way.
void sceneLookAtMoon(Scene& s, int m) {
    s.focusMoon = m;
    if (m < 0) return;
    const Vec3 p = moonPosition(s, m), c = planetPosition(s, MOONS[m].planet);
    const float outward = p.x >= c.x ? 12.0f : -12.0f;
    s.moonTurn = p.z >= c.z ? outward : 180 - outward;
}
Camera cameraAtMoon(const Scene& s, int m, float sx, float sy, float sizePx) {
    const Vec3 p = moonPosition(s, m);
    const float unitsPerPx = MOONS[m].size * PLANETS[MOONS[m].planet].radius / sizePx;
    const float dist = unitsPerPx * (VIEW_H/2) / std::tan(rad(FOV_Y/2));
    const float a = rad(s.moonTurn);
    const float right = (VIEW_W/2 - sx) * unitsPerPx, up = (sy - VIEW_H/2) * unitsPerPx;
    const Vec3 t = { p.x + right*std::cos(a), p.y + up, p.z - right*std::sin(a) };
    return { { t.x + dist*std::sin(a), t.y + dist*0.10f, t.z + dist*std::cos(a) }, t };
}
Camera cameraMix(const Camera& a, const Camera& b, float t) {
    return { { mixf(a.eye.x,b.eye.x,t), mixf(a.eye.y,b.eye.y,t), mixf(a.eye.z,b.eye.z,t) },
             { mixf(a.target.x,b.target.x,t), mixf(a.target.y,b.target.y,t), mixf(a.target.z,b.target.z,t) } };
}

static Vec3 cross(Vec3 a, Vec3 b) { return { a.y*b.z-a.z*b.y, a.z*b.x-a.x*b.z, a.x*b.y-a.y*b.x }; }
static Vec3 unit(Vec3 a) { float l = std::sqrt(a.x*a.x+a.y*a.y+a.z*a.z); return { a.x/l, a.y/l, a.z/l }; }

// Same job as gluLookAt: turn and move the world so that the camera sits at the origin.
static void lookAt(const Camera& c) {
    Vec3 f = unit({ c.target.x-c.eye.x, c.target.y-c.eye.y, c.target.z-c.eye.z });
    Vec3 r = unit(cross(f, { 0, 1, 0 })), u = cross(r, f);
    float m[16] = { r.x,u.x,-f.x,0,  r.y,u.y,-f.y,0,  r.z,u.z,-f.z,0,  0,0,0,1 };
    glMultMatrixf(m);
    glTranslatef(-c.eye.x, -c.eye.y, -c.eye.z);
}

static void setProjection(bool ortho) {
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    const float aspect = VIEW_W / VIEW_H;
    if (ortho) {
        const float h = 12.2f; // half the height of the map, enough for Neptune's orbit
        glOrtho(-h*aspect, h*aspect, -h, h, 1, 100);
    } else {
        const float zNear = 0.1f, top = zNear * std::tan(rad(FOV_Y/2));
        glFrustum(-top*aspect, top*aspect, -top, top, zNear, 100);
    }
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
}

static void setLights() {
    // Light 0 is the Sun. It sits at the Sun's place (0,0,0) and shines every way.
    const float sunPos[] = { 0, 0, 0, 1 }, sunCol[] = { 1.0f, 0.97f, 0.9f, 1 }, shine[] = { 0.5f, 0.5f, 0.5f, 1 };
    glLightfv(GL_LIGHT0, GL_POSITION, sunPos);
    glLightfv(GL_LIGHT0, GL_DIFFUSE, sunCol);
    glLightfv(GL_LIGHT0, GL_SPECULAR, shine);
    // A soft low light, so that the night side can still be seen by a child.
    const float amb[] = { 0.50f, 0.50f, 0.54f, 1 };
    glLightModelfv(GL_LIGHT_MODEL_AMBIENT, amb);
    glEnable(GL_LIGHT0);
}

static ScreenPoint project(Vec3 p, float radius) {
    float mv[16], pr[16];
    glGetFloatv(GL_MODELVIEW_MATRIX, mv);
    glGetFloatv(GL_PROJECTION_MATRIX, pr);
    float e[4], c[4];
    for (int i = 0; i < 4; i++) e[i] = mv[i]*p.x + mv[4+i]*p.y + mv[8+i]*p.z + mv[12+i];
    for (int i = 0; i < 4; i++) c[i] = pr[i]*e[0] + pr[4+i]*e[1] + pr[8+i]*e[2] + pr[12+i]*e[3];
    if (c[3] <= 0.05f) return { -9999, -9999, 0 }; // behind the camera
    return { (c[0]/c[3]*0.5f + 0.5f) * VIEW_W, (0.5f - c[1]/c[3]*0.5f) * VIEW_H, radius * pr[5] / c[3] * VIEW_H/2 };
}

// ----------------------------------------------------------------- drawing ---

// One ball with a texture. In high contrast mode it is a black ball with a white edge:
// a slightly larger white ball is drawn first, showing only its far side.
static void drawBall(float radius, GLuint tex, bool highContrast, float edge, float bright, RGB tint = {1,1,1}) {
    glPushMatrix();
    glScalef(radius, radius, radius);
    if (highContrast) {
        glDisable(GL_LIGHTING);
        glDisable(GL_TEXTURE_2D);
        glColor3f(bright, bright, bright);
        glCullFace(GL_FRONT);
        glPushMatrix();
        glScalef(1+edge, 1+edge, 1+edge);
        glCallList(sphereList);
        glPopMatrix();
        glCullFace(GL_BACK);
        glEnable(GL_TEXTURE_2D);
    }
    if (highContrast) glColor3f(bright, bright, bright);
    else              glColor3f(bright*tint.r, bright*tint.g, bright*tint.b);
    if (tex) glBindTexture(GL_TEXTURE_2D, tex);
    else { glDisable(GL_TEXTURE_2D); glColor3f(0, 0, 0); }
    glCallList(sphereList);
    glEnable(GL_TEXTURE_2D);
    glPopMatrix();
}

static void drawMoon(const Scene& s, int m, float bright, bool inSpace) {
    const Moon& moon = MOONS[m];
    const float planetRadius = PLANETS[moon.planet].radius, size = moon.size * planetRadius;
    glPushMatrix();                                              // a child of the planet
    glRotatef(moon.start + moon.speed * s.moonTime, 0, 1, 0);    // go round the planet
    glTranslatef(moon.distance * planetRadius, 0, 0);
    ScreenPoint p = { 0, 0, size * 100 };
    if (inSpace) p = moonPoint[m] = project({ 0, 0, 0 }, size);  // for names and mouse clicks
    const RGB tint = { moon.r, moon.g, moon.b };
    const float colour[] = { bright*tint.r, bright*tint.g, bright*tint.b, 1 };
    glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE, colour);
    drawBall(size, s.highContrast ? moonTexHC : moonTex, s.highContrast, std::min(0.25f, 2.0f / std::max(8.0f, p.radius)), bright, tint);
    glPopMatrix();
}

// Draws a planet at the current origin. The order of the matrices is the hierarchy:
// planet place > lean > (spin > surface), ring, moons.
static void drawPlanet(const Scene& s, int i, float pixelRadius, float bright, bool inSpace) {
    const Planet& p = PLANETS[i];
    const float edge = std::min(0.12f, 2.0f / std::max(8.0f, pixelRadius)); // about 2 pixels
    const float shine[] = { 0.25f, 0.25f, 0.25f, 1 }, colour[] = { bright, bright, bright, 1 };
    glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE, colour);
    glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, shine);
    glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, 20);
    if (s.highContrast) glDisable(GL_LIGHTING); else glEnable(GL_LIGHTING);

    glPushMatrix();
    if (i == SATURN) glRotatef(14, 1, 0, 0);         // lean to the viewer, so the ring looks wide
    glRotatef(-p.tilt, 0, 0, 1);                     // lean of the planet
    glPushMatrix();
    glRotatef(p.spin * s.time + 90, 0, 1, 0);        // spin: day and night
    drawBall(p.radius, s.highContrast ? planetTexHC[i] : planetTex[i], s.highContrast, edge, bright);
    glPopMatrix();

    const float r = p.radius;
    for (int m = 0; m < MOON_COUNT; m++)
        if (MOONS[m].planet == i) drawMoon(s, m, m == s.focusMoon ? 1.0f : s.focusMoon < 0 ? bright : 0.3f, inSpace);
    if (i == SATURN) { // drawn last because the ring is partly see-through
        glDisable(GL_LIGHTING);
        glDisable(GL_CULL_FACE);
        glColor3f(bright, bright, bright);
        glBindTexture(GL_TEXTURE_2D, s.highContrast ? ringTexHC : ringTex);
        drawRing(r*1.28f, r*1.95f);
        glEnable(GL_CULL_FACE);
    }
    glPopMatrix();
    glDisable(GL_LIGHTING);
}

static void begin3D() {
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glEnable(GL_TEXTURE_2D);
    glEnable(GL_NORMALIZE);       // keeps normals right after glScalef
    glShadeModel(GL_SMOOTH);      // Gouraud shading
    glColor3f(1, 1, 1);
}
static void end3D() {
    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_CULL_FACE);
    glDisable(GL_DEPTH_TEST);
}

void drawStars(const Scene& s) { // flat dots behind everything, they twinkle slowly
    glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, VIEW_W, VIEW_H, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);  glLoadIdentity();
    if (s.highContrast) return;  // nothing extra on screen in high contrast
    glPointSize(2);
    glBegin(GL_POINTS);
    for (const Vec3& p : stars) {
        glColor4f(1, 1, 1, 0.30f + 0.25f * std::sin(s.time * (0.5f + p.z) + p.z * 40));
        glVertex2f(p.x, p.y);
    }
    glEnd();
}

void drawSpace(const Scene& s, const Camera& cam) {
    drawStars(s);
    setProjection(s.mapView);
    if (s.mapView) glRotatef(90, 1, 0, 0);  // look straight down on the solar system
    if (s.mapView) glTranslatef(0, -30, 0);
    else lookAt(cam);
    setLights();                            // after the camera, so the Sun's light stays at the Sun
    begin3D();

    // The Sun gives light, so it is not shaded itself.
    const float sunRadius = 1.15f;
    sunPoint = project({ 0, 0, 0 }, sunRadius);
    glPushMatrix();
    glRotatef(s.time * 4, 0, 1, 0);
    drawBall(sunRadius, s.highContrast ? 0 : sunTex, s.highContrast, 0.02f, mixf(1, 0.6f, s.focusAmount));
    glPopMatrix();

    // Orbit lines. They are drawn after the Sun WITH the depth test, so the near part of each
    // line passes in front of the Sun and the far part goes behind it. They do not write depth,
    // so the planets, which are drawn next, always cover the lines.
    glDisable(GL_TEXTURE_2D);
    glDepthMask(GL_FALSE);
    if (s.highContrast) glColor3f(0.54f, 0.54f, 0.54f); else glColor3f(0.23f, 0.29f, 0.53f);
    glLineWidth(1.5f);
    for (int i = 0; i < PLANET_COUNT; i++) {
        glBegin(GL_LINE_LOOP);
        for (int k = 0; k < 180; k++)
            glVertex3f(PLANETS[i].orbit*std::cos(rad(k*2.0f)), 0, PLANETS[i].orbit*std::sin(rad(k*2.0f)));
        glEnd();
    }
    glDepthMask(GL_TRUE);
    glEnable(GL_TEXTURE_2D);

    for (int m = 0; m < MOON_COUNT; m++) {
        const Vec3 a = moonPosition(s, m), c = planetPosition(s, MOONS[m].planet);
        moonIsBehind[m] = (a.x-c.x)*(cam.eye.x-c.x) + (a.y-c.y)*(cam.eye.y-c.y) + (a.z-c.z)*(cam.eye.z-c.z) < 0;
    }
    for (int i = 0; i < PLANET_COUNT; i++) {
        planetPoint[i] = project(planetPosition(s, i), PLANETS[i].radius);
        glPushMatrix();
        glRotatef(orbitAngle(s, i), 0, 1, 0);        // go round the Sun
        glTranslatef(PLANETS[i].orbit, 0, 0);        // move out to the orbit
        glRotatef(-orbitAngle(s, i), 0, 1, 0);       // keep the planet's lean pointing one way
        const bool star = i == s.focus && s.focusMoon < 0;   // the one the player came to see
        drawPlanet(s, i, planetPoint[i].radius, star ? 1.0f : mixf(1, s.focus == i && !s.highContrast ? 0.55f : 0.3f, s.focusAmount), true);
        glPopMatrix();
    }
    end3D();
}

void drawPlanetAt(const Scene& s, int i, float px, float py, float radiusPx) {
    setProjection(false);
    const float dist = 12, unitsPerPx = dist * std::tan(rad(FOV_Y/2)) / (VIEW_H/2);
    const float lightPos[] = { -10, 6, 4, 1 }, col[] = { 1.0f, 0.97f, 0.9f, 1 }, amb[] = { 0.45f, 0.45f, 0.5f, 1 };
    glLightfv(GL_LIGHT0, GL_POSITION, lightPos);
    glLightfv(GL_LIGHT0, GL_DIFFUSE, col);
    glLightModelfv(GL_LIGHT_MODEL_AMBIENT, amb);
    glEnable(GL_LIGHT0);
    begin3D();
    glTranslatef((px - VIEW_W/2) * unitsPerPx, (VIEW_H/2 - py) * unitsPerPx, -dist);
    const float k = radiusPx * unitsPerPx / PLANETS[i].radius;
    glScalef(k, k, k);
    glRotatef(6, 1, 0, 0);
    drawPlanet(s, i, radiusPx, 1, false);
    end3D();
}

ScreenPoint moonOnScreen(int m) {
    // Hidden when it is on the far side and inside the outline of its planet.
    ScreenPoint p = moonPoint[m];
    const ScreenPoint o = planetPoint[MOONS[m].planet];
    if (moonIsBehind[m] && std::hypot(p.x - o.x, p.y - o.y) < o.radius) p.radius = 0;
    return p;
}
ScreenPoint planetOnScreen(int i) { return i < 0 ? sunPoint : planetPoint[i]; }
