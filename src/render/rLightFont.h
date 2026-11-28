#ifndef AA_LIGHT_FONT_H
#define AA_LIGHT_FONT_H
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
#include <string>
std::string sr_LightLower(const char* text);
// Coordinates and line heights use the engine's normalized viewport space.
void sr_LightFontViewport();
float sr_LightPixelWidth();
float sr_LightFixedTextHeight(float lineHeight,float cellWidth);
float sr_LightTextWidth(const char* text,float lineHeight,bool hideColours=true);
float sr_LightGlyphAdvance(unsigned char c,float lineHeight);
void sr_LightGlyph(unsigned char c,float left,float top,float lineHeight);
void sr_LightFitText(const char* text,float& height,float available,bool hideColours=true);
void sr_LightEnableDpi();
#endif
#endif
