// Compiled only into the temporary smoke-test frontend.
#pragma once

static bool checkKnobs() {
    for (int k=0;k<4;++k) {
        int x=178+k*136;
        int &value=crt().knobs[k];
        mouseClick(x,964,SDL_BUTTON_LEFT,KMOD_NONE);
        if (value!=1) return false;
        mouseClick(x,964,SDL_BUTTON_LEFT,KMOD_SHIFT);
        if (value!=0) return false;
        mouseClick(x,964,SDL_BUTTON_RIGHT,KMOD_NONE);
        if (value!=-1) return false;
        scrollKnob(x,964,.5f);
        scrollKnob(x,964,.5f);
        if (value!=0) return false;
        scrollKnob(x,964,-10);
        if (value!=-5) return false;
        scrollKnob(x,964,10);
        if (value!=5) return false;
        scrollKnob(x,964,-5);
    }
    scrollKnob(890,962,1);
    return !closed;
}

static bool passed=false;
static bool smokePoll(SDL_Window *window, SDL_Event *out) {
    if (SDL_PollEvent(out)) return true;
    enum Stage { initial, fullscreen, restored, guest };
    static Stage stage=initial;
    static Uint32 start=SDL_GetTicks();
    static int width, height;
    Uint32 elapsed=SDL_GetTicks()-start;
    if (elapsed>8000) {
        const char *steps[]={"initial window","fullscreen","window restoration","monitor response"};
        fprintf(stderr,"Timed out waiting for %s\n",steps[stage]);
        out->type=SDL_QUIT;
        return true;
    }
    if (elapsed<400) return false;
    if (stage==guest) {
        const char expected[]="FF00: D8 58 A0 7F";
        if (std::search(screen.cells.begin(),screen.cells.end(),expected,expected+sizeof(expected)-1)==screen.cells.end()) return false;
        passed=true;
        out->type=SDL_QUIT;
        return true;
    }

    int w,h;
    SDL_GetWindowSize(window,&w,&h);
    bool full=SDL_GetWindowFlags(window)&SDL_WINDOW_FULLSCREEN;
    if (stage==initial) {
        if (full || w<=0 || h<=0) return false;
        if (!checkKnobs()) {
            fprintf(stderr,"Knob controls failed\n");
            out->type=SDL_QUIT;
            return true;
        }
        width=w;
        height=h;
    } else if (stage==fullscreen) {
        if (!full || (w==width && h==height)) return false;
    } else if (full || w!=width || h!=height) return false;

    SDL_Event event{};
    if (stage==restored) {
        event.type=SDL_TEXTINPUT;
        event.text.windowID=SDL_GetWindowID(window);
        strcpy(event.text.text,"ff00.ff03");
        SDL_Event enter{};
        enter.type=SDL_KEYDOWN;
        enter.key.keysym.sym=SDLK_RETURN;
        SDL_PushEvent(&enter);
        stage=guest;
    } else {
        event.type=SDL_KEYDOWN;
        event.key.windowID=SDL_GetWindowID(window);
        event.key.state=SDL_PRESSED;
        event.key.keysym.sym=SDLK_F11;
        stage=stage==initial ? fullscreen : restored;
    }
    *out=event;
    start=SDL_GetTicks();
    return true;
}
