// SDL window and key handling adapted from ntvdm/pc and ntvcm/kaypro.
static SDL_Window *window;
static SDL_Renderer *renderer;
static SDL_Texture *texture,*keyTexture;

static SDL_Point windowSize(int display) {
    SDL_Rect area{0,0,1024,768};
    SDL_GetDisplayUsableBounds(display,&area);
    int h=keyboard.viewHeight();
    int w=std::min({CRT::width,area.w*9/10,area.h*9/10*CRT::width/h});
    return {w,w*h/CRT::width};
}

static bool openWindow() {
    SDL_SetMainReady();
#ifdef SDL_HINT_WINDOWS_DPI_AWARENESS
    SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS,"permonitorv2");
#endif
    if (SDL_Init(SDL_INIT_VIDEO)) return false;
    atexit(SDL_Quit);
    SDL_Point size=windowSize(0);
    window=SDL_CreateWindow("Apple-1  |  SANYO VM-4092",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,
                            size.x,size.y,SDL_WINDOW_RESIZABLE|SDL_WINDOW_ALLOW_HIGHDPI);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY,"linear");
    renderer=window ? SDL_CreateRenderer(window,-1,0) : nullptr;
    texture=renderer ? SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGB888,
        SDL_TEXTUREACCESS_STREAMING,CRT::width,CRT::height) : nullptr;
    keyTexture=texture ? SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGB888,
        SDL_TEXTUREACCESS_STATIC,CRT::width,Keyboard::height) : nullptr;
    if (!keyTexture || SDL_RenderSetLogicalSize(renderer,CRT::width,keyboard.viewHeight())) return false;
    SDL_StartTextInput();
    return true;
}

static void present() {
    SDL_RenderClear(renderer);
    SDL_Rect cabinet{0,0,CRT::width,CRT::height};
    SDL_RenderCopy(renderer,texture,nullptr,&cabinet);
    if (keyboard.visible) {
        if (keyboard.dirty)
            SDL_UpdateTexture(keyTexture,nullptr,keyboard.render(),CRT::width*4);
        SDL_Rect board{0,CRT::height,CRT::width,Keyboard::height};
        SDL_RenderCopy(renderer,keyTexture,nullptr,&board);
    }
    SDL_RenderPresent(renderer);
}

static void mouseClick(int x,int y,Uint8 button,SDL_Keymod mods) {
    if (y>=CRT::height) {
        if (button!=SDL_BUTTON_LEFT) return;
        int c=keyboard.press(x,y,SDL_GetTicks());
        if (c==Keyboard::Clear) {
            screen=Screen{};
            dirty=true;
        } else if (c==Keyboard::Reset) {
            keys.clear();
            resetRequested=true;
        } else if (c!=Keyboard::Miss) keys.push_back(char(c));
        return;
    }
    bool decrease=button==SDL_BUTTON_RIGHT || (button==SDL_BUTTON_LEFT && (mods&KMOD_SHIFT));
    click(x,y,decrease?-1:1);
}

static void scrollKnob(int x,int y,float delta) {
    // Accumulate small trackpad movements only over the same knob.
    static int previous=-1;
    static float remainder=0;
    int k=knobAt(x,y);
    if (k!=previous) remainder=0;
    previous=k;
    if (k<0) return;
    remainder+=delta;
    int steps=int(remainder);
    remainder-=steps;
    adjustKnob(k,steps);
}

#ifdef SANYO_SMOKE
#include "smoke.hxx"
#endif
static void poll() {
    SDL_Event e;
#ifdef SANYO_SMOKE
    while (smokePoll(window,&e)) {
#else
    while (SDL_PollEvent(&e)) {
#endif
        if (e.type==SDL_QUIT) { closed=true; return; }
        if (e.type==SDL_RENDER_DEVICE_RESET) dirty=keyboard.dirty=true;
        if (e.type==SDL_WINDOWEVENT) {
            if (e.window.event==SDL_WINDOWEVENT_FOCUS_LOST) keyboard.cancel();
            dirty=true;
        }
        if (e.type==SDL_MOUSEBUTTONUP && e.button.button==SDL_BUTTON_LEFT)
            keyboard.release();
        if (e.type==SDL_MOUSEBUTTONDOWN)
            mouseClick(e.button.x,e.button.y,e.button.button,SDL_GetModState());
        if (e.type==SDL_MOUSEWHEEL) {
            // Unlike button events, mouse state is in window coordinates.
            int x,y;
            float lx,ly;
            SDL_GetMouseState(&x,&y);
            SDL_RenderWindowToLogical(renderer,x,y,&lx,&ly);
            float delta=e.wheel.preciseY;
            if (e.wheel.direction==SDL_MOUSEWHEEL_FLIPPED) delta=-delta;
            scrollKnob(int(lx),int(ly),delta);
        }
        if (e.type==SDL_TEXTINPUT)
            for (const char *s=e.text.text;*s;++s)
                if (*s>=32 && *s<127) keys.push_back(*s);
        if (e.type!=SDL_KEYDOWN) continue;
        auto sym=e.key.keysym.sym;
        if (sym==SDLK_F10 && !e.key.repeat) {
            keyboard.toggle();
            SDL_RenderSetLogicalSize(renderer,CRT::width,keyboard.viewHeight());
            if (!(SDL_GetWindowFlags(window)&(SDL_WINDOW_FULLSCREEN|SDL_WINDOW_MAXIMIZED))) {
                SDL_Point size=windowSize(SDL_GetWindowDisplayIndex(window));
                SDL_SetWindowSize(window,size.x,size.y);
            }
            dirty=true;
        } else if (sym==SDLK_F11 && !e.key.repeat) {
            bool full=SDL_GetWindowFlags(window)&SDL_WINDOW_FULLSCREEN;
            static int width,height;
            if (!full) SDL_GetWindowSize(window,&width,&height);
            if (SDL_SetWindowFullscreen(window,full?0:SDL_WINDOW_FULLSCREEN_DESKTOP))
                fprintf(stderr,"Fullscreen: %s\n",SDL_GetError());
            else if (full) SDL_SetWindowSize(window,width,height);
            dirty=true;
        } else if ((e.key.keysym.mod & KMOD_CTRL) && sym>='a' && sym<='z')
            keys.push_back(char(sym-'a'+1));
        else if (sym==SDLK_KP_ENTER || sym==SDLK_RETURN) keys.push_back(13);
        else if (sym==SDLK_BACKSPACE || sym==SDLK_DELETE) keys.push_back(8);
        else if (sym==SDLK_ESCAPE) keys.push_back(27);
    }
    int c=keyboard.repeat(SDL_GetTicks());
    if (c!=Keyboard::Miss && keys.empty()) keys.push_back(char(c));
}
