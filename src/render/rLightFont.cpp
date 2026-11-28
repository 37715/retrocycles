// Native-resolution text for the Windows Light client. GPL-2.0-or-later.
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
#define NOMINMAX
#include <windows.h>
#include <dwrite.h>
#include "rLightFont.h"
#include "rFont.h"
#include "rRender.h"
#include "rScreen.h"
#include "rDisplayList.h"
#include "tDirectories.h"
#include <map>
#include <vector>
#include <cmath>
#include <algorithm>
#include <stdexcept>
#include <iostream>
#include <cstring>

namespace {
bool fontFailed=false;
IDWriteFactory* factory=nullptr;
IDWriteFontFace* face=nullptr;
DWRITE_FONT_METRICS metrics={};
struct Glyph {
    bool ready=false,uploaded=false;
    int advance=0,left=0,top=0,width=0,height=0;
    std::vector<unsigned char> alpha;
};
struct Size {
    GLuint texture=0;
    int cell=0,side=0;
    Glyph glyphs[256];
};
std::map<int,Size> sizes;
int viewportWidth=1,viewportHeight=1;
void checked(HRESULT hr,const char* operation) {
    if(FAILED(hr)) throw std::runtime_error(operation);
}
void initialize() {
    if(face) return;
    checked(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),
            reinterpret_cast<IUnknown**>(&factory)),"Cannot initialize DirectWrite");
    tString file=tDirectories::Data().GetReadPath("fonts/Manrope-Text.ttf");
    const char* path=file;
    int count=MultiByteToWideChar(CP_UTF8,0,path,-1,nullptr,0);
    std::vector<wchar_t> wide(count);
    MultiByteToWideChar(CP_UTF8,0,path,-1,wide.data(),count);
    IDWriteFontFile* fontFile=nullptr;
    checked(factory->CreateFontFileReference(wide.data(),nullptr,&fontFile),"Cannot load Manrope-Text.ttf");
    BOOL supported=FALSE; DWRITE_FONT_FILE_TYPE fileType; DWRITE_FONT_FACE_TYPE faceType; UINT32 faces=0;
    HRESULT result=fontFile->Analyze(&supported,&fileType,&faceType,&faces);
    if(SUCCEEDED(result) && supported && faces)
        result=factory->CreateFontFace(faceType,1,&fontFile,0,DWRITE_FONT_SIMULATIONS_NONE,&face);
    fontFile->Release();
    checked(result,"Cannot create Manrope font face");
    if(!face) throw std::runtime_error("Unsupported Manrope font face");
    face->GetMetrics(&metrics);
    std::cerr<<"retrocycles text: DirectWrite, Manrope Medium, native-pixel proportional glyphs\n";
}
int pixelSize(float height) {
    return std::max(1,std::min(96,int(std::round(height*viewportHeight*.5f*.80f))));
}
Glyph& glyph(unsigned char c,int pixels) {
    if(!fontFailed) {
        try {initialize();}
        catch(...) {fontFailed=true;std::cerr<<"retrocycles font unavailable; using original bitmap font\n";}
    }
    Size& size=sizes[pixels]; Glyph& g=size.glyphs[c];
    if(fontFailed) {g.advance=std::max(1,int(pixels*.70f));g.ready=true;return g;}
    if(g.ready) return g;
    const UINT32 code=c; UINT16 index=0;
    checked(face->GetGlyphIndices(&code,1,&index),"Glyph lookup failed");
    DWRITE_GLYPH_METRICS m={};
    checked(face->GetDesignGlyphMetrics(&index,1,&m),"Glyph measurement failed");
    g.advance=std::max(1,int(std::round(float(m.advanceWidth)*pixels/metrics.designUnitsPerEm)));
    DWRITE_GLYPH_RUN run={face,float(pixels),1,&index,nullptr,nullptr,FALSE,0};
    IDWriteGlyphRunAnalysis* analysis=nullptr;
    checked(factory->CreateGlyphRunAnalysis(&run,1,nullptr,DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC,
            DWRITE_MEASURING_MODE_NATURAL,0,0,&analysis),"Glyph rasterization failed");
    RECT bounds={};
    HRESULT result=analysis->GetAlphaTextureBounds(DWRITE_TEXTURE_CLEARTYPE_3x1,&bounds);
    g.left=bounds.left;g.top=bounds.top;g.width=bounds.right-bounds.left;g.height=bounds.bottom-bounds.top;
    if(SUCCEEDED(result) && g.width>0 && g.height>0) {
        std::vector<unsigned char> coverage(g.width*g.height*3);
        result=analysis->CreateAlphaTexture(DWRITE_TEXTURE_CLEARTYPE_3x1,&bounds,coverage.data(),coverage.size());
        g.alpha.resize(g.width*g.height);
        // Grayscale coverage keeps coloured text free from LCD colour fringes.
        for(size_t i=0;i<g.alpha.size();++i)
            g.alpha[i]=(unsigned(coverage[i*3])+coverage[i*3+1]+coverage[i*3+2]+1)/3;
    }
    analysis->Release();checked(result,"Glyph alpha extraction failed");
    g.ready=true;return g;
}
void clearTextures() {
    for(auto& entry:sizes) if(entry.second.texture) glDeleteTextures(1,&entry.second.texture);
    sizes.clear();
}
rCallbackBeforeScreenModeChange clearBeforeScreenChange(&clearTextures);
}

void sr_LightFontViewport() {
    GLint viewport[4];glGetIntegerv(GL_VIEWPORT,viewport);
    viewportWidth=std::max(1,viewport[2]);viewportHeight=std::max(1,viewport[3]);
}
std::string sr_LightLower(const char* text) {
    std::string result=text;
    for(size_t i=0;i<result.size();++i) {
        if(result[i]=='0' && i+8<=result.size() && result[i+1]=='x') {i+=7;continue;}
        unsigned char c=result[i];
        if((c>='A' && c<='Z') || (c>=192 && c<=222 && c!=215)) result[i]=c+32;
    }
    return result;
}
float sr_LightPixelWidth() {return 2.f/viewportWidth;}
float sr_LightGlyphAdvance(unsigned char c,float height) {
    return glyph(c,pixelSize(height)).advance*2.f/viewportWidth;
}
float sr_LightFixedTextHeight(float height,float cellWidth) {
    // Keep every glyph at native pixels, including wide letters in padded tables.
    const int cellPixels=std::max(1,int(std::floor(cellWidth*viewportWidth*.5f)));
    int pixels=pixelSize(height);
    for(;pixels>1;--pixels) {
        bool fits=true;
        for(int c=32;c<256;++c) {
            const Glyph& g=glyph(c,pixels);
            if(g.advance>cellPixels || g.width>cellPixels) {fits=false;break;}
        }
        if(fits) break;
    }
    return pixels*2.f/(viewportHeight*.8f);
}
float sr_LightTextWidth(const char* text,float height,bool hideColours) {
    sr_LightFontViewport();
    float width=0,line=0;
    for(const unsigned char* p=reinterpret_cast<const unsigned char*>(text);*p;) {
        if(hideColours && p[0]=='0' && p[1]=='x' && std::strlen(reinterpret_cast<const char*>(p))>=8) {p+=8;continue;}
        if(*p=='\n') {width=std::max(width,line);line=0;++p;continue;}
        line+=sr_LightGlyphAdvance(*p++,height);
    }
    return std::max(width,line);
}
void sr_LightFitText(const char* text,float& height,float available,bool hideColours) {
    while(sr_LightTextWidth(text,height,hideColours)>available && pixelSize(height)>8)
        height=(pixelSize(height)-1)*2.f/(viewportHeight*.8f);
}
void sr_LightGlyph(unsigned char c,float left,float top,float height) {
    const int pixels=pixelSize(height); Glyph& g=glyph(c,pixels);
    if(fontFailed) {
        rFont::s_defaultFont.Render(c,left,top,left+g.advance*2.f/viewportWidth,top-height);
        return;
    }
    if(g.alpha.empty()) return;
    Size& size=sizes[pixels];
    RenderEnd(true);
    if(!g.uploaded) rDisplayList::Cancel();
    glPushAttrib(GL_ENABLE_BIT | GL_TEXTURE_BIT | GL_COLOR_BUFFER_BIT);
    glDisable(GL_LIGHTING);glDisable(GL_FOG);glDisable(GL_DEPTH_TEST);glDisable(GL_ALPHA_TEST);
    // Model rendering enables face culling. Glyph quads use screen-space
    // winding, so inherited culling can erase every label after a world frame.
    glDisable(GL_CULL_FACE);
    glEnable(GL_TEXTURE_2D);glEnable(GL_BLEND);
    glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    if(!size.texture) {
        size.cell=pixels*2+8;size.side=1;
        while(size.side<size.cell*16) size.side*=2;
        glGenTextures(1,&size.texture);glBindTexture(GL_TEXTURE_2D,size.texture);
        std::vector<unsigned char> empty(size.side*size.side,0);
        glTexImage2D(GL_TEXTURE_2D,0,GL_ALPHA8,size.side,size.side,0,GL_ALPHA,GL_UNSIGNED_BYTE,empty.data());
        // No resampling: raster coverage is already calculated for these exact pixels.
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP);
    } else glBindTexture(GL_TEXTURE_2D,size.texture);
    const int tx=(c%16)*size.cell+2,ty=(c/16)*size.cell+2;
    if(!g.uploaded) {
        GLint alignment;glGetIntegerv(GL_UNPACK_ALIGNMENT,&alignment);glPixelStorei(GL_UNPACK_ALIGNMENT,1);
        glTexSubImage2D(GL_TEXTURE_2D,0,tx,ty,g.width,g.height,GL_ALPHA,GL_UNSIGNED_BYTE,g.alpha.data());
        glPixelStorei(GL_UNPACK_ALIGNMENT,alignment);g.uploaded=true;
    }
    const int x=int(std::round((left+1)*viewportWidth*.5f))+g.left;
    const int baseline=int(std::round((1-top)*viewportHeight*.5f))+int(std::round(float(metrics.ascent)*pixels/metrics.designUnitsPerEm));
    const int y=baseline+g.top;
    const float l=2.f*x/viewportWidth-1,r=2.f*(x+g.width)/viewportWidth-1;
    const float t=1-2.f*y/viewportHeight,b=1-2.f*(y+g.height)/viewportHeight;
    const float u=float(tx)/size.side,v=float(ty)/size.side,du=float(g.width)/size.side,dv=float(g.height)/size.side;
    BeginQuads();
    glTexCoord2f(u,v);glVertex2f(l,t);glTexCoord2f(u+du,v);glVertex2f(r,t);
    glTexCoord2f(u+du,v+dv);glVertex2f(r,b);glTexCoord2f(u,v+dv);glVertex2f(l,b);
    RenderEnd(true);glPopAttrib();
}

void sr_LightEnableDpi() {
    HMODULE user32=GetModuleHandleW(L"user32.dll");
    auto set=reinterpret_cast<BOOL(WINAPI*)(HANDLE)>(GetProcAddress(user32,"SetProcessDpiAwarenessContext"));
    if(set && set(reinterpret_cast<HANDLE>(-4))) return;
    auto legacy=reinterpret_cast<BOOL(WINAPI*)()>(GetProcAddress(user32,"SetProcessDPIAware"));
    if(legacy) legacy();
}
#endif
