// Small presentation shaders over the original simulation. GPL-2.0-or-later.
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
#include "rLightRenderer.h"
#include "rLightSettings.h"
#include "rRender.h"
#include "rScreen.h"
#include "rSDL.h"
#include "rDisplayList.h"
#include <GL/glext.h>
#include <iostream>
#include <algorithm>
#include <vector>
#include <cmath>

namespace {
PFNGLCREATESHADERPROC createShader;
PFNGLSHADERSOURCEPROC shaderSource;
PFNGLCOMPILESHADERPROC compileShader;
PFNGLGETSHADERIVPROC getShaderiv;
PFNGLGETSHADERINFOLOGPROC getShaderLog;
PFNGLDELETESHADERPROC deleteShader;
PFNGLCREATEPROGRAMPROC createProgram;
PFNGLATTACHSHADERPROC attachShader;
PFNGLLINKPROGRAMPROC linkProgram;
PFNGLGETPROGRAMIVPROC getProgramiv;
PFNGLGETPROGRAMINFOLOGPROC getProgramLog;
PFNGLDELETEPROGRAMPROC deleteProgram;
PFNGLUSEPROGRAMPROC useProgram;
PFNGLGETUNIFORMLOCATIONPROC uniformLocation;
PFNGLUNIFORM1FPROC uniform1f;
PFNGLUNIFORM3FPROC uniform3f;
PFNGLUNIFORM4FPROC uniform4f;
GLuint environment=0,material=0;
GLint ray00Uniform=-1;
GLint rayDxUniform=-1;
GLint rayDyUniform=-1;
GLint heightUniform=-1;
GLint tintUniform=-1;
GLint eyeUniform=-1;
GLint kindUniform=-1;
GLint reflectionPassUniform=-1;
GLint floorPassUniform=-1;
GLint detailedUniform=-1;

GLuint scaledTexture=0;
GLint worldViewport[4]={0,0,0,0};
int scaledWidth=0,scaledHeight=0;
bool scaledWorld=false;
bool attempted=false;
GLint previousMaterial=0;
bool materialActive=false,mirrorActive=false;
float cameraWorld[3]={0,0,10};
bool floorPass=false,sceneActive=false;
GLfloat sceneModel[16];
std::vector<std::function<void()> > floorDraws;

// One world-fixed sun drives the visible disc, floor highlight and object light.
// The quiet elevation palette stays stable; only the sun moves across the view.
const char* sunsetLighting=R"GLSL(
vec3 sunDirection() { return normalize(vec3(-0.48,-0.60,0.24)); }
vec3 lightSky(float elevation) {
    float h=clamp(elevation,0.0,1.0);
    vec3 horizon=vec3(0.87,0.84,0.86);
    vec3 turquoise=vec3(0.66,0.81,0.83);
    vec3 lavender=vec3(0.65,0.67,0.81);
    vec3 sky=mix(horizon,turquoise,smoothstep(0.015,0.30,h));
    return mix(sky,lavender,smoothstep(0.30,0.95,h));
}
vec3 sunSky(vec3 ray) {
    float alignment=max(dot(ray,sunDirection()),0.0);
    vec3 sky=mix(lightSky(ray.z),vec3(0.99,0.84,0.72),0.36*pow(alignment,18.0));
    float aureole=0.22*pow(alignment,180.0);
    sky=mix(sky,vec3(1.0,0.91,0.78),aureole);
    float disc=smoothstep(0.99942,0.99948,alignment);
    return mix(sky,vec3(1.0,0.97,0.87),disc);
}
vec3 lightFloor(vec3 ray,float height) {
    float down=max(-ray.z,0.0);
    vec3 reflected=vec3(ray.xy,down);
    float fresnel=0.18+0.42*pow(1.0-down,5.0);
    vec3 floorColour=mix(vec3(0.72,0.77,0.81),sunSky(reflected),fresnel);
    // A finite roughness lobe makes the sun read in the polished surface.
    float alignment=max(dot(reflected,sunDirection()),0.0);
    float sheen=0.29*pow(alignment,95.0)+0.065*pow(alignment,12.0);
    floorColour=mix(floorColour,vec3(1.0,0.91,0.77),sheen);
    float distance=height/max(down,0.00001);
    float haze=max(smoothstep(650.0,3000.0,distance),1.0-smoothstep(0.0,0.055,down));
    return mix(floorColour,sunSky(normalize(vec3(ray.xy,0.000001))),haze);
}
)GLSL";
const char* environmentVertex=R"GLSL(
varying vec2 screen;
void main(){screen=gl_Vertex.xy;gl_Position=vec4(screen,0.999,1.0);}
)GLSL";
const char* environmentFragment=R"GLSL(
varying vec2 screen;
uniform vec3 ray00,rayDx,rayDy;
uniform float height;
void main(){
    vec3 ray=normalize(ray00+(screen.x+1.0)*0.5*rayDx+(screen.y+1.0)*0.5*rayDy);
    vec3 colour=ray.z<0.0 ? lightFloor(ray,height) : sunSky(ray);
    // One-level dither avoids broad bands in an 8-bit framebuffer, without blur.
    float noise=fract(sin(dot(gl_FragCoord.xy,vec2(12.9898,78.233)))*43758.5453)-0.5;
    gl_FragColor=vec4(colour+noise/510.0,1.0);
}
)GLSL";
const char* materialVertex=R"GLSL(
varying vec3 normalWorld,positionWorld,positionLocal,normalLocal;
varying vec4 colour;
varying vec2 surface;
uniform float kind;
void main(){
    // In the original engine MODELVIEW is the object-to-world transform.
    normalWorld=normalize(gl_NormalMatrix*gl_Normal);
    vec4 vertex=gl_Vertex;
    if(kind< -0.5) vertex.xyz+=normalize(gl_Normal)*(kind< -1.5?0.055:0.025);
    positionWorld=(gl_ModelViewMatrix*vertex).xyz;
    positionLocal=gl_Vertex.xyz;normalLocal=gl_Normal;
    colour=gl_Color;surface=gl_MultiTexCoord0.xy;
    gl_Position=gl_ModelViewProjectionMatrix*vertex;
}
)GLSL";
const char* materialFragment=R"GLSL(
varying vec3 normalWorld,positionWorld,positionLocal,normalLocal;
varying vec4 colour;
varying vec2 surface;
uniform vec3 tint,eye;
uniform float kind,reflectionPass,floorPass,detailed;
void main(){
    bool mirrored=reflectionPass>0.5 || (kind>1.5 && surface.y< -1.5);
    bool shadow=kind>1.5 && surface.y< -0.5 && !mirrored;
    if(kind>1.5 && ((floorPass>0.5 && !shadow) || (floorPass<0.5 && shadow))) discard;
    vec3 position=positionWorld,n=normalize(normalWorld),camera=eye;
    if(mirrored) {position.z=-position.z;n.z=-n.z;camera.z=-camera.z;}
    float fog=smoothstep(450.0,1800.0,length(positionWorld-eye));
    if(kind< -0.5) {
        float rim=pow(1.0-abs(dot(n,normalize(camera-position))),0.65);
        vec3 emission=mix(tint,vec3(0.92,0.98,1.0),0.18);
        gl_FragColor=vec4(emission,(kind< -1.5?0.045:0.09)*rim*(1.0-fog));return;
    }
    if(shadow) {
        gl_FragColor=vec4(colour.rgb,colour.a*(1.0-fog));return;
    }
    vec3 v=normalize(camera-position),key=sunDirection();
    vec3 base=kind>1.5 ? colour.rgb : tint;
    float gloss=0.40;
    if(kind<0.25) {
        // Broad neutral ceramic faces carry the silhouette; the inset carries
        // the player's hue. Keep these matte enough to reveal the flat normals.
        base=vec3(0.87,0.89,0.90);gloss=0.19;
    } else if(kind<0.75) {
        base=tint;gloss=0.27;
    } else if(kind<1.5) {
        base=mix(vec3(0.16,0.21,0.26),tint,0.08);gloss=0.08;
    }
    float ndl=max(dot(n,key),0.0),ndv=clamp(dot(n,v),0.0,1.0);
    vec3 diffuse=vec3(0.435,0.4825,0.56)+vec3(0.5575,0.4825,0.37)*ndl;
    if(kind<1.5) {
        // Sky and broad reflected fill reveal ceramic facets on the side away
        // from the sun. A constant ambient term made that whole flank flat grey.
        float sky=0.5+0.5*clamp(n.z,-1.0,1.0);
        float fill=max(dot(n,normalize(vec3(0.55,0.65,0.50))),0.0);
        diffuse=vec3(0.485,0.52,0.5725)+vec3(0.19,0.19,0.17)*sky+
                vec3(0.31,0.265,0.20)*ndl+vec3(0.0775,0.0975,0.1275)*fill;
    }
    // Stable material form independent of which side faces the camera: a
    // soft contact gradient anchors the wall, and sky fill reveals its bevel.
    // Keep the directional sun and floor shadows world-fixed.
    if(kind>1.5) diffuse+=vec3(0.055,0.065,0.075)*max(n.z,0.0);
    float contact=kind>1.5 ? mix(0.76,1.0,smoothstep(0.0,0.70,position.z)) : 1.0;
    vec3 result=base*diffuse*contact;
    if(detailed>0.5) {
        float highlight=gloss*pow(max(dot(n,normalize(key+v)),0.0),96.0);
        float broad=0.05*pow(max(dot(n,normalize(key+v)),0.0),14.0);
        float reflectance=0.10+0.22*pow(1.0-ndv,5.0);
        if(kind>1.5) reflectance*=0.5875;
        else if(kind<0.25) reflectance*=0.45;
        else if(kind<0.75) reflectance*=0.70;
        else if(kind<1.5) reflectance*=0.35;
        vec3 reflected=reflect(-v,n);
        vec3 environmentColour=sunSky(reflected);
        if(reflected.z<0.0) environmentColour=lightFloor(reflected,max(position.z,0.1));
        result=mix(result,environmentColour,reflectance);
        result+=(highlight+broad)*vec3(1.0,0.90,0.76);
    }
    if(kind>=0.25 && kind<0.75) {
        // A restrained coloured lift keeps the recessed panel readable at game
        // distance, without turning the whole ceramic shell into a neon object.
        result+=tint*(0.025+0.035*pow(1.0-ndv,2.0));
    }
    float alpha=kind>1.5?colour.a:1.0;
    if(mirrored) {
        // Polished, not a second opaque arena: attenuate reflected geometry
        // with surface roughness and Fresnel response at its floor intersection.
        float down=abs(normalize(eye-positionWorld).z);
        alpha*=(0.30+0.24*pow(1.0-down,5.0))*exp(-0.38*max(position.z,0.0))*(1.0-fog);
    }
    vec3 horizon=sunSky(normalize(vec3(positionWorld.xy-eye.xy,0.000001)));
    result=mix(result,horizon,fog);
    if(mirrored) {
        if(alpha<0.002) discard;
        // Composite against the same analytic floor as the background, then
        // write depth. Nearest reflected geometry wins without order-dependent
        // alpha accumulation. All floor shadows are drawn in a later pass.
        vec3 floorColour=lightFloor(normalize(positionWorld-eye),max(eye.z,0.1));
        result=mix(floorColour,result,alpha);alpha=1.0;
    }
    gl_FragColor=vec4(result,alpha);
}
)GLSL";
GLuint shader(GLenum kind,const char* source) {
    const char* sources[]={"#version 120\n",sunsetLighting,source};
    GLuint object=createShader(kind);shaderSource(object,3,sources,nullptr);compileShader(object);
    GLint good=0;getShaderiv(object,GL_COMPILE_STATUS,&good);
    if(!good) {char log[2048]={};getShaderLog(object,sizeof(log),nullptr,log);std::cerr<<log<<'\n';deleteShader(object);return 0;}
    return object;
}
GLuint program(const char* vertex,const char* fragment) {
    GLuint v=shader(GL_VERTEX_SHADER,vertex),f=shader(GL_FRAGMENT_SHADER,fragment);
    if(!v || !f) {if(v) deleteShader(v);if(f) deleteShader(f);return 0;}
    GLuint result=createProgram();attachShader(result,v);attachShader(result,f);linkProgram(result);
    deleteShader(v);deleteShader(f);
    GLint good=0;getProgramiv(result,GL_LINK_STATUS,&good);
    if(!good) {char log[2048]={};getProgramLog(result,sizeof(log),nullptr,log);std::cerr<<log<<'\n';deleteProgram(result);return 0;}
    return result;
}
void initialize() {
    if(attempted) return;attempted=true;
#define LOAD(name,glname) name=reinterpret_cast<decltype(name)>(SDL_GL_GetProcAddress(glname));if(!name) {std::cerr<<"detached shaders: "<<glname<<" unavailable; using gradient and studio-light fallbacks\n";return;}
    LOAD(createShader,"glCreateShader");LOAD(shaderSource,"glShaderSource");LOAD(compileShader,"glCompileShader");
    LOAD(getShaderiv,"glGetShaderiv");LOAD(getShaderLog,"glGetShaderInfoLog");LOAD(deleteShader,"glDeleteShader");
    LOAD(createProgram,"glCreateProgram");LOAD(attachShader,"glAttachShader");LOAD(linkProgram,"glLinkProgram");
    LOAD(getProgramiv,"glGetProgramiv");LOAD(getProgramLog,"glGetProgramInfoLog");LOAD(deleteProgram,"glDeleteProgram");
    LOAD(useProgram,"glUseProgram");LOAD(uniformLocation,"glGetUniformLocation");
    LOAD(uniform1f,"glUniform1f");LOAD(uniform3f,"glUniform3f");LOAD(uniform4f,"glUniform4f");
#undef LOAD
    environment=program(environmentVertex,environmentFragment);
    material=program(materialVertex,materialFragment);
    // Uniform locations belong to a linked program; refresh on each context rebuild.
    if(environment) {
        ray00Uniform=uniformLocation(environment,"ray00");
        rayDxUniform=uniformLocation(environment,"rayDx");
        rayDyUniform=uniformLocation(environment,"rayDy");
        heightUniform=uniformLocation(environment,"height");
    }
    if(material) {
        tintUniform=uniformLocation(material,"tint");
        eyeUniform=uniformLocation(material,"eye");
        kindUniform=uniformLocation(material,"kind");
        reflectionPassUniform=uniformLocation(material,"reflectionPass");
        floorPassUniform=uniformLocation(material,"floorPass");
        detailedUniform=uniformLocation(material,"detailed");
    }
    std::cerr<<"detached shaders: atmosphere="<<(environment?"ready":"fallback")<<", material="<<(material?"ready":"fallback")<<'\n';
}
void clear() {
    if(deleteProgram) {if(environment) deleteProgram(environment);if(material) deleteProgram(material);}
    environment=material=0;attempted=false;materialActive=false;mirrorActive=false;
    if(scaledTexture) glDeleteTextures(1,&scaledTexture);
    scaledTexture=0;scaledWidth=scaledHeight=0;scaledWorld=false;
}
rCallbackBeforeScreenModeChange clearBeforeChange(&clear);
}
void sr_LightWorldBegin() {
    RenderEnd(true);scaledWorld=false;
    glGetIntegerv(GL_VIEWPORT,worldViewport);
    const int scale=std::max(50,std::min(100,sr_lightRenderScale));
    if(scale==100 || worldViewport[2]<2 || worldViewport[3]<2) return;
    int width=std::max(1,worldViewport[2]*scale/100),height=std::max(1,worldViewport[3]*scale/100);
    GLint maxSize=0;glGetIntegerv(GL_MAX_TEXTURE_SIZE,&maxSize);
    if(width>maxSize || height>maxSize) return; // Native output if scaling cannot be supported.
    glPushAttrib(GL_TEXTURE_BIT);
    if(!scaledTexture) glGenTextures(1,&scaledTexture);
    glBindTexture(GL_TEXTURE_2D,scaledTexture);
    if(width!=scaledWidth || height!=scaledHeight) {
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGB8,width,height,0,GL_RGB,GL_UNSIGNED_BYTE,0);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        scaledWidth=width;scaledHeight=height;
    }
    glPopAttrib();scaledWorld=true;
    // Reduce only the 3D raster viewport. Camera projection, gameplay and all
    // full-resolution menu/HUD drawing remain unchanged.
    glViewport(worldViewport[0],worldViewport[1],width,height);
}
void sr_LightWorldEnd() {
    if(!scaledWorld) return;
    RenderEnd(true);initialize();
    GLint mode,previous=0;glGetIntegerv(GL_MATRIX_MODE,&mode);
    if(useProgram) {glGetIntegerv(GL_CURRENT_PROGRAM,&previous);useProgram(0);}
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glBindTexture(GL_TEXTURE_2D,scaledTexture);glReadBuffer(GL_BACK);
    glCopyTexSubImage2D(GL_TEXTURE_2D,0,0,0,worldViewport[0],worldViewport[1],scaledWidth,scaledHeight);
    glViewport(worldViewport[0],worldViewport[1],worldViewport[2],worldViewport[3]);
    glDisable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);glDisable(GL_SCISSOR_TEST);
    glDisable(GL_BLEND);glDisable(GL_LIGHTING);glDisable(GL_ALPHA_TEST);glDisable(GL_FOG);glDisable(GL_CULL_FACE);
    glEnable(GL_TEXTURE_2D);glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_REPLACE);
    TexMatrix();glPushMatrix();glLoadIdentity();
    ProjMatrix();glPushMatrix();glLoadIdentity();ModelMatrix();glPushMatrix();glLoadIdentity();
    BeginQuads();
    glTexCoord2f(0,0);glVertex2f(-1,-1);glTexCoord2f(1,0);glVertex2f(1,-1);
    glTexCoord2f(1,1);glVertex2f(1,1);glTexCoord2f(0,1);glVertex2f(-1,1);
    RenderEnd(true);
    ModelMatrix();glPopMatrix();ProjMatrix();glPopMatrix();TexMatrix();glPopMatrix();
    glPopAttrib();glViewport(worldViewport[0],worldViewport[1],worldViewport[2],worldViewport[3]);
    if(useProgram) useProgram(previous);
    if(mode==GL_PROJECTION) ProjMatrix();else if(mode==GL_TEXTURE) TexMatrix();else ModelMatrix();
    scaledWorld=false;
}

bool sr_LightEnvironment(float height,float cameraX,float cameraY) {
    cameraWorld[0]=cameraX;cameraWorld[1]=cameraY;cameraWorld[2]=height;
    RenderEnd(true);initialize();if(!environment) return false;
    GLdouble view[16],projection[16],rays[3][3];GLint previous;
    glGetDoublev(GL_MODELVIEW_MATRIX,view);glGetDoublev(GL_PROJECTION_MATRIX,projection);
    // This engine stores its view transform in GL_PROJECTION. Unproject the
    // complete transform; reading the diagonal as a plain frustum breaks on yaw.
    const GLint unitViewport[]={0,0,2,2};
    for(int corner=0;corner<3;++corner) {
        GLdouble nearPoint[3];
        if(!gluUnProject(corner==1?2:0,corner==2?2:0,0,view,projection,unitViewport,
                         &nearPoint[0],&nearPoint[1],&nearPoint[2])) return false;
        if(!gluUnProject(corner==1?2:0,corner==2?2:0,.5,view,projection,unitViewport,
                         &rays[corner][0],&rays[corner][1],&rays[corner][2])) return false;
        // Subtract two points from the same matrix. Subtracting the separately
        // supplied camera position amplifies float translation error when the
        // legacy adaptive near plane shrinks to 0.0001 beside a wall.
        for(int axis=0;axis<3;++axis) rays[corner][axis]-=nearPoint[axis];
    }
    glGetIntegerv(GL_CURRENT_PROGRAM,&previous);
    glPushAttrib(GL_ENABLE_BIT | GL_DEPTH_BUFFER_BIT | GL_CURRENT_BIT);
    glDisable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);glDisable(GL_FOG);glDisable(GL_BLEND);glDisable(GL_ALPHA_TEST);
    glDisable(GL_TEXTURE_2D);glDisable(GL_CULL_FACE);
    useProgram(environment);
    uniform3f(ray00Uniform,rays[0][0],rays[0][1],rays[0][2]);
    uniform3f(rayDxUniform,rays[1][0]-rays[0][0],rays[1][1]-rays[0][1],rays[1][2]-rays[0][2]);
    uniform3f(rayDyUniform,rays[2][0]-rays[0][0],rays[2][1]-rays[0][1],rays[2][2]-rays[0][2]);
    uniform1f(heightUniform,std::max(.1f,height));
    BeginQuads();glVertex2f(-1,-1);glVertex2f(1,-1);glVertex2f(1,1);glVertex2f(-1,1);RenderEnd(true);
    useProgram(previous);glPopAttrib();return true;
}
void sr_LightMaterial(float r,float g,float b,float kind) {
    RenderEnd(true);initialize();if(!material) return;
    if(!materialActive) {glGetIntegerv(GL_CURRENT_PROGRAM,&previousMaterial);materialActive=true;}
    useProgram(material);uniform3f(tintUniform,r,g,b);
    uniform3f(eyeUniform,cameraWorld[0],cameraWorld[1],cameraWorld[2]);
    uniform1f(kindUniform,kind);
    uniform1f(reflectionPassUniform,mirrorActive?1.f:0.f);
    uniform1f(floorPassUniform,floorPass?1.f:0.f);
    uniform1f(detailedUniform,sr_lightShading?1.f:0.f);
}
void sr_LightMaterialEnd() {
    if(materialActive) {RenderEnd(true);useProgram(previousMaterial);materialActive=false;}
}
void sr_LightCycleGlow(float r,float g,float b,const std::function<void()>& drawBody) {
    RenderEnd(true);initialize();if(!material || mirrorActive) return;
    glPushAttrib(GL_ENABLE_BIT|GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT|GL_CURRENT_BIT);
    glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE);glDepthMask(GL_FALSE);
    // Two small normal-expanded shells provide a compact aura; opaque original
    // geometry drawn afterward covers their centres. Depth testing stays on.
    sr_LightMaterial(r,g,b,-2);drawBody();
    sr_LightMaterial(r,g,b,-1);drawBody();
    sr_LightMaterialEnd();RenderEnd(true);glPopAttrib();
}
// Reflect an already-positioned model across the world floor. Prepending this
// transform also handles bike lean and wheel rotations without changing poses.
bool sr_LightReflectionBegin() {
    RenderEnd(true);initialize();if(!material || !sr_lightReflections) return false;
    glPushAttrib(GL_ENABLE_BIT|GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT|GL_POLYGON_BIT);
    GLint frontFace;glGetIntegerv(GL_FRONT_FACE,&frontFace);
    // rModel::Render enables culling inside cached lists, so winding must follow
    // the negative-determinant mirror transform even when a list is reused.
    glFrontFace(frontFace==GL_CCW?GL_CW:GL_CCW);
    glDisable(GL_CULL_FACE);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_TRUE);
    GLfloat model[16];glGetFloatv(GL_MODELVIEW_MATRIX,model);
    for(int column=0;column<4;++column) model[column*4+2]*=-1;
    glPushMatrix();glLoadMatrixf(model);mirrorActive=true;return true;
}
void sr_LightReflectionEnd() {
    sr_LightMaterialEnd();glPopMatrix();glPopAttrib();mirrorActive=false;
}
void sr_LightSceneBegin() {
    RenderEnd(true);initialize();floorDraws.clear();floorPass=false;sceneActive=material!=0;
    glGetFloatv(GL_MODELVIEW_MATRIX,sceneModel);
}
bool sr_LightQueueFloor(const std::function<void()>& draw) {
    if(!sr_lightShadows) return true;
    if(!sceneActive || floorPass) return false;
    floorDraws.push_back(draw);return true;
}
void sr_LightSceneEnd() {
    if(!sceneActive) return;
    RenderEnd(true);
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    ModelMatrix();glPushMatrix();glLoadMatrixf(sceneModel);
    floorPass=true;
    for(const auto& draw:floorDraws) draw();
    floorPass=false;floorDraws.clear();sceneActive=false;
    ModelMatrix();glPopMatrix();glPopAttrib();
}
void sr_LightWallsBegin() {
    RenderEnd(true);
    glPushAttrib(GL_ENABLE_BIT|GL_COLOR_BUFFER_BIT|GL_CURRENT_BIT|GL_DEPTH_BUFFER_BIT|GL_POLYGON_BIT);
    glDisable(GL_TEXTURE_2D);glDisable(GL_LIGHTING);glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    sr_LightMaterial(1,1,1,2);
}
void sr_LightWallsEnd() {sr_LightMaterialEnd();RenderEnd(true);glPopAttrib();}

void sr_LightRibbon(const srLightRibbonPoint& a,const srLightRibbonPoint& b,
                    float r,float g,float blue,float alphaA,float alphaB) {
    float dx=b.x-a.x,dy=b.y-a.y,len=std::sqrt(dx*dx+dy*dy);
    if(len<.00001f || (a.height<=0 && b.height<=0)) return;
    const float nx=-dy/len,ny=dx/len;
    RenderEnd(true);
    // Sun-cast shadow on the infinite plane. The same fixed direction is used
    // by sunDirection() above; projection follows actual wall height and lean.
    if(sr_lightShadows && (!materialActive || !sceneActive || floorPass || rDisplayList::IsRecording())) {
    glDepthMask(GL_FALSE);glNormal3f(0,0,1);glTexCoord2f(0,-1);
    const float shadowFractions[]={0,.20f,.45f,.70f,.90f,1.08f,1.25f,1.40f};
    const float shadowAlpha[]={.14f,.14f,.135f,.12f,.09f,.055f,.02f,0};
    BeginQuadStrip();
    for(int i=0;i<8;++i) {
        float f=shadowFractions[i];
        glColor4f(.25f,.29f,.39f,shadowAlpha[i]*alphaA);
        glVertex3f(a.x+f*(a.leanX+2.f*a.height),a.y+f*(a.leanY+2.5f*a.height),.006f);
        glColor4f(.25f,.29f,.39f,shadowAlpha[i]*alphaB);
        glVertex3f(b.x+f*(b.leanX+2.f*b.height),b.y+f*(b.leanY+2.5f*b.height),.006f);
    }
    RenderEnd(true);
    // A narrow floor contact cue: no projected hard-edged or moving shadow map.
    glDepthMask(GL_FALSE);
    glNormal3f(0,0,1);glTexCoord2f(0,-1);
    for(int side=-1;side<=1;side+=2) {
        BeginQuadStrip();
        const float widths[]={.025f,.09f,.25f,.46f};
        const float opacity[]={.16f,.105f,.025f,0};
        for(int i=0;i<4;++i) {
            glColor4f(.25f,.29f,.39f,opacity[i]*alphaA*std::min(1.f,a.height));
            glVertex3f(a.x+nx*side*widths[i],a.y+ny*side*widths[i],.008f);
            glColor4f(.25f,.29f,.39f,opacity[i]*alphaB*std::min(1.f,b.height));
            glVertex3f(b.x+nx*side*widths[i],b.y+ny*side*widths[i],.008f);
        }
        RenderEnd(true);
    }
    glDepthMask(GL_TRUE);
    }
    // The deferred floor pass draws shadows only. The shader previously
    // discarded these ribbon and reflection faces after paying their full cost.
    // Legacy lists are shared by both passes. Record all geometry once so a
    // cached list still contains shadows when replayed with floorPass enabled.
    if(materialActive && sceneActive && floorPass && !rDisplayList::IsRecording()) return;
    // Eight faces form a slim bevelled profile. Its centre remains the exact
    // original collision line; only the visible surface gains thickness.
    const float offset[]={-.035f,-.05f,-.05f,-.025f,.025f,.05f,.05f,.035f};
    const float fraction[]={0,.025f,.965f,1,1,.965f,.025f,0};
    // Draw the same bevelled ribbon below the floor before the opaque ribbon.
    // Shader fallback draws only the real geometry.
    for(int pass=materialActive && sr_lightReflections?0:1;pass<2;++pass) {
    bool reflected=pass==0;
    // Reflection flips winding. Cull the hidden profile faces so the surface
    // and its lighting correspond to the visible outside of the ribbon.
    if(reflected) {glEnable(GL_CULL_FACE);glCullFace(GL_BACK);glFrontFace(GL_CW);}
    else {glDisable(GL_CULL_FACE);glFrontFace(GL_CCW);}
    BeginQuads();
    for(int i=0;i<8;++i) {
        int j=(i+1)%8;
        const srLightRibbonPoint* ends[]={&a,&b,&b,&a};
        const int profile[]={i,i,j,j};
        float points[4][3];
        for(int v=0;v<4;++v) {
            const srLightRibbonPoint& p=*ends[v];int k=profile[v];float f=fraction[k];
            const float widthScale=std::min(1.f,std::max(0.f,p.height)*10.f);
            points[v][0]=p.x+nx*offset[k]*widthScale+p.leanX*f;
            points[v][1]=p.y+ny*offset[k]*widthScale+p.leanY*f;points[v][2]=p.height*f;
        }
        float u[3],v[3];
        for(int k=0;k<3;++k) {u[k]=points[1][k]-points[0][k];v[k]=points[3][k]-points[0][k];}
        float normal[]={u[1]*v[2]-u[2]*v[1],u[2]*v[0]-u[0]*v[2],u[0]*v[1]-u[1]*v[0]};
        float nl=std::sqrt(normal[0]*normal[0]+normal[1]*normal[1]+normal[2]*normal[2]);
        if(nl<.0000001f) continue;
        glNormal3f(normal[0]/nl,normal[1]/nl,(reflected?-1:1)*normal[2]/nl);
        for(int v=0;v<4;++v) {
            int k=profile[v];float f=fraction[k];
            glColor4f(r,g,blue,(v==0||v==3)?alphaA:alphaB);glTexCoord2f(0,reflected?-2.f:f);
            if(reflected) points[v][2]*=-1;
            glVertex3fv(points[v]);
        }
    }
    RenderEnd(true);
    }
}
// Floor-only death ripple. Independent of sparks, explosion settings and kill credit.
void sr_LightElimination(float x,float y,float age,float r,float g,float b) {
    if(age<0 || age>=1.6f) return;
    const float t=age/1.6f,ease=1-std::pow(1-t,3.f),fade=std::min(1.f,(1-t)/.45f);
    RenderEnd(true);
    GLint program=0;if(useProgram) {glGetIntegerv(GL_CURRENT_PROGRAM,&program);useProgram(0);}
    glPushAttrib(GL_ENABLE_BIT|GL_CURRENT_BIT|GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT|GL_POLYGON_BIT|GL_LIGHTING_BIT);
    glDisable(GL_TEXTURE_2D);glDisable(GL_LIGHTING);glDisable(GL_CULL_FACE);glDisable(GL_ALPHA_TEST);glDisable(GL_FOG);
    glEnable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    // A travelling slope changes the floor's light softly: no outlined rings,
    // coloured ink or dark border. Opposite slopes catch the same fixed sun.
    const float radius=.6f+4.8f*ease,extent=8.5f;
    glShadeModel(GL_SMOOTH);
    for(int band=0;band<24;++band) {
        BeginQuadStrip();
        for(int i=0;i<=48;++i) {
            const float angle=i*6.2831853f/48,c=std::cos(angle),s=std::sin(angle);
            for(int side=0;side<2;++side) {
                float d=(band+side)*extent/24.f,q=d-radius;
                float envelope=std::exp(-q*q*.60f)*std::min(1.f,d*d*.6f);
                float slope=envelope*std::sin(q*2.1f)*(c*.62f+s*.78f);
                float alpha=std::abs(slope)*fade*.16f;
                if(slope>0) glColor4f(.96f,.98f,1.f,alpha);
                else glColor4f(.48f,.59f,.65f,alpha);
                glVertex3f(x+c*d,y+s*d,.07f);
            }
        }
        RenderEnd(true);
    }
    RenderEnd(true);glPopAttrib();if(useProgram) useProgram(program);
}
#endif
