// SPDX-License-Identifier: Apache-2.0
// Bitmap alphabet adapted from Luis Llamas' ESP32-EnterpriseD.
#include "Game.h"
#include <algorithm>
#include <math.h>
#include <new>
#include <cstdio>
#include <cstring>

namespace arcade {
constexpr uint16_t rgb(int r,int g,int b) {
    return uint16_t((r>>3)<<11 | (g>>2)<<5 | (b>>3));
}
constexpr uint16_t white=0xffff,cyan=rgb(68,238,255),pink=rgb(255,66,136),
                   gold=rgb(255,201,60),green=rgb(91,250,151),night=rgb(6,9,24);
int Game::randomInt(int limit) {
    seed^=seed<<13; seed^=seed>>17; seed^=seed<<5;
    return int(seed%unsigned(limit));
}
bool Game::begin(int w,int h) {
    if (w<160 || w>480 || h<90 || h>270) return false;
    pixels.reset(new(std::nothrow) uint16_t[240*135]);
    if (!pixels) return false;
    w_=w; h_=h; A=B=false; tx=ty=0;
    restart(true);
    render();
    return true;
}
void Game::restart(bool automatic) {
    bot=automatic; pause=over=won=tapA=tapB=false;
    carry=0; seed=589; score=tick=wait=0;
    reset();
}
void Game::finish(bool victory) {
    over=true; won=victory; wait=0;
}
void Game::update(uint32_t dt,bool a,bool b,float x,float y) {
    const bool chord=a && b && !(A && B);
    const bool downA=a && !A,downB=b && !B;
    A=a; B=b;
    tx=std::max(-1.f,std::min(1.f,x));
    ty=std::max(-1.f,std::min(1.f,y));
    if (bot && (downA || downB)) restart(false);
    else if (over && (downA || downB)) restart(downB);
    else if (chord && !over) {
        pause=!pause;
        tapA=tapB=false;
    } else if (!pause) {
        tapA|=downA; tapB|=downB;
    }
    if (!pause) {
        carry+=std::min(dt,uint32_t(200));
        while (carry>=20) {
            carry-=20;
            if (over) {
                if (bot && ++wait>=45) restart(true);
            } else {
                ++tick;
                step();
            }
            tapA=tapB=false;
        }
    }
    render();
}
void Game::dot(int x,int y,uint16_t c) {
    if (unsigned(x)<240 && unsigned(y)<135) pixels[y*240+x]=c;
}
void Game::box(int x,int y,int w,int h,uint16_t c) {
    int l=std::max(x,0),r=std::min(240,x+w);
    if (r<=l) return;
    for (int j=std::max(y,0);j<std::min(y+h,135);j++)
        std::fill(pixels.get()+j*240+l,pixels.get()+j*240+r,c);
}
void Game::line(int x,int y,int u,int v,uint16_t c) {
    int n=std::max(1,std::max(abs(u-x),abs(v-y)));
    for (int i=0;i<=n;i++) dot(x+(u-x)*i/n,y+(v-y)*i/n,c);
}
void Game::disc(int x,int y,int r,uint16_t c,bool fill) {
    for (int j=-r;j<=r;j++) for (int i=-r;i<=r;i++) {
        int d=i*i+j*j;
        if (d<=r*r && (fill || d>=(r-1)*(r-1))) dot(x+i,y+j,c);
    }
}
void Game::text(int x,int y,const char* s,uint16_t c,int size) {
    static const char keys[]="0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ-";
    static const uint16_t glyphs[]={
        075557,026227,071747,071717,055711,074717,074757,071111,075757,075717,
        027575,065656,074447,065556,074647,074644,074557,055755,072227,011157,
        055655,044447,057755,057775,075557,075744,075573,075765,074717,072222,
        055557,055552,055775,055255,055222,071247,000700
    };
    for (;*s;s++,x+=4*size) {
        const char* p=strchr(keys,*s);
        if (!p) continue;
        for (int j=0;j<5;j++) for (int i=0;i<3;i++)
            if (glyphs[p-keys] & (1<<(14-3*j-i))) box(x+i*size,y+j*size,size,size,c);
    }
}
void Game::number(int x,int y,int v,uint16_t c,int size) {
    char buf[16];
    std::snprintf(buf,sizeof(buf),"%d",v);
    text(x,y,buf,c,size);
}
void Game::stars(int scroll) {
    for (int i=1;i<=95;i++) {
        int x=(i*173+i*i*41+scroll*(1+i%3))%240;
        dot(x,13+(i*61+i*i*9)%121,i%4?rgb(39,46,87):rgb(119,139,189));
    }
}
void Game::render() {
    box(0,0,240,135,night);
    draw();
    box(0,0,240,11,rgb(9,14,31));
    box(0,10,240,1,rgb(46,62,90));
    text(5,2,"PONG",green);
    text(98,2,bot?"DEMO  A PLAY":"PLAYER",bot?gold:white);
    text(180,2,"SCORE",white);
    number(206,2,score,green);
    if (pause || over) {
        box(56,51,128,42,green);
        box(57,52,126,40,night);
        const char* title=pause?"PAUSED":won?"YOU WIN":"GAME OVER";
        text(121-int(strlen(title))*4,60,title,white,2);
        const char* hint=pause?"A AND B TO RESUME":bot?"A TO PLAY":"A RETRY   B DEMO";
        text(120-int(strlen(hint))*2,78,hint,green);
    }
}
void Game::composeRows(int y,int count,uint16_t* out,bool swap) const {
    if (!out || y<0 || y>=h_ || count<1 || count>h_-y) return;
    for (int j=y;j<y+count;j++) {
        const auto* row=pixels.get()+(j*135/h_)*240;
        for (int i=0;i<w_;i++) {
            uint16_t c=row[i*240/w_];
            *out++=swap?uint16_t((c<<8)|(c>>8)):c;
        }
    }
}

void Game::serve(int direction) {
    px=120; py=71; vx=direction*2.35f;
    vy=(randomInt(2)?1:-1)*(.73f+.08f*randomInt(10));
    returns=0; wait=24;
}
void Game::reset() {
    left=right=72; cpu=0; serve(-1);
}
void Game::step() {
    auto follow=[](float pos,float target,float speed) {
        return std::max(28.f,std::min(117.f,pos+std::max(-speed,std::min(speed,target-pos))));
    };
    float target=bot?(vx<0?py+9*sinf(tick*.076f):72):left+4*(int(B)-int(A))+4*ty;
    left=follow(left,target,bot?2.45f:4.f);
    right=follow(right,vx>0?py+14*sinf(tick*.043f):72,1.58f);
    if (wait>0) { --wait; return; }
    px+=vx; py+=vy;
    if (py<17 || py>128) { py=py<17?17:128; vy=-vy; }
    bool west=vx<0;
    float offset=py-(west?left:right);
    if ((west?px<=15 && px>=10:px>=224 && px<=229) && fabsf(offset)<=15) {
        vx=(west?1:-1)*std::min(5.4f,fabsf(vx)+.24f);
        vy=offset*.22f+vy*.23f;
        ++returns;
    }
    if (px<1 || px>238) {
        if (px<1) ++cpu; else ++score;
        if (score>=5 || cpu>=5) finish(score>=5);
        else serve(px<1?1:-1);
    }
}
void Game::draw() {
    box(0,11,240,124,rgb(1,18,14));
    for (int x=0;x<240;x+=12) line(x,14,x,131,rgb(5,40,28));
    for (int y=14;y<132;y+=12) line(0,y,239,y,rgb(5,40,28));
    for (int y:{13,132}) line(3,y,236,y,rgb(53,184,111));
    for (int y=17;y<132;y+=9) box(119,y,2,5,rgb(32,116,76));
    number(92,20,score,green,3); number(139,20,cpu,green,3);
    text(18,19,"P1",green); text(207,19,"CPU",green);
    text(94,121,"FIRST TO FIVE",green);
    for (int i=0;i<2;i++) {
        int x=i?228:11,y=int(i?right:left);
        box(x-4,y-15,9,31,rgb(6,76,45));
        box(x-2,y-13,5,27,green);
        box(x-1,y-12,3,25,white);
    }
    for (int i=7;i>0;i--) {
        int l=170-i*21;
        disc(int(px-i*vx),int(py-i*vy),2,rgb(l/4,l,l/2));
    }
    disc(int(px),int(py),4,green); disc(int(px),int(py),2,white);
    for (int j=12;j<135;j+=2) for (int x=0;x<240;x++) {
        auto& p=pixels[j*240+x];
        p=uint16_t((p>>1)&0x7bef);
    }
}
}
