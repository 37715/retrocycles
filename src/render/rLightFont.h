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
enum sr_LightIconKind { sr_StarOutline, sr_StarFilled, sr_ExternalLink };
void sr_LightIcon(sr_LightIconKind kind,float x,float y,float height,float red,float green,float blue,float alpha=1);
void sr_LightEnableDpi();
#endif
#endif
