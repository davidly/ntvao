// Datanetics Rev B, with the Apple-1 switches in spare key positions.
// Layout reference: https://www.willegal.net/appleii/apple1-datanetics.htm
#pragma once
#include "crt.hxx"
#include <string_view>

namespace sanyo {
class Keyboard {
public:
    static constexpr int height=432;
    enum { Miss=-1, Shift=128, Ctrl, Repeat, Reset, Clear };
    bool visible=true;
    bool dirty=true;

private:
    struct Key {
        int x,y,width,code,shifted;
        const char *label;
    };
    std::vector<Key> keys;
    std::vector<uint32_t> frame;
    bool shift=false,ctrl=false;
    int down=Miss,last=Miss;
    uint32_t repeatAt=0;

    // Column positions in quarter keys, with a 64 pixel pitch.
    void add(int col,int row,int code,const char *label=nullptr,int shifted=0,int span=1) {
        keys.push_back({70+16*col,88+64*row,span*64,code,shifted,label});
    }
    void letters(int col,int row,const char *s) {
        for (;*s;++s,col+=4) add(col,row,*s);
    }

    void box(int x,int y,int w,int h,uint32_t color,int radius=0) {
        for (int i=0;i<h;++i) {
            int d=std::max(0,radius-std::min(i,h-1-i));
            int inset=radius-int(std::sqrt(radius*radius-d*d));
            std::fill_n(frame.data()+(y+i)*CRT::width+x+inset,w-2*inset,color);
        }
    }
    void text(int x,int y,std::string_view s,int scale,uint32_t color) {
        // Condense long legends to fit a single cap.
        int pitch=s.size()>4 ? 9 : 6*scale;
        x-=(int(s.size())*pitch-scale)/2;
        for (char c:s) {
            for (int i=0;i<5;++i)
                for (int j=0;j<7;++j)
                    if (glyph[c-32][i]&(1<<j))
                        box(x+i*pitch/6,y+j*scale,scale,scale,color);
            x+=pitch;
        }
    }
    void board() {
        frame.assign(CRT::width*height,0x141414);
        // Steel mounting rails, solder mask, traces and encoder.
        for (int x:{12,1010}) {
            box(x,88,78,314,0x422e24,4);
            box(x,88,78,3,0x947358);
            for (int y=122;y<395;y+=64) box(x==12 ? x : x+41,y,37,16,0x141414,3);
        }
        box(62,16,976,406,0x46301e,5);
        box(62,12,976,404,0x907135,5);
        box(65,15,970,396,0x79612d,4);
        for (int i=0;i<14;++i) {
            int x=108+12*i,y=23+4*i;
            box(x,y,465,2,0xbd9852);
            box(x,y,2,87-y,0xbd9852);
            box(x-2,80,6,5,0xd5bb84,2);
        }
        for (int x:{81,1019})
            for (int y:{31,395}) {
                box(x-7,y-7,14,14,0xb89e67,6);
                box(x-5,y-5,10,10,0x302519,4);
            }
        for (int x=824;x<=982;x+=12) {
            box(x,12,8,24,0xd8ac56);
            box(x+3,36,2,58,0xab8b46);
        }
        for (int x:{343,597,704,826,923}) {
            int w=x==343 ? 196 : 70, y=x==343 ? 36 : 51;
            for (int pin=5;pin<w-2;pin+=10) box(x+pin,y-5,4,86-y,0xd3bb8b);
            box(x,y,w,81-y,0x1e1817,3);
            box(x+2,y+2,w-4,81-y-6,0x352a23,2);
            box(x+5,y+5,5,5,0x151312,2);
        }
        text(441,51,"MM5740",2,0xb9a277);
        text(134,369,"DATANETICS",2,0xe1be7c);
        text(944,369,"REV B",2,0xe1be7c);
    }
    void cap(const Key& k,bool pressed) {
        int x=k.x,y=k.y,w=k.width;
        box(x+1,y+6,w,61,0x332517,6);
        box(x+2,y+3,w-3,59,0x503727,5);
        y+=pressed ? 7 : 1;
        box(x+3,y,w-6,53,pressed ? 0xa25d1a : 0x785538,6);
        box(x+4,y,w-11,48,pressed ? 0xffd880 : 0xd1ad81,6);
        box(x+5,y+2,w-12,46,pressed ? 0xd48826 : 0x9c7854,6);
        box(x+7,y+4,w-16,42,pressed ? 0xbf701b : 0x815e41,6);
        int cx=x+w/2-1;
        uint32_t ink=pressed ? 0xffffff : 0xfff5d9;
        if (k.label) {
            std::string_view label=k.label;
            auto split=label.find(' ');
            if (split==label.npos) text(cx,y+17,label,2,ink);
            else {
                text(cx,y+8,label.substr(0,split),2,ink);
                text(cx,y+26,label.substr(split+1),2,ink);
            }
        } else {
            char c=char(k.code);
            text(cx,y+(k.shifted ? 26 : 14),{&c,1},3,ink);
            if (k.shifted) {
                c=char(k.shifted);
                text(cx,y+6,{&c,1},2,ink);
            }
        }
    }

public:
    Keyboard() {
        const char numbers[]="1234567890:-";
        const char shifted[]="!\"#$%&'()\0*=";
        for (int i=0;i<12;++i) add(2+4*i,0,numbers[i],nullptr,shifted[i]);
        add(50,0,Reset,"RESET");
        add(0,1,27,"ESC");
        letters(4,1,"QWERTYUIO");
        add(40,1,'P',nullptr,'@');
        add(44,1,10,"LINE FEED");
        add(48,1,13,"RETURN");
        add(52,1,Clear,"CLEAR SCREEN");
        add(1,2,Ctrl,"CTRL");
        letters(5,2,"ASDFGHJKL");
        add(41,2,';',nullptr,'+');
        add(45,2,127,"RUB OUT");
        add(49,2,Repeat,"REPT");
        add(53,2,'_');
        add(3,3,Shift,"SHIFT");
        letters(7,3,"ZXCVB");
        add(27,3,'N',nullptr,'^');
        add(31,3,'M');
        add(35,3,',',nullptr,'<');
        add(39,3,'.',nullptr,'>');
        add(43,3,'/',nullptr,'?');
        add(47,3,Shift,"SHIFT");
        add(7,4,'[');
        add(11,4,' ',"",0,8);
        add(43,4,']');
    }

    int viewHeight() const { return CRT::height+(visible ? height : 0); }
    void release() {
        if (down!=Miss) dirty=true;
        down=Miss;
    }
    void cancel() {
        release();
        shift=ctrl=false;
        dirty=true;
    }
    void toggle() { visible=!visible; cancel(); }

    int repeat(uint32_t now) {
        if (down!=Repeat || last<32 || int32_t(now-repeatAt)<0) return Miss;
        repeatAt=now+80;
        return last;
    }

    int press(int x,int y,uint32_t now) {
        if (!visible) return Miss;
        y-=CRT::height;
        for (const Key& k:keys) {
            if (x<k.x || x>=k.x+k.width || y<k.y || y>=k.y+64) continue;
            dirty=true;
            if (k.code==Shift) { shift=!shift; return Miss; }
            if (k.code==Ctrl) { ctrl=!ctrl; return Miss; }
            down=k.code;
            int c=shift && k.shifted ? k.shifted : k.code;
            if (ctrl && c>='@' && c<='_') c&=31;
            shift=ctrl=false;
            if (c==Repeat) {
                repeatAt=now+400;
                return last;
            }
            if (c==Reset || c==Clear) last=Miss;
            else last=c;
            return c;
        }
        return Miss;
    }
    const uint32_t *render() {
        board();
        for (const Key& k:keys)
            cap(k,down==k.code || (shift && k.code==Shift) || (ctrl && k.code==Ctrl));
        dirty=false;
        return frame.data();
    }
};
}
