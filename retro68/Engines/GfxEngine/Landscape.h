// GfxEngine.dll: the software landscape between GfxEngine.cpp's frame
// composition and Landscape.cpp (internal to the engine).
#ifndef GFXENGINE_LANDSCAPE_H
#define GFXENGINE_LANDSCAPE_H

// True once the game switched the landscape on and the picture changed
// since the last LandscapeRender (scrolled, new map).
bool LandscapeChanged();
// Draws the landscape into a 16-bit screen buffer (565 or 555).
void LandscapeRender(unsigned short *pixels, int pitch, int width, int height, bool rgb555);

// The map and view the minimap draws (Landscape.cpp's state).
struct SLandscapeView {
    const T_GFX_MAP_ELEMENT *map;
    int size;
    int scrollX, scrollY;              // tiles
    int triangle, row;                 // 16.16 pixels
    int width, height;                 // the output
    // for the objects (Objects.cpp)
    int fracX, fracY;                  // pixels
    int guiWidth;
    int fogRow, fog;
    float triangleF;
    const unsigned char *rowHeight;    // the highest tile per row
};
void LandscapeView(SLandscapeView &view);
// The brightness the objects on a tile get (the light table's diffuse
// part at light class 0): fog 0 or the fog level, the tile's light byte.
unsigned int LandscapeObjectLight(int fog, unsigned char light);

// Objects.cpp
bool ObjectsOn();
// Draws the objects over the landscape in a 16-bit screen buffer.
void ObjectsRender(unsigned short *pixels, int pitch, int width, int height, bool rgb555);

// MiniMap.cpp
void MiniMapSetMap(int size);
void MiniMapViewChanged();
// The minimap's place on the screen; false while it is off.
bool MiniMapRect(RECT &rect);
// Draws what changed into the map and frame surfaces (240 x 160, 16-bit,
// colour key 0); true when either changed.
bool MiniMapUpdate(unsigned short *map, int mapPitch, unsigned short *frame, int framePitch, bool rgb555);

#endif
