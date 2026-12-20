PLANET QUEST
CS-337 Lab 14. A 3D planet quiz for children aged 8 to 10.

RUN IT IN VISUAL STUDIO 2022
1. File > Open > Folder, and choose this PlanetQuest folder.
   (The one that has CMakeLists.txt directly inside it.)
2. Wait until the Output window says "CMake generation finished".
3. In the Startup Item list at the top choose PlanetQuest.exe.
4. Press Ctrl + F5.
GLFW and GLAD are included, so nothing has to be downloaded.

KEYS
Left / Right  fly to the planet before or after
Enter         choose the planet, or go on
A             all planets
T             tip
M             map from above
C             high contrast
L             look at the moons of Earth and Jupiter
B             back from a moon to its planet
Space         pause and resume
H             help
S, Esc        start again, home (in the Pause panel)
Mouse         click a planet to fly to it, click it again to choose it
              click a moon to look at it closely

FILES
src/game_data.h   planets, questions and points
src/scene.cpp     3D: camera, projection, light, planets, rings, moons
src/ui.cpp        2D: text, panels and buttons
src/main.cpp      game rules, screens, keyboard and mouse
third_party       GLFW, GLAD, stb_truetype and the Nunito font (made by others, free licences)

TEST RECORD
The game adds one line per question to planet_quest_log.csv, in the folder
the game was started from: time, seconds, wrong tries, tips used and points.
