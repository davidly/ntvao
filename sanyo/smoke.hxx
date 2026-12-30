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

static bool checkModifiers() {
    Keyboard k;
    auto tap=[&](int x,int y) {
        int c=k.press(x,CRT::height+y,0);
        k.release();
        return c;
    };
    tap(150,312); // Shift
    if (tap(198,120)!='"' || tap(198,120)!='2') return false;
    tap(118,248); // Ctrl
    if (tap(374,248)!=6 || tap(374,248)!='F') return false;
    if (k.press(886,CRT::height+248,0)!='F' || k.repeat(399)!=Keyboard::Miss ||
        k.repeat(400)!='F') return false;
    k.release();
    if (k.repeat(500)!=Keyboard::Miss || tap(550,376)!=' ') return false;
    tap(854,312); // Shift
    k.toggle();
    if (tap(134,120)!=Keyboard::Miss) return false;
    k.toggle();
    return tap(134,120)=='1';
}

static bool passed=false;
static bool smokePoll(SDL_Window *window, SDL_Event *out) {
    // Keep scripted events in logical coordinates, outside SDL's window filters.
    static std::deque<SDL_Event> scripted;
    if (!scripted.empty()) {
        *out=scripted.front();
        scripted.pop_front();
        return true;
    }
    if (SDL_PollEvent(out)) return true;
    enum Stage { initial, fullscreen, restored, hidden, shown, loop, cleared, reset, typing, guest };
    static Stage stage=initial;
    static Uint32 start=SDL_GetTicks();
    static int width,height,index=0;
    Uint32 elapsed=SDL_GetTicks()-start;
    if (elapsed>8000) {
        const char *steps[]={"initial window","fullscreen","window restoration","hidden keyboard",
                             "visible keyboard","6502 loop","clear screen","reset","typing","monitor response"};
        fprintf(stderr,"Timed out waiting for %s\n",steps[stage]);
        out->type=SDL_QUIT;
        return true;
    }
    if (elapsed<(stage==typing ? 60u : 400u)) return false;
    SDL_Event event{};
    auto clickKey=[&](int x,int y) {
        event.type=SDL_MOUSEBUTTONDOWN;
        event.button.button=SDL_BUTTON_LEFT;
        event.button.x=x;
        event.button.y=CRT::height+y;
        SDL_Event up{};
        up.type=SDL_MOUSEBUTTONUP;
        up.button.button=SDL_BUTTON_LEFT;
        scripted.push_back(up);
    };

    int w,h;
    SDL_GetWindowSize(window,&w,&h);
    bool full=SDL_GetWindowFlags(window)&SDL_WINDOW_FULLSCREEN;
    if (stage==initial) {
        if (full || w<=0 || h<=0) return false;
        if (!checkKnobs() || !checkModifiers()) {
            fprintf(stderr,"Knob or keyboard controls failed\n");
            out->type=SDL_QUIT;
            return true;
        }
        width=w;
        height=h;
    } else if (stage==fullscreen) {
        if (!full || (w==width && h==height)) return false;
    } else if (stage==hidden) {
        if (keyboard.visible || w!=h) return false;
    } else if (full || !keyboard.visible || w!=width || h!=height) return false;

    if (stage<=hidden) {
        event.type=SDL_KEYDOWN;
        event.key.windowID=SDL_GetWindowID(window);
        event.key.state=SDL_PRESSED;
        event.key.keysym.sym=stage<=fullscreen ? SDLK_F11 : SDLK_F10;
        stage=Stage(stage+1);
    } else if (stage==shown) {
        // Install JMP $0300 and run it. RESET must work without keyboard polling.
        event.type=SDL_TEXTINPUT;
        strcpy(event.text.text,"300:4c 00 03");
        SDL_Event enter{};
        enter.type=SDL_KEYDOWN;
        enter.key.keysym.sym=SDLK_RETURN;
        scripted.push_back(enter);
        SDL_Event run{};
        run.type=SDL_TEXTINPUT;
        strcpy(run.text.text,"300r");
        scripted.push_back(run);
        scripted.push_back(enter);
        stage=loop;
    } else if (stage==loop) {
        if (cpu.pc!=0x300) return false;
        clickKey(934,184);
        stage=cleared;
    } else if (stage==cleared) {
        if (cpu.pc!=0x300 || screen.cursor || screen.cells!=Screen{}.cells) return false;
        clickKey(902,120);
        stage=reset;
    } else if (stage==reset) {
        if (screen.cells[0]!='\\') return false;
        stage=typing;
    } else if (stage==typing) {
        // Click FF00.FF03 and Return on the Rev B.
        static constexpr SDL_Point command[]={{374,248},{374,248},{710,120},{710,120},{726,312},
                                               {374,248},{374,248},{710,120},{262,120},{870,184}};
        auto point=command[index++];
        clickKey(point.x,point.y);
        if (index==int(SDL_arraysize(command))) stage=guest;
    } else {
        const char expected[]="FF00: D8 58 A0 7F";
        if (std::search(screen.cells.begin(),screen.cells.end(),expected,expected+sizeof(expected)-1)==screen.cells.end()) return false;
        passed=true;
        event.type=SDL_QUIT;
    }
    *out=event;
    start=SDL_GetTicks();
    return true;
}
