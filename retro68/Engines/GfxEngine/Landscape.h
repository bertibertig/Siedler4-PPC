// GfxEngine.dll: the software landscape between GfxEngine.cpp's frame
// composition and Landscape.cpp (internal to the engine).
#ifndef GFXENGINE_LANDSCAPE_H
#define GFXENGINE_LANDSCAPE_H

// True once the game switched the landscape on and the picture changed
// since the last LandscapeRender (scrolled, new map).
bool LandscapeChanged();
// Draws the landscape into a 16-bit screen buffer (565 or 555).
void LandscapeRender(unsigned short *pixels, int pitch, int width, int height, bool rgb555);

#endif
