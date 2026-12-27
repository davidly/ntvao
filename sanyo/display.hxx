// Run on the emulator's main thread, including Cocoa's SDL event loop.
#pragma once
#include "crt.hxx"
#include <cstdarg>
#include <deque>
#include <chrono>
#include <thread>

namespace sanyo {
// Build the lookup tables only when a monitor window is actually used.
static CRT& crt() {
    static CRT instance;
    return instance;
}
static Screen screen;
static std::deque<char> keys;
static bool dirty=true, closed=false;
static const uint32_t *pixels=nullptr;

static int knobAt(int x,int y) {
    for (int k=0;k<4;++k) {
        int dx=x-178-k*136,dy=y-964;
        if (dx*dx+dy*dy<=45*45) return k;
    }
    return -1;
}

static void adjustKnob(int k,int step) {
    if (k<0 || !step) return;
    crt().knobs[k]=std::clamp(crt().knobs[k]+step,-5,5);
    dirty=true;
}

static void click(int x,int y,int step) {
    if (x>=826 && x<=954 && y>=941 && y<=983) closed=true;
    adjustKnob(knobAt(x,y),step);
}

#ifdef _WIN32
#include "win.hxx"
#else
#include "sdl.hxx"
#endif

static bool update(bool force=false) {
    if (closed) return false;
    using namespace std::chrono;
    static auto next=steady_clock::now();
    static bool last=false;
    auto now=steady_clock::now();
    if (!force && now<next) return !closed;
    next=now+milliseconds(16);
    poll();
    if (closed) return false;
    bool blink=(duration_cast<milliseconds>(now.time_since_epoch()).count()/400)%2;
    if (dirty || last!=blink || force) {
        pixels=crt().render(screen,blink);
        present();
        dirty=false;
        last=blink;
    }
    return true;
}

static void write(const char *s) {
    while (*s) screen.put(*s++);
    dirty=true;
}

struct Console {
    bool portable_kbhit() { return !keys.empty(); }
    int portable_getch() {
        char c=keys.front();
        keys.pop_front();
        return c;
    }
    char *portable_gets_s(char *buf,size_t capacity) {
        Screen saved=screen;
        size_t n=0;
        while (update()) {
            if (!portable_kbhit()) {
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
                continue;
            }
            char c=char(portable_getch());
            if (c==27 || c==3) break;
            if (c==13) {
                write("\n");
                buf[n]=0;
                return buf;
            }
            if ((c==8 || c==127) && n) --n;
            if (c>=32 && c<127 && n+1<capacity) buf[n++]=c;
            screen=saved;
            buf[n]=0;
            write(buf);
        }
        write("\n");
        return nullptr;
    }
};
}
