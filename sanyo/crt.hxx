// Sanyo VM-4092. Monochrome rasterizer adapted from ntvcm/kaypro/crt.hxx.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

struct Screen {
    std::array<char,40*24> cells;
    int cursor=0;
    Screen() { cells.fill(' '); }
    void put(char c) {
        if (c=='\n' || c=='\r') cursor+=40-cursor%40;
        else if (c>=32 && c<127) cells[cursor++]=c;
        if (cursor==960) {
            std::move(cells.begin()+40,cells.end(),cells.begin());
            std::fill(cells.end()-40,cells.end(),' ');
            cursor-=40;
        }
    }
};

// Five columns per character, low bit at the top. Apple-1 uppercase repertoire.
static const uint8_t glyph[64][5]={
    {0,0,0,0,0},{0,0,95,0,0},{0,7,0,7,0},{20,127,20,127,20},
    {36,42,127,42,18},{35,19,8,100,98},{54,73,85,34,80},{0,0,7,0,0},
    {0,28,34,65,0},{0,65,34,28,0},{20,8,62,8,20},{8,8,62,8,8},
    {0,80,48,0,0},{8,8,8,8,8},{0,96,96,0,0},{32,16,8,4,2},
    {62,81,73,69,62},{0,66,127,64,0},{66,97,81,73,70},{33,65,69,75,49},
    {24,20,18,127,16},{39,69,69,69,57},{60,74,73,73,48},{1,113,9,5,3},
    {54,73,73,73,54},{6,73,73,41,30},{0,54,54,0,0},{0,86,54,0,0},
    {8,20,34,65,0},{20,20,20,20,20},{0,65,34,20,8},{2,1,81,9,6},
    {62,65,93,85,30},{126,9,9,9,126},{127,73,73,73,54},{62,65,65,65,34},
    {127,65,65,34,28},{127,73,73,73,65},{127,9,9,9,1},{62,65,73,73,122},
    {127,8,8,8,127},{0,65,127,65,0},{32,64,65,63,1},{127,8,20,34,65},
    {127,64,64,64,64},{127,2,12,2,127},{127,4,8,16,127},{62,65,65,65,62},
    {127,9,9,9,6},{62,65,81,33,94},{127,9,25,41,70},{70,73,73,73,49},
    {1,1,127,1,1},{63,64,64,64,63},{31,32,64,32,31},{63,64,56,64,63},
    {99,20,8,20,99},{7,8,112,8,7},{97,81,73,69,67},{0,127,65,65,0},
    {2,4,8,16,32},{0,65,65,127,0},{4,2,1,2,4},{64,64,64,64,64}
};

class CRT {
public:
    static constexpr int width=1100, height=1100;
    int knobs[4]={}; // horizontal, vertical, brightness, contrast
private:
    static constexpr int pad=16, w=280+2*pad, h=192+2*pad;
    std::vector<float> dots, halo, scratch;
    struct Sample {
        int offset;
        float dx,dy,beam;
        uint32_t glass;
    };
    std::vector<Sample> map;
    std::vector<uint32_t> frame;

    static uint32_t rgb(float r,float g,float b) {
        auto channel=[](float v){return uint32_t(std::clamp(v,0.f,255.f));};
        return (channel(r)<<16)|(channel(g)<<8)|channel(b);
    }

    static float box(float x,float y,float a,float b,float radius) {
        x=std::abs(x)-a+radius;
        y=std::abs(y)-b+radius;
        return std::hypot(std::max(x,0.f),std::max(y,0.f))+std::min(std::max(x,y),0.f)-radius;
    }

    // Molded surround, brushed metal controls and illuminated rocker.
    static uint32_t cabinet(float x,float y,float grain) {
        float edge=-box(x-550,y-550,550,550,29);
        if (edge<0) return 0x141414;
        if (edge<19) {
            float c=210+grain*7-4*std::abs(edge-6)-(edge>14?55:0);
            return rgb(c+22,c+14,c-14);
        }
        float c=49+grain*3-y*.008f-std::max(0.f,32-edge)*2;
        float plate=box(x-550,y-942,480,82,16);
        if (plate<5) {
            if (plate>0) return 0x191716;
            if (plate>-5) return 0xe4deca;
            c+=4;
            for (int k=0;k<4;k++) {
                float dx=x-178-k*136,dy=y-964;
                float r=std::hypot(dx,dy), t=std::atan2(dy,dx);
                if (r<29) {
                    float l=212+24*std::cos(t*6+.8f)+grain*6+11*std::sin(r*4);
                    if (r>26) l=190-53*std::sin(t);
                    return rgb(l+18,l+10,l-15);
                }
                if (r<36) c=65+18*std::cos(44*t)-30*std::sin(t);
                else if (r<42) c=21-11*std::sin(t);
                else if (r<45) c=40+19*std::sin(t);
                else if (std::hypot(dx-5,dy-7)<47) c*=.48f;
            }
            float rocker=box(x-890,y-962,64,21,4);
            if (rocker<0) {
                if (std::hypot(x-850,y-962)<5) return 0xff5924;
                c=rocker>-4?9:x<850?15:28+(x-850)*.26f-(y-962)*.6f;
                if (y==946) c=98;
            }
        }
        float badge=box(x-245,y-53,128,23,10);
        if (badge<3) c=badge>0?68:badge>-4?17:34+grain;
        return rgb(c+3,c+1,c);
    }

    static Sample optics(int x,int y) {
        float u=(x-550.f)/445,v=(y-465.f)/340;
        float r2=u*u+v*v;
        uint32_t noise=uint32_t(x+y*width)*2654435761u;
        noise^=noise>>15;
        float grain=((noise*2246822519u>>24)-127.f)/128;
        float d=box(std::abs(x-550)+14*v*v,std::abs(y-465)+22*u*u,445,340,68);
        if (d>=0) {
            float outer=box(x-550.f,y-465.f,485,380,17);
            if (outer>=0) return {-1,0,0,0,cabinet(float(x),float(y),grain)};
            float n=std::clamp((std::abs(y-465)-std::abs(x-550)+65)*.03f,-1.f,1.f);
            float shade=(d<7?12:41+std::max(n,0.f)*v*25+std::min(n,0.f)*u*9)
                        +grain*3+std::min(12.f,-outer)*.6f;
            return {-1,0,0,0,rgb(shade+3,shade,shade)};
        }
        float sheen=std::exp(-5*(v+.8f)*(v+.8f)-2*(u+.46f)*(u+.46f));
        float l=7+(21-9*r2+sheen*16)*std::min(1.f,-d/28)+grain;
        uint32_t base=rgb(l*.96f,l,l*1.02f);
        float sx=pad+139.5f+u*(151+7*r2);
        float sy=pad+95.5f+v*(104+5*r2);
        if (sx<5 || sy<5 || sx>=w-6 || sy>=h-6) return {-1,0,0,0,base};
        float beam=(.83f+.17f*std::cos(6.2831853f*sy))*(1-.085f*r2);
        return {int(sy)*w+int(sx),sx-int(sx),sy-int(sy),beam,base};
    }

    void label(int x,int y,const char *s,int scale=2) {
        for (;*s;++s,x+=6*scale)
            for (int i=0;i<5*scale;i++)
                for (int j=0;j<7*scale;j++)
                    if (glyph[*s-32][i/scale]&(1<<(j/scale)))
                        frame[(y+j)*width+x+i]=0xeee7d6;
    }

    // Diffusion through the faceplate, in dot coordinates.
    void blur(const std::vector<float>& src, int radius) {
        for (int i=radius; i<w*h-radius; ++i) {
            float sum=0;
            for (int j=-radius; j<=radius; ++j) sum+=src[i+j];
            scratch[i]=sum/(2*radius+1);
        }
        for (int i=radius*w; i<w*(h-radius); ++i) {
            float sum=0;
            for (int j=-radius; j<=radius; ++j) sum+=scratch[i+j*w];
            halo[i]=sum/(2*radius+1);
        }
    }

    static float sample(const float *p, float x, float y) {
        return (p[0]*(1-x)+p[1]*x)*(1-y)+(p[w]*(1-x)+p[w+1]*x)*y;
    }

public:
    CRT():dots(w*h),halo(w*h),scratch(w*h),map(width*height),frame(width*height) {
        for (int y=0;y<height;++y)
            for (int x=0;x<width;++x)
                map[y*width+x]=optics(x,y);
    }

    const uint32_t *render(const Screen& screen,bool blink) {
        for (int i=0;i<960;++i) {
            char c=(blink && i==screen.cursor)?'@':screen.cells[i];
            if (c>='a' && c<='z') c=char(c-'a'+'A');
            for (int y=0;y<7;++y)
                for (int x=0;x<5;++x)
                    dots[(pad+i/40*8+y)*w+pad+i%40*7+x+1]=float((glyph[(c-32)&63][x]>>y)&1);
        }
        blur(dots,1);
        blur(halo,2);
        for (size_t i=0;i<map.size();++i) {
            const Sample& p=map[i];
            uint32_t bg=p.glass;
            frame[i]=bg;
            if (p.offset<0) continue;
            int pos=p.offset-knobs[0]-w*knobs[1];
            float glow=sample(&halo[pos],p.dx,p.dy);
            float spot=sample(&dots[pos],p.dx,p.dy);
            float l=((.55f*spot+.45f*std::sqrt(spot))*p.beam*253+glow*100)*(1+.1f*knobs[3])+3*knobs[2];
            frame[i]=rgb((bg>>16)+l*.96f,((bg>>8)&255)+l,(bg&255)+l*1.02f);
        }
        label(203,39,"SANYO",4);
        for (int y=-15;y<=15;++y)
            for (int x=-15;x<=15;++x)
                if (x*x+y*y<=225 && std::abs(y+10-std::abs(x))>1 && std::abs(y-std::abs(x))>1)
                    frame[(53+y)*width+165+x]=0xd7c9b5;
        label(143,885,"H-HOLD"); label(279,885,"V-HOLD");
        label(415,885,"BRIGHT"); label(539,885,"CONTRAST");
        label(859,885,"POWER"); label(780,955,"ON"); label(967,955,"OFF");
        label(925,997,"VM 4092");
        for (int k=0;k<4;++k) {
            float angle=knobs[k]*.43f;
            for (int r=15;r<28;++r)
                for (int j=-1;j<=1;++j)
                    frame[(964-int(r*std::cos(angle)))*width+178+136*k+int(r*std::sin(angle))+j]=0x524d46;
        }
        return frame.data();
    }
};
