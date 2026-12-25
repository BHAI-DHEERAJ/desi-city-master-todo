#include "desi/renderer.hpp"
#include "desi/game.hpp"
#include "desi/navigation.hpp"
#include <android/input.h>
#include <android/log.h>
#include <android/native_window.h>
#include <android_native_app_glue.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <chrono>
#include <cmath>
#include <algorithm>
#include <array>
#include <fstream>
#include <iterator>
#include <cstdio>
#include <string>
#include <sstream>

using namespace desi;
namespace {
constexpr const char* tag="DesiCity";
std::string readPackagedFile(AAssetManager* manager,const std::string& path) {
    AAsset* asset=AAssetManager_open(manager,path.c_str(),AASSET_MODE_BUFFER);
    if(!asset) return {};
    std::string data(static_cast<size_t>(AAsset_getLength(asset)),'\0');
    size_t at=0;
    while(at<data.size()) {
        int n=AAsset_read(asset,data.data()+at,data.size()-at);
        if(n<=0) break;
        at+=static_cast<size_t>(n);
    }
    AAsset_close(asset); data.resize(at); return data;
}
bool loadMapPhases(AAssetManager* assets,World& world) {
    const std::string base="maps/phases/";
    std::istringstream index(readPackagedFile(assets,base+"index.txt"));
    std::string name,error; World loaded; int count=0;
    while(index>>name) {
        if(name.find('/')!=std::string::npos || name.find('\\')!=std::string::npos ||
           name.find("..")!=std::string::npos ||
           !loaded.loadPhase(readPackagedFile(assets,base+name),error)) {
            __android_log_print(ANDROID_LOG_ERROR,tag,"Could not load map phase %s",name.c_str());
            return false;
        }
        ++count;
    }
    if(!count) return false;
    if(!loaded.loadCity(readPackagedFile(assets,"maps/osm/mumbai_worli/city.features"),error)) {
        __android_log_print(ANDROID_LOG_ERROR,tag,"Could not load Mumbai city features"); return false;
    }
    if(!loaded.loadTraffic(readPackagedFile(assets,"maps/osm/mumbai_worli/traffic.routes"),error)) {
        __android_log_print(ANDROID_LOG_ERROR,tag,"Could not load Mumbai traffic routes"); return false;
    }
    loaded.setTileLoader([assets](int x,int z) {
        return readPackagedFile(assets,"maps/osm/miami/tiles/"+std::to_string(x)+"_"+std::to_string(z)+".city");
    });
    world=std::move(loaded); return true;
}
struct App {
    android_app* native;
    EGLDisplay display=EGL_NO_DISPLAY;
    EGLSurface surface=EGL_NO_SURFACE;
    EGLContext context=EGL_NO_CONTEXT;
    Renderer renderer;
    World world;
    Game game;
    float yaw=0,pitch=0.42f,stickX=0,stickY=0,lastX=0,lastY=0,phase=0,walking=0,elapsed=0;
    float lookIdle=0;
    int stickId=-1,lookId=-1,width=0,height=0;
    bool focused=false,ready=false,paused=false;
    std::array<bool,256> keys{};
    std::chrono::steady_clock::time_point last=std::chrono::steady_clock::now();
    float saveTimer=0;
    float talkTimer=0;
    bool nearbyPerson=false;
    explicit App(android_app* a):native(a) {
        if(!loadMapPhases(native->activity->assetManager,world))
            __android_log_print(ANDROID_LOG_ERROR,tag,"Using procedural fallback map");
        std::ifstream in(savePath());
        bool restored=false;
        if(in) {
            std::string data((std::istreambuf_iterator<char>(in)),std::istreambuf_iterator<char>());
            restored=game.restore(data);
            if(!restored) __android_log_print(ANDROID_LOG_WARN,tag,"Ignoring invalid save");
        }
        if(!restored) game.travel(world,destinations[0].position);
        world.update(game.player);
        if((!game.driving && world.blocked(game.player.x,game.player.z,0.32f)) ||
           !game.vehicle.fits(world,game.vehicle.position,game.vehicle.heading)) {
            game=Game{}; game.travel(world,destinations[0].position); world.update(game.player);
        }
        if(game.driving) yaw=game.vehicle.heading;
    }
    std::string savePath() const { return std::string(native->activity->internalDataPath)+"/city-save.txt"; }
    void save() const {
        std::string path=savePath(),temp=path+".tmp";
        std::ofstream out(temp,std::ios::trunc);
        out<<game.serialize(); out.close();
        if(!out || std::rename(temp.c_str(),path.c_str())!=0)
            __android_log_print(ANDROID_LOG_WARN,tag,"Could not save game");
    }
    void resetTouch() { stickId=lookId=-1; stickX=stickY=0; }
    void stop() {
        ready=false;
        if(display!=EGL_NO_DISPLAY) {
            if(context!=EGL_NO_CONTEXT && surface!=EGL_NO_SURFACE) {
                eglMakeCurrent(display,surface,surface,context); renderer.shutdown();
            }
            eglMakeCurrent(display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
            if(context!=EGL_NO_CONTEXT) eglDestroyContext(display,context);
            if(surface!=EGL_NO_SURFACE) eglDestroySurface(display,surface);
            eglTerminate(display);
        }
        display=EGL_NO_DISPLAY; surface=EGL_NO_SURFACE; context=EGL_NO_CONTEXT;
        resetTouch(); keys.fill(false);
    }
    bool start() {
        if(!native->window) return false;
        display=eglGetDisplay(EGL_DEFAULT_DISPLAY);
        if(display==EGL_NO_DISPLAY || !eglInitialize(display,nullptr,nullptr)) { stop(); return false; }
        const EGLint attrs[]={EGL_RENDERABLE_TYPE,EGL_OPENGL_ES3_BIT_KHR,EGL_SURFACE_TYPE,EGL_WINDOW_BIT,
            EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_DEPTH_SIZE,24,EGL_NONE};
        EGLConfig config; EGLint count=0,format=0;
        if(!eglChooseConfig(display,attrs,&config,1,&count) || !count) { stop(); return false; }
        eglGetConfigAttrib(display,config,EGL_NATIVE_VISUAL_ID,&format);
        ANativeWindow_setBuffersGeometry(native->window,0,0,format);
        surface=eglCreateWindowSurface(display,config,native->window,nullptr);
        const EGLint ctxAttrs[]={EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE};
        context=eglCreateContext(display,config,EGL_NO_CONTEXT,ctxAttrs);
        if(surface==EGL_NO_SURFACE || context==EGL_NO_CONTEXT ||
           !eglMakeCurrent(display,surface,surface,context)) { stop(); return false; }
        if(!renderer.initialize(native->activity->assetManager)) {
            __android_log_print(ANDROID_LOG_ERROR,tag,"Renderer initialization failed"); stop(); return false;
        }
        eglSwapInterval(display,1);
        ready=true; last=std::chrono::steady_clock::now(); return true;
    }
    void tick() {
        auto now=std::chrono::steady_clock::now();
        float frameSeconds=std::chrono::duration<float>(now-last).count();
        float dt=std::clamp(frameSeconds,0.0f,0.05f); last=now;
        if(!eglQuerySurface(display,surface,EGL_WIDTH,&width) ||
           !eglQuerySurface(display,surface,EGL_HEIGHT,&height) || width<=0 || height<=0) return;
        if(!paused) {
            elapsed+=dt;
            auto key=[&](int code) { return keys[code]?1.0f:0.0f; };
            float x=stickX+std::max(key(AKEYCODE_D),key(AKEYCODE_DPAD_RIGHT))-
                           std::max(key(AKEYCODE_A),key(AKEYCODE_DPAD_LEFT));
            float y=stickY+std::max(key(AKEYCODE_S),key(AKEYCODE_DPAD_DOWN))-
                           std::max(key(AKEYCODE_W),key(AKEYCODE_DPAD_UP));
            float length=std::sqrt(x*x+y*y);
            if(length>1) { x/=length; y/=length; }
            float look=key(AKEYCODE_R)-key(AKEYCODE_Q);
            if(look!=0) { yaw+=look*dt*2.2f; lookIdle=0; }
            game.update(world,dt,x,y,yaw);
            lookIdle+=dt;
            if(game.driving && lookId<0 && lookIdle>0.65f) {
                float turn=std::remainder(game.vehicle.heading-yaw,2*pi);
                yaw+=turn*std::min(1.0f,dt*3.5f);
            }
            float magnitude=std::sqrt(dot(game.movementVelocity,game.movementVelocity));
            walking=game.driving?0:std::min(1.0f,magnitude/4.2f);
            phase+=dt*(game.sprinting?13:9)*walking;
            talkTimer-=dt;
            if(talkTimer<=0) {
                nearbyPerson=!game.driving && world.nearbyRole(game.player,game.clock)!=NpcRole::None;
                talkTimer=0.2f;
            }
            saveTimer+=dt; if(saveTimer>=10) { save(); saveTimer=0; }
        }
        Vec3 player=game.player;
        Vec3 forward={std::sin(yaw),0,-std::cos(yaw)};
        float boom=game.driving?7.2f+std::abs(game.vehicle.speed)*0.055f:5.6f, distance=boom;
        Vec3 eye=player;
        // Shorten the camera boom when it intersects a building.
        for(float d=0.4f;d<=boom;d+=0.2f) {
            Vec3 candidate=player-forward*d;
            if(world.blocked(candidate.x,candidate.z,0.22f)) { distance=std::max(0.4f,d-0.3f); break; }
        }
        eye=player-forward*distance+Vec3{0,1.5f+std::sin(pitch)*distance,0};
        Frame f; f.eye=eye; f.target=player+forward*0.9f+Vec3{0,1.22f,0};
        f.player=player; f.yaw=yaw; f.playerHeading=game.playerHeading;
        f.walkPhase=phase; f.walking=walking; f.time=game.clock; f.frameSeconds=frameSeconds;
        f.vehicle=game.vehicle.position; f.vehicleHeading=game.vehicle.heading;
        f.driving=game.driving; f.canInteract=game.canInteract(world); f.ownedVehicles=game.ownedVehicles();
        f.stickX=stickX; f.stickY=stickY; f.paused=paused; f.width=width; f.height=height;
        f.pose=game.pose; f.poseTime=game.poseTime; f.stamina=game.stamina;
        f.food=game.food; f.water=game.water; f.credits=game.credits;
        f.indoors=game.indoors; f.canEnter=game.canEnterBuilding(world);
        f.sprinting=game.sprinting; f.citations=game.citations;
        f.canTalk=!game.driving && nearbyPerson;
        if(game.dialogueTime>0) f.dialogue=game.dialogue;
        renderer.draw(world,f);
        if(!eglSwapBuffers(display,surface)) {
            __android_log_print(ANDROID_LOG_WARN,tag,"EGL swap failed: %x",eglGetError());
            stop(); if(native->window) start();
        }
    }
    void setStick(float x,float y) {
        ScreenControls c(width,height);
        stickX=(x-c.stickX)/(c.radius*0.63f); stickY=(y-c.stickY)/(c.radius*0.63f);
        float length=std::sqrt(stickX*stickX+stickY*stickY);
        if(length>1) { stickX/=length; stickY/=length; }
    }
    int32_t input(AInputEvent* event) {
        if(AInputEvent_getType(event)==AINPUT_EVENT_TYPE_KEY) {
            int code=AKeyEvent_getKeyCode(event),action=AKeyEvent_getAction(event);
            if(code==AKEYCODE_BACK || code==AKEYCODE_P) {
                if(action==AKEY_EVENT_ACTION_UP) { paused=!paused; resetTouch(); keys.fill(false); save(); }
                return 1;
            }
            switch(code) {
                case AKEYCODE_W: case AKEYCODE_A: case AKEYCODE_S: case AKEYCODE_D:
                case AKEYCODE_DPAD_UP: case AKEYCODE_DPAD_DOWN: case AKEYCODE_DPAD_LEFT: case AKEYCODE_DPAD_RIGHT:
                case AKEYCODE_Q: case AKEYCODE_R: case AKEYCODE_E: case AKEYCODE_F: case AKEYCODE_I:
                case AKEYCODE_SPACE: case AKEYCODE_SHIFT_LEFT: case AKEYCODE_SHIFT_RIGHT: break;
                default: return 0;
            }
            if(code<0 || code>=static_cast<int>(keys.size())) return 0;
            keys[code]=action==AKEY_EVENT_ACTION_DOWN;
            if(!paused && action==AKEY_EVENT_ACTION_DOWN && AKeyEvent_getRepeatCount(event)==0) {
                if(code==AKEYCODE_E && game.interact(world)) { yaw=game.vehicle.heading; resetTouch(); save(); }
                else if(code==AKEYCODE_F) game.talk(world);
                else if(code==AKEYCODE_I && game.enterBuilding(world)) { resetTouch(); save(); }
                else if(code==AKEYCODE_SPACE) game.jump();
                else if(code==AKEYCODE_SHIFT_LEFT || code==AKEYCODE_SHIFT_RIGHT) game.toggleSprint();
            }
            return 1;
        }
        if(AInputEvent_getType(event)!=AINPUT_EVENT_TYPE_MOTION || width<=0 || height<=0) return 0;
        int action=AMotionEvent_getAction(event), kind=action&AMOTION_EVENT_ACTION_MASK;
        int index=(action&AMOTION_EVENT_ACTION_POINTER_INDEX_MASK)>>AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT;
        if(kind==AMOTION_EVENT_ACTION_CANCEL) { resetTouch(); return 1; }
        if(kind==AMOTION_EVENT_ACTION_DOWN || kind==AMOTION_EVENT_ACTION_POINTER_DOWN) {
            float x=AMotionEvent_getX(event,index), y=AMotionEvent_getY(event,index);
            int id=AMotionEvent_getPointerId(event,index);
            ScreenControls c(width,height);
            if((x-c.pauseX)*(x-c.pauseX)+(y-c.pauseY)*(y-c.pauseY)<=c.pauseRadius*c.pauseRadius*1.6f) {
                paused=!paused; resetTouch(); save(); return 1;
            }
            if(paused) {
                int destination=travelHit(x,y,width,height);
                if(destination>=0 && game.travel(world,destinations[destination].position)) {
                    paused=false; resetTouch(); save();
                }
                return 1;
            }
            int movement=movementHit(x,y,width,height);
            if(movement>=0 && !game.driving) {
                if(game.indoors) {
                    if(movement==0) game.work();
                    else if(movement==1) game.buySupplies();
                    else if(movement==2) { game.enterBuilding(world); resetTouch(); save(); }
                } else {
                    if(movement==0) game.toggleSprint();
                    else if(movement==1) game.jump();
                    else if(movement==2) game.talk(world);
                    else if(game.enterBuilding(world)) { resetTouch(); save(); }
                }
                return 1;
            }
            if(game.canInteract(world) && (x-c.actionX)*(x-c.actionX)+(y-c.actionY)*(y-c.actionY)<=c.actionRadius*c.actionRadius*1.3f) {
                if(game.interact(world)) { yaw=game.vehicle.heading; resetTouch(); save(); }
                return 1;
            }
            if(x<width*0.48f && y>height*0.40f && stickId<0) { stickId=id; setStick(x,y); }
            else if(x>=width*0.48f && lookId<0) { lookId=id; lastX=x; lastY=y; }
        } else if(kind==AMOTION_EVENT_ACTION_MOVE && !paused) {
            for(size_t i=0;i<AMotionEvent_getPointerCount(event);++i) {
                int id=AMotionEvent_getPointerId(event,i);
                float x=AMotionEvent_getX(event,i), y=AMotionEvent_getY(event,i);
                if(id==stickId) setStick(x,y);
                if(id==lookId) {
                    lookIdle=0;
                    yaw+=(x-lastX)*0.0055f;
                    pitch=std::clamp(pitch+(y-lastY)*0.004f,0.12f,1.0f);
                    lastX=x; lastY=y;
                }
            }
        } else if(kind==AMOTION_EVENT_ACTION_UP || kind==AMOTION_EVENT_ACTION_POINTER_UP) {
            int id=AMotionEvent_getPointerId(event,index);
            if(id==stickId) { stickId=-1; stickX=stickY=0; }
            if(id==lookId) lookId=-1;
        }
        return 1;
    }
};
void command(android_app* native,int32_t cmd) {
    auto& app=*static_cast<App*>(native->userData);
    switch(cmd) {
        case APP_CMD_INIT_WINDOW: if(!app.ready) app.start(); break;
        case APP_CMD_TERM_WINDOW: app.stop(); break;
        case APP_CMD_GAINED_FOCUS: app.focused=true; app.last=std::chrono::steady_clock::now(); break;
        case APP_CMD_LOST_FOCUS: app.focused=false; app.resetTouch(); app.keys.fill(false); app.save(); break;
        default: break;
    }
}
int32_t input(android_app* native,AInputEvent* event) {
    return static_cast<App*>(native->userData)->input(event);
}
}
void android_main(android_app* native) {
    app_dummy();
    App app(native); native->userData=&app; native->onAppCmd=command; native->onInputEvent=input;
    while(true) {
        int events; android_poll_source* source=nullptr;
        int result=ALooper_pollOnce(app.ready && app.focused ? 0 : -1,nullptr,&events,reinterpret_cast<void**>(&source));
        if(result>=0 && source) source->process(native,source);
        if(native->destroyRequested) { app.stop(); return; }
        if(app.ready && app.focused) app.tick();
    }
}
