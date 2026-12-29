// Solstice — offline, asset-free HDR particle renderer. One RGB24 stream on stdout.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <vector>
#include <omp.h>

using namespace std;
constexpr int W = 1920, H = 1080;
constexpr float pi = 3.14159265f, tau = 2*pi, apex = 6.38f, crown = 6.69f;
float sat(float a) { return clamp(a, 0.f, 1.f); }
float sq(float a) { return a*a; }
float smooth(float a, float b, float x) {
    x = sat((x-a)/(b-a));
    return x*x*(3-2*x);
}
float bell(float x) { return expf(-x*x); }
float fract(float x) { return x-floorf(x); }
float wave(float a) { return .5f + .5f*sinf(a); }
struct V {
    float x=0, y=0, z=0;
    V operator+(V b) const { return {x+b.x,y+b.y,z+b.z}; }
    V operator-(V b) const { return {x-b.x,y-b.y,z-b.z}; }
    V operator*(float s) const { return {x*s,y*s,z*s}; }
    V operator*(V b) const { return {x*b.x,y*b.y,z*b.z}; }
    void operator+=(V b) { *this = *this + b; }
};
template<class T> T mix(T a, T b, float x) { return a+(b-a)*x; }
constexpr V gold{1,.386f,.041f}, honey{1,.628f,.176f}, pearl{1,.886f,.64f};
constexpr V ice{.32f,.71f,1}, mint{.082f,1,.67f}, rose{1,.006f,.028f};
V polar(float a, float y, float r) { return {sinf(a)*r,y,cosf(a)*r}; }
V turn(V p, float s, float c) { return {p.x*c+p.z*s,p.y,p.z*c-p.x*s}; }
struct RNG {
    mt19937 mt;
    explicit RNG(int seed):mt(seed){}
    float u() { return (mt()>>8)*(1.f/16777216); }
    float n() { return u()*2-1; }
    float normal() { return n()+n()+n(); }
};
float random01(unsigned i) {
    i ^= i>>16; i *= 0x7feb352dU; i ^= i>>15; i *= 0x846ca68bU; i ^= i>>16;
    return (i>>8)*(1.f/16777216);
}
float noise(float x) {
    int k = int(floorf(x));
    return mix(random01(k),random01(k+1),smooth(0,1,x-k));
}

struct Image {
    int w,h;
    vector<V> v;
    Image(int w,int h):w(w),h(h),v(w*h) {}
    V &at(int x,int y) { return v[y*w+x]; }
    V sample(float x,float y) const {
        x=clamp(x,0.f,w-1.001f); y=clamp(y,0.f,h-1.001f);
        int i=int(x), j=int(y);
        const V *p=&v[j*w+i];
        return mix(mix(p[0],p[1],x-i),mix(p[w],p[w+1],x-i),y-j);
    }
    // Radius is the support, not the sigma. All contributions are in linear light.
    void dot(float x,float y,float r,V col) {
        int left=max(0,int(x-r)+1), right=min(w-1,int(x+r));
        int bot=max(0,int(y-r)+1), top=min(h-1,int(y+r));
        float k=1/(r*r);
        for(int j=bot;j<=top;j++) {
            float d=1-sq(y-j)*k;
            for(int i=left;i<=right;i++) {
                float a=max(0.f,d-sq(x-i)*k);
                at(i,j)+=col*(a*a*a);
            }
        }
    }
    void bokeh(float x,float y,float r,V col) {
        for(int j=max(0,int(y-r));j<=min(h-1,int(y+r));j++)
            for(int i=max(0,int(x-r));i<=min(w-1,int(x+r));i++) {
                float d=(sq(i-x)+sq(j-y))/sq(r);
                float a=smooth(1,.46f,d)*(.66f+.65f*d);
                at(i,j)+=col*a;
            }
    }
    void streak(float x,float y,float rx,float ry,V col) {
        for(int j=max(0,int(y-ry));j<=min(h-1,int(y+ry));j++) {
            float dy=1-sq((j-y)/ry);
            for(int i=max(0,int(x-rx));i<=min(w-1,int(x+rx));i++) {
                float a=max(0.f,dy-sq((i-x)/rx));
                at(i,j)+=col*(a*a*a);
            }
        }
    }
    void glint(float x,float y,float r,V col,float angle) {
        float s=sinf(angle), c=cosf(angle);
        int len=int(r);
        for(int k=-len;k<=len;k++) {
            float u=abs(k)/r;
            V a=col*(sq(1-u)/(1+u*16));
            float w=1.35f+r*.016f*(1-u);
            dot(x+k*s,y+k*c,w,a);
            dot(x-k*c*.76f,y+k*s*.76f,w,a*.72f);
        }
        dot(x,y,r*.37f,col*.085f);
    }
};

// An angular panorama, generated once. Each layer has its own ridge and fir line.
struct WinterSky {
    static constexpr int res=1500, width=res*2, base=1260;
    Image sky{width,base+300};
    WinterSky() {
        RNG rng(7123);
        constexpr int layers=5;
        vector<array<float,layers>> ridge(width), treetops(width);
        for(int l=0;l<layers;l++) {
            for(int i=0;i<width;i++) {
                float a=float(i)/res+l*32.71f;
                float s=0, amp=1;
                for(float f=6;f<1100;f*=2.04f) {
                    s+=amp*(noise(a*f)-.45f);
                    amp*=.56f;
                }
                ridge[i][l]=.061f-l*.039f+s*(.108f-.018f*l);
            }
            for(int i=0;i<width;i++) {
                float size=(l<2 ? 2.f : (l-1)*14.f)*(.16f+sq(rng.u()));
                float r=size*(.12f+.12f*rng.u());
                for(int k=-int(r);k<=int(r);k++) if(i+k>=0 && i+k<width)
                    treetops[i+k][l]=max(treetops[i+k][l],
                        size*(1-abs(k)/r)*(.68f+.32f*rng.u())/res);
            }
        }
        #pragma omp parallel for
        for(int i=0;i<width;i++) {
            float a=float(i)/res-1;
            float threads=.22f+.47f*noise(i*.019f)+.18f*noise(i*.082f)+.13f*noise(i*.2f);
            for(int j=0;j<sky.h;j++) {
                float b=float(base-j)/res;
                float u=a+b*.39f;
                float aur=.24f+.098f*sinf(u*6.2f-.9f)+.028f*sinf(u*18)+.018f*noise(u*56);
                float band=bell((b-aur-.027f)/.061f)*.37f+bell((b-aur-.125f)/.15f);
                float glow=bell((b+.015f)/.21f);
                V col=V{.00031f,.00074f,.005f}+V{.0011f,.004f,.017f}*bell(b/.47f)
                    +V{.003f,.027f,.076f}*glow;
                col+=V{.0001f,.029f,.027f}*(band*threads*(.6f+.36f*sinf(14*u)));
                col+=V{.008f,.004f,.02f}*(glow*noise(a*9+10));
                for(int l=0;l<layers;l++) {
                    float height=ridge[i][l]+treetops[i][l];
                    if(b>height+.002f) continue;
                    float fog=sat((height-b)*13);
                    float dist=sq(1-l*.22f);
                    V c=V{.00041f,.0013f,.005f}+V{.004f,.023f,.054f}*(dist*(.53f+fog*.61f));
                    c+=V{.002f,.008f,.022f}*(fog*.35f);
                    col=mix(col,c,smooth(.002f,-.002f,b-height));
                }
                sky.at(i,j)=col;
            }
        }
        for(int i=0;i<3350;i++) {
            float x=rng.u()*width, y=rng.u()*base;
            float power=powf(rng.u(),8)*.88f+.014f;
            V c=mix(ice,pearl,rng.u())*(power*smooth(.01f,.19f,(base-y)/res));
            sky.dot(x,y,1.35f+power*1.44f,c);
            if(power>.46f) sky.dot(x,y,9,c*.022f);
        }
        // Distant windows, softly out of focus, tucked into the shore.
        for(int k=0;k<57;k++) {
            float center=rng.u()*width;
            float power=.034f+sq(rng.u())*.31f;
            for(int i=0;i<13;i++) {
                int x=clamp(int(center+27*rng.normal()),0,width-1);
                float y=base+res*(.078f-.36f*(ridge[x][3]+.06f)+rng.normal()*.0045f);
                float size=1.46f+3.1f*rng.u();
                V c=(rng.u()<.9f ? mix(gold,pearl,.65f*rng.u()) : ice)*(power*sq(rng.u()));
                sky.bokeh(x,y,size,c);
                sky.dot(x,y,size*4.1f,c*.064f);
            }
        }
    }
    V get(float angle,float altitude) const {
        return sky.sample(res*(angle+1),base-res*altitude);
    }
};

struct Point {
    V pos, color;
    float size, phase, seed, radius, birth;
    enum Kind { NEEDLE, FAIRY, RED, AMBER } kind;
};
float growth(float u) { return .72f+4.28f*(u*1.48f-.48f*u*u); }
float spread(float u) { return 2.53f*powf(sat(1-u),.86f); }
float height(float y) { return sat((y-.34f)/(apex-.34f)); }

vector<Point> makeTree() {
    vector<Point> tree;
    RNG rng(884);
    auto add=[&](V pos,V color,float size,Point::Kind kind) {
        float u=height(pos.y);
        float r=hypotf(pos.x,pos.z);
        float birth=growth(u)+rng.n()*.29f+(kind==Point::NEEDLE ? .04f : .3f);
        tree.push_back({pos,color,size,rng.u()*tau,rng.u(),r,birth,kind});
    };
    // A whorl of curved main boughs, each bearing two fans of smaller sprays.
    for(int level=0;level<14;level++) {
        float h=level/14.f, off=rng.u()*tau;
        int count=17-int(h*8);
        for(int i=0;i<count;i++) {
            float a=off+(i+rng.n()*.2f)*tau/count;
            float scale=powf(1-h,.61f);
            float r=spread(h)*(1+.069f*rng.n());
            float y=.47f+5.85f*h+rng.n()*.125f*scale;
            float curl=.17f*rng.n();
            auto branch=[&](float q) {
                float dy=1.02f*(1-powf(q,1.9f))+.10f*powf(q,10);
                return polar(a+curl*q,y+dy*scale,r*q);
            };
            for(int sign:{-1,1}) for(int k=0;k<25;k++) {
                float q=.14f+.85f*(k+rng.u())/25;
                V base=branch(q);
                float ang=a+curl*q+sign*(.64f+.62f*rng.u());
                float len=(.17f+.46f*rng.u())*(1-.73f*powf(q,4))*scale;
                float tilt=rng.n()*.65f-.22f;
                float power=(.28f+1.4f*sq(rng.u()))*(.24f+.92f*q);
                int n=int(10+18*scale);
                for(int j=0;j<n;j++) {
                    float f=(j+rng.u())/n;
                    V p=base+polar(ang,len*f*(tilt+.45f*f*f),len*f);
                    p+=polar(ang+rng.n()*1.65f,scale*.065f*rng.normal(),scale*rng.u()*.112f);
                    float frost=powf(f,4)*(.34f+.66f*rng.u());
                    float energy=(.018f+.62f*powf(rng.u(),4)+.52f*frost)*power;
                    V green=mix(V{.003f,.57f,.14f},V{.009f,1,.65f},rng.u());
                    V color=mix(green,V{.31f,.97f,.94f},frost)*energy;
                    if(rng.u()<.032f) color=mix(gold,pearl,rng.u())*(energy*2.6f);
                    add(p,color,1.34f+1.58f*rng.u(),Point::NEEDLE);
                }
                if(q>.54f && rng.u()<.195f) {
                    V p=base+polar(ang,len*(tilt+.36f),len);
                    V color=rng.u()<.89f ? mix(gold,pearl,.44f*sq(rng.u())) : ice;
                    add(p,color*(.94f+4.7f*rng.u()),2.28f+3.22f*rng.u(),Point::FAIRY);
                }
            }
            if((i+level)%2==0 && level<13) {
                V p=branch(.93f+.075f*rng.u());
                p.y-=.087f*scale;
                bool red=rng.u()<.58f;
                add(p,red?rose:gold,(7.8f+7.3f*rng.u())*(.54f+.49f*scale),
                    red?Point::RED:Point::AMBER);
            }
        }
    }
    return tree;
}

struct Screen { float x,y,scale; };
struct Camera {
    float eye,D,slope,focal,aspect,yaw;
    explicit Camera(float t) {
        float push=smooth(5,12.5f,t)-smooth(12.5f,18.5f,t)*.83f;
        float intro=1-smooth(0,5.3f,t);
        D=15.2f-2.8f*push-1.6f*intro;
        eye=2.38f-.43f*intro+.65f*sinf(.36f*t-1.f);
        float aim=3.27f-.68f*intro+.13f*push;
        float span=9.06f-.63f*push-.8f*intro;
        slope=(aim-eye)/D;
        aspect=sqrtf(1+sq(slope));
        focal=D*H/span;
        yaw=.017f*(t-10)+.042f*sinf(.32f*t);
    }
    Screen project(V p) const {
        float z=D-p.z, y=p.y-eye;
        float k=focal/max(.1f,z+slope*y);
        return {W*.5f+p.x*aspect*k,H*.5f-(y-slope*z)*k,k*aspect};
    }
};

struct Scene {
    const WinterSky& sky;
    const vector<Point>& tree;
    float t,spin,ss,cc,flash;
    Camera cam;
    Image img{W,H};
    Scene(const WinterSky& env,const vector<Point>& points,float time):
        sky(env),tree(points),t(time),spin(t*.293f+.09f*sinf(.71f*t)),
        ss(sinf(spin)),cc(cosf(spin)),
        flash(bell((t-5.08f)*4.4f)+.84f*bell((t-16.71f)*3.6f)),cam(t){}

    void environment() {
        // Intersect camera rays with the sky or rippled mirror plane.
        array<float,W> angle, horiz;
        for(int x=0;x<W;x++) {
            float u=(x-W*.5f)/cam.focal;
            angle[x]=atanf(u*cam.aspect)+cam.yaw;
            horiz[x]=1/sqrtf(1+u*u);
        }
        float water=-cam.eye/(cam.D+19.f);
        int split=clamp(int(H*.5f-cam.focal*(water-cam.slope)/(1+cam.slope*water)),0,H);
        for(int y=0;y<split;y++) {
            float v=(H*.5f-y)/cam.focal;
            float b=(cam.slope+v)/(1-v*cam.slope);
            float blend=smooth(water,water+.29f,b);
            float mist=bell((water-b)*40);
            for(int x=0;x<W;x++) {
                float alt=mix(b-water-.099f,b*horiz[x],blend);
                img.at(x,y)=sky.get(angle[x],alt)+ice*(.006f*mist);
            }
        }
        for(int y=split;y<H;y++) {
            float v=(H*.5f-y)/cam.focal;
            float b=(cam.slope+v)/(1-v*cam.slope);
            float d=-cam.eye/b, z=cam.D-d;
            float k=d*cam.aspect/((1-v*cam.slope)*cam.focal);
            float mist=bell((z+19)*.15f);
            float drift=sin(t*1.7f+z*13);
            for(int x=0;x<W;x++) {
                float wx=(x-W*.5f)*k;
                float n=noise(x*.091f+y*317.f);
                float ripple=(n-.5f)*.018f+(.004f+.003f*drift)*sinf(y*3.1f+wx*5+t);
                V c=sky.get(angle[x]+ripple*.22f,water-.099f-b+ripple);
                float pool=1/(1+sq(wx)*.28f+z*z*.25f);
                c=c*V{.22f,.27f,.33f}+V{.0005f,.0016f,.006f}+ice*(.006f*mist);
                c+=V{.009f,.054f,.062f}*(pool*(.34f+1.25f*n));
                c+=honey*(.017f*pool*pool*(1+flash)*n);
                img.at(x,y)=c*(.78f+.44f*n);
            }
        }
    }
    void reflect(V p,float size,V col) {
        if(p.y<0) return;
        Screen s=cam.project({p.x,-p.y,p.z});
        if(s.y>H+30) return;
        float ripple=sin(2.6f*t+s.y*.8f+s.x*.033f);
        float width=(5+size*1.5f+p.y*6);
        img.streak(s.x+ripple*width,s.y+2.6f*ripple,width,1.8f+size*.24f,
            col*(.16f/(1+p.y*2)));
    }
    void lake() {
        RNG rng(415);
        for(int i=0;i<34400;i++) {
            float x=rng.n()*12, z=6-rng.u()*15;
            V p=turn({x,0,z},sinf(cam.yaw),cosf(cam.yaw));
            Screen s=cam.project(p);
            float g=1/(1+.082f*(sq(x)+sq(z)));
            float light=powf(rng.u(),6)*(.04f+g*.88f)*(.1f+sq(wave(t*3+rng.u()*tau)));
            V col=(rng.u()<.24f ? gold : ice)*light;
            img.streak(s.x,s.y,1.8f+.016f*s.scale,1.54f,col);
        }
        // Broken, rotating rings of dust skim across the ice.
        for(int i=0;i<16800;i++) {
            int layer=i%4;
            float a=tau*rng.u(), phase=t*(.35f+.075f*layer);
            float power=wave(a*3+layer*19+phase);
            float r=2.32f+.32f*layer+.22f*sinf(2*a+layer*9+phase)+.06f*rng.normal();
            r+=.15f*sinf(3*a+layer*1.7f)+.16f*flash;
            V p=polar(a+phase,.055f+sq(rng.u())*.09f,r);
            Screen s=cam.project(p);
            float amp=(.031f+powf(power,4))*powf(rng.u(),3)*(.9f+flash);
            V col=(layer%2 ? mix(ice,mint,.35f) : mix(gold,pearl,.24f))*amp;
            img.dot(s.x,s.y,1.5f+rng.u()*2,col);
            if(amp>.5f) reflect(p,3,col);
        }
    }
    void ornament(Screen s,float r,V color,float light) {
        for(int j=0;j<r*1.56f;j++)
            img.dot(s.x,s.y-j,1.27f,honey*(light*.36f));
        img.streak(s.x,s.y-r,r*.39f,r*.31f,gold*(light*2.25f));
        // Pearlescent glass: image of a softbox, fresnel rim and a second glint.
        img.dot(s.x,s.y,3.6f*r,color*(.18f*light));
        for(int j=-int(r)-1;j<=int(r)+1;j++) for(int i=-int(r)-1;i<=int(r)+1;i++) {
            int x=int(s.x)+i, y=int(s.y)+j;
            float a=(x-s.x)/r,b=(y-s.y)/r, d=a*a+b*b;
            if(d>1 || x<0 || x>=W || y<0 || y>=H) continue;
            float nz=sqrtf(1-d);
            float soft=sat(.31f-.42f*a-.65f*b+.32f*nz);
            V c=color*(.15f+soft*soft*1.3f+1.62f*sq(1-nz)+.52f*bell((b-.65f)*4));
            c+=pearl*(1.84f*bell((a+.35f)*4.7f)*bell((b+.45f)*5.4f));
            c+=ice*(.42f*bell((a-.71f)*9)*bell((b-.01f)*2.8f));
            img.at(x,y)=mix(img.at(x,y),c*light,sat(light*1.7f)*sat((1-d)*r));
        }
        img.dot(s.x-r*.33f,s.y-r*.5f,2.3f,pearl*(light*3));
    }
    V inflow(V target,const Point &q,float fly,float time,float u) const {
        // Four twisting streams unwind into the individual branch positions.
        float a=fly*(2.6f+1.8f*q.seed);
        float strand=floorf(q.phase*4/tau);
        float angle=strand*pi*.5f+spin+1.34f*time-3.62f*fly+.46f*(q.seed-.5f);
        float y=target.y*(1-.51f*fly)+fly*(.16f+1.65f*q.seed+.46f*sinf(angle*2));
        V source=polar(angle,y,spread(u)+.63f+fly*(2+3.11f*q.seed));
        V p=mix(turn(target,sinf(-a),cosf(a)),source,smooth(0,.83f,fly));
        p.y=max(.03f,p.y);
        return p;
    }
    void branches() {
        for(const auto &q:tree) {
            float age=t-q.birth;
            if(age<-1.46f) continue;
            V p=turn(q.pos,ss,cc);
            float front=sat(.5f+.5f*p.z/(q.radius+.02f));
            float skin=sat(q.radius/(spread(height(p.y))+.17f));
            float facing=(.044f+.956f*smooth(.17f,.88f,front))*(.091f+.909f*skin*skin*skin);
            float phase=q.phase+t*(1.82f+q.seed*3.47f);
            float flicker=wave(phase);
            float twinkle=powf(flicker,14);
            float u=height(p.y);
            float cascade=bell((t-5.14f-1.63f*(1-u))/.19f)
                +bell((t-16.73f-1.49f*(1-u))/.23f);
            float settle=smooth(-1.44f,.04f,age);
            float fly=1-settle;
            V color=q.color;
            float size=q.size;
            if(fly>0) {
                float strand=floorf(q.phase*4/tau);
                p=inflow(p,q,fly,t,u);
                V light=strand==1 ? ice : mix(gold,honey,q.seed);
                color=mix(color,light*(.04f+1.11f*sq(q.seed)),smooth(0,.46f,fly));
                facing=mix(facing,.25f,sat(3*fly))*smooth(0,.34f,settle);
            }
            Screen s=cam.project(p);
            if(s.x<-10 || s.x>=W+10 || s.y>=H+10 || s.y<-10) continue;
            size*=clamp(s.scale/128,.78f,1.46f);
            if(q.kind==Point::NEEDLE) {
                color=color*(facing*(.58f+.51f*flicker+2.45f*twinkle+2.6f*cascade));
                float defocus=max(0.f,.46f-p.z)*.96f;
                float width=sqrtf(size*size+defocus*defocus);
                V radiance=color*(size*size/(width*width));
                if(fly>.002f) {
                    // Integrate a short shutter along the projected velocity.
                    constexpr float dt=.0055f;
                    float prev=1-smooth(-1.44f,.04f,age-dt);
                    Screen a=cam.project(inflow(turn(q.pos,ss,cc),q,prev,t-dt,u));
                    int count=clamp(1+int(hypotf(a.x-s.x,a.y-s.y)/1.45f),1,32);
                    for(int j=0;j<count;j++) {
                        float f=(j+.5f)/count-.5f;
                        img.dot(mix(s.x,a.x,f),mix(s.y,a.y,f),width,radiance*(1.f/count));
                    }
                } else img.dot(s.x,s.y,width,radiance);
                if(twinkle>.71f && q.seed>.989f && facing>.32f)
                    img.glint(s.x,s.y,16,color*twinkle,.12f);
                if(p.y<1.65f && q.seed>.47f) reflect(p,size,color*.37f);
            } else if(q.kind==Point::FAIRY) {
                float light=facing*(.44f+.52f*flicker+1.75f*twinkle+1.8f*cascade);
                color=color*light;
                img.dot(s.x,s.y,size,color);
                img.dot(s.x,s.y,size*3.1f,color*.071f);
                if(twinkle>.17f) img.glint(s.x,s.y,10+23*twinkle,color*(.51f*twinkle),.11f);
                reflect(p,size,color);
            } else if(facing>.06f && fly<.12f) {
                float shine=facing*(.85f+.22f*flicker+cascade)*smooth(.12f,0,fly);
                ornament(s,size*(1-fly*6),color,shine);
                reflect(p,size,color*(shine*2.9f));
                if(twinkle>.64f) img.glint(s.x-size*.33f,s.y-size*.5f,26,
                    pearl*((twinkle-.64f)*5*shine),.12f);
            }
        }
    }

    V helix(float u,float strand,float jitter) const {
        float a=spin-.67f+u*tau*3.82f+.09f*sinf(32*u+t*.7f);
        float r=spread(u)*1.09f+.04f+jitter;
        float braid=.074f*strand*sinf(u*53-t*1.44f+strand*.66f);
        float y=.32f+u*(apex-.32f)+braid+.048f*sinf(21*u-t*.75f);
        return polar(a,y,r+.058f*strand*cosf(u*57-t*1.3f));
    }
    void leader(V p,float power) {
        Screen s=cam.project(p);
        img.dot(s.x,s.y,123,gold*(power*.17f));
        img.dot(s.x,s.y,41,honey*(power*1.8f));
        img.dot(s.x,s.y,15,pearl*(power*15));
        img.glint(s.x,s.y,86,honey*(power*3.7f),-.21f);
        img.streak(s.x,s.y,170,2.5f,gold*(power*.67f));
        reflect(p,15,gold*(power*11));
    }
    void garland() {
        RNG rng(124);
        // Arc length is much greater at the foot. Spend more samples there.
        for(int i=0;i<25000;i++) {
            float v=rng.u(), u=v*(.47f+.53f*v);
            float born=growth(u), age=t-born;
            float strand=(i%4==0 ? -1.f : (i%4==1 ? 1.f : 0.f));
            bool dust=i>=13000;
            float fuzz=dust ? (.012f+.125f*sq(rng.u())) : .003f;
            float radial=rng.normal()*fuzz, vertical=rng.normal()*fuzz;
            float seed=rng.u(), phase=rng.u()*tau, size=rng.u();
            if(age<0) continue;
            float light=wave(phase+t*(1+4*seed));
            V p=helix(u,strand,radial);
            p.y+=vertical+(dust?.036f*(2*light-1):0.f);
            Screen s=cam.project(p);
            float facing=smooth(-.42f,.26f,p.z/(spread(u)+.13f));
            float visibility=mix(.086f+.59f*bell(age/.51f),1.f,facing);
            float pulse=1.15f+.47f*wave(u*64-t*4)+2.8f*bell(age/.14f);
            float bright=dust ? (.08f+1.86f*sq(seed))*(.22f+1.4f*sq(light)) :
                                (strand==0?.91f:.27f)*(.35f+.88f*seed);
            float radius=dust ? (1.44f+sq(size)*2.44f) : (strand==0?2.72f:1.95f);
            V color=mix(V{1,.318f,.016f},pearl,.039f+.63f*powf(size,7));
            color=color*(bright*pulse*visibility*(1-.62f*u*u));
            img.dot(s.x,s.y,radius,color);
            if(seed>.972f && dust) {
                img.dot(s.x,s.y,5.1f,color*1.06f);
                img.dot(s.x,s.y,18,color*.09f);
                img.glint(s.x,s.y,7+27*sq(light),color*sq(light),.14f);
            }
            if(u<.28f) reflect(p,radius,color*.69f);
        }
        if(t>=.72f && t<5.15f) {
            float v=sat((t-.72f)/4.28f);
            float u=(1.48f-sqrtf(1.48f*1.48f-1.92f*v))/.96f;
            leader(helix(u,0,0),smooth(5.15f,5.f,t));
        }
    }

    // The opening stroke flows into the first turn of the garland.
    // Two longer comet trails return for the final chime.
    V path(float time,int side) const {
        if(side==0) {
            float f=(time+1.28f)/2;
            V a={-10.f,6.f,3.f}, b={-3.4f,7.5f,2.4f};
            V c={-4.1f,.56f,2.4f}, d=helix(0,0,0);
            return a*powf(1-f,3)+b*(3*sq(1-f)*f)+c*(3*(1-f)*sq(f))+d*(f*f*f);
        }
        float f=sat((time-12.75f)/3.92f);
        float r=(6.55f-3.5f*f)*(1-f)+1.07f*sinf(pi*f);
        float a=-1.46f+f*8.84f+(side<0 ? pi : 0);
        float y=.16f+(crown-.16f)*f*f+.31f*sinf(f*pi*2)+.53f*bell((f-.17f)/.15f);
        return polar(a,y,r);
    }
    void comet(int side) {
        float start=side ? 12.75f : -1.28f, end=side ? 16.67f : .72f;
        float trail=side ? 1.48f : 1.31f;
        if(t<start || t>end+trail) return;
        RNG rng(451+side);
        V tint=side<0 ? ice : gold;
        for(int i=0;i<9200;i++) {
            // Fixed emission times: a grain stays where the comet left it.
            float time=t-trail*fract(t/trail+rng.u()), f=(t-time)/trail;
            bool thread=i<3100;
            float width=thread ? .005f : (.019f+.37f*f)*rng.u();
            float wavefront=thread ? (i%3-1)*.119f*sinf(9*time)*f : 0;
            V offset={width*rng.normal(),width*rng.normal()+wavefront,width*rng.normal()};
            float size=1.46f+2.55f*sq(rng.u()), seed=rng.u();
            if(time<start || time>end) continue;
            V p=path(time,side)+offset;
            p.y+=f*(.12f+.1f*sinf(15*time));
            Screen s=cam.project(p);
            float vis=side ? mix(.22f,1.f,smooth(-.4f,.4f,p.z)) : 1;
            float power=vis*sq(1-f)*smooth(start,start+.35f,time);
            V c=mix(tint,pearl,seed*.51f)*(power*(thread ? .87f : .15f+1.31f*seed));
            img.dot(s.x,s.y,size,c);
            if(!thread && seed>.983f) img.glint(s.x,s.y,21,c,.13f);
            if(i%3==0) reflect(p,size,c);
        }
        if(t<end) leader(path(t,side),smooth(start,start+.4f,t)*(side?.71f:1.f));
    }

    void star() {
        float appear=smooth(4.86f,5.29f,t);
        if(appear==0) return;
        Screen s=cam.project({0,crown,0});
        float x=s.x, y=s.y;
        float light=(1+.16f*sinf(t*3.7f)+2.7f*flash)*appear;
        float size=s.scale*.51f*appear*(1+.11f*flash);
        float rot=.36f*sinf(t*1.21f);
        V edge[10];
        for(int i=0;i<10;i++) {
            float a=i*pi/5;
            float r=(i%2 ? .45f:1)*size;
            edge[i]={r*sinf(a)*cosf(rot),-r*cosf(a),-r*sinf(a)*sinf(rot)};
        }
        // Ten triangular facets share a raised centre. The rim is stitched with sparks.
        RNG rng(992);
        for(int i=0;i<10;i++) {
            V a=edge[i], b=edge[(i+1)%10];
            float shine=wave(i*2.7f+t*1.8f);
            for(int j=0;j<610;j++) {
                float u=sqrtf(rng.u()), v=rng.u();
                bool rim=j<140;
                if(rim) u=1;
                V p=mix(a,b,v)*u;
                p.x+=size*.28f*(1-u)*sinf(rot);
                float power=(rim ? 1.19f : (.098f+.51f*shine)*(.19f+u*u));
                V c=mix(gold,pearl,rng.u()*.54f)*(power*light);
                img.dot(x+p.x,y+p.y,rim ? 2.5f:2.1f,c);
            }
        }
        img.dot(x,y,size*2.35f,gold*(.25f*light));
        img.dot(x,y,size*.87f,honey*(1.2f*light));
        img.glint(x,y,130+flash*124,pearl*(2.4f*light),.05f*sinf(t));
        img.glint(x,y,84+flash*48,honey*light,pi*.25f);
        img.streak(x,y,253+flash*363,2.9f,gold*(.45f*light));
        img.streak(x,y,244+flash*392,26,gold*(.13f*light));
        img.dot(x,y,327,gold*(.022f*light));
    }
    void stardust(float when,int seed) {
        float age=t-when;
        if(age<0 || age>3.9f) return;
        RNG rng(seed);
        for(int i=0;i<2550;i++) {
            float a=rng.u()*tau, speed=.6f+6*rng.u();
            float dt=max(0.f,age-.26f*sq(rng.u()));
            float drag=1-expf(-1.32f*dt);
            float vy=rng.n()*1.77f;
            V p=polar(a,crown+vy*drag-.69f*dt*dt,speed*drag);
            Screen s=cam.project(p);
            float f=wave(rng.u()*tau+t*(3+6*rng.u()));
            float amp=smooth(0,.13f,dt)*smooth(1,.36f,age/(1+2.88f*rng.u()));
            V col=(rng.u()<.23f ? ice:mix(gold,pearl,rng.u()))*(amp*(.044f+powf(f,6)*2));
            if(p.y>.05f) {
                img.dot(s.x,s.y,1.54f+2.34f*random01(i),col);
                if(i%12==0) img.glint(s.x,s.y,16,col,.09f);
            }
        }
    }
    void snowfall() {
        RNG rng(777);
        float sn=sinf(cam.yaw), cs=cosf(cam.yaw);
        for(int i=0;i<4880;i++) {
            float z=rng.u()*22-12;
            float phase=rng.u()*tau;
            float x=rng.n()*14+.41f*sinf(phase+t*.63f)+.29f*t;
            float y=fract(rng.u()-t*(.023f+.043f*rng.u()))*12;
            V p=turn({x,y,z},sn,cs);
            float seed=rng.u();
            float energy=(.067f+.91f*sq(seed))*(.61f+.45f*wave(phase+2*t));
            V color=(rng.u()<.15f ? honey : mix(ice,pearl,.51f))*energy;
            if(p.z>cam.D-2.45f) continue;
            Screen s=cam.project(p);
            if(s.x<-100 || s.x>W+100 || s.y<-100 || s.y>H+100) continue;
            float r=1.1f+(.004f+.015f*seed)*s.scale;
            float blur=.0024f*sq(max(0.f,s.scale-147.f));
            color=color*(smooth(0,.4f,y)*smooth(-13,-5,p.z));
            if(p.z<0 && abs(p.x)<spread(height(y))) color=color*.18f;
            if(blur>1.5f) {
                float size=min(r+blur*.34f,71.f);
                img.bokeh(s.x,s.y,size,color*(.47f*powf(r/size,1.42f)));
            } else {
                img.dot(s.x,s.y,r,color);
                if(seed>.93f) img.dot(s.x,s.y,4*r,color*.033f);
            }
        }
    }

    // Separable-by-level bloom: reduce by 2, then reconstruct with a tent filter.
    void bloom() {
        vector<Image> mips;
        mips.reserve(7);
        for(int level=0;level<7;level++) {
            const Image &src=level==0 ? img : mips.back();
            Image &dst=mips.emplace_back(src.w/2,src.h/2);
            for(int y=0;y<dst.h;y++) for(int x=0;x<dst.w;x++) {
                const V *p=&src.v[2*y*src.w+2*x];
                V c=(p[0]+p[1]+p[src.w]+p[src.w+1])*.25f;
                if(level==0) {
                    float m=max(c.x,max(c.y,c.z));
                    c=c*smooth(.018f,.22f,m);
                }
                dst.at(x,y)=c;
            }
        }
        const float gain[]={.19f,.18f,.14f,.13f,.114f,.093f,.082f};
        for(int i=6;i>=0;i--) {
            Image &src=mips[i];
            Image &dst=i==0 ? img : mips[i-1];
            for(int y=0;y<dst.h;y++) for(int x=0;x<dst.w;x++) {
                V c=src.sample(.5f*x-.25f,.5f*y-.25f);
                dst.at(x,y)+=c*(i==0 ? gain[0] : gain[i]/gain[i-1]);
            }
        }
    }
    void draw(unsigned char *out) {
        environment();
        lake();
        branches();
        garland();
        comet(0); comet(1); comet(-1);
        stardust(5,315); stardust(16.6667f,37);
        star();
        snowfall();
        bloom();
        for(int y=0;y<H;y++) for(int x=0;x<W;x++) {
            float vignette=1-.41f*sq((x-W*.5f)/(W*.5f))-.21f*sq((y-H*.5f)/(H*.5f));
            V c=img.at(x,y)*(vignette*1.22f);
            float dither=random01(y*W+x);
            auto channel=[dither](float x) {
                return (unsigned char)min(255.f,255*sqrtf(x/(.93f+x))+dither);
            };
            *out++=channel(c.x); *out++=channel(c.y); *out++=channel(c.z);
        }
    }
};

int main(int argc,char **argv) {
    if(argc<3) {
        fprintf(stderr,"Usage: tree fps count [start_time]  |  tree 0 time [time ...]\n");
        return 1;
    }
    int fps=atoi(argv[1]), frames=fps ? atoi(argv[2]) : argc-2;
    float start=(fps && argc>3) ? atof(argv[3]) : 0;
    int jobs=min({frames,omp_get_max_threads(),6});
    if(jobs<=0 || fps<0) return 1;
    omp_set_num_threads(jobs);
    const WinterSky sky;
    const auto tree=makeTree();
    fprintf(stderr,"%zu branch particles, %d workers\n",tree.size(),jobs);
    const double then=omp_get_wtime();
    #pragma omp parallel for ordered schedule(static,1)
    for(int i=0;i<frames;i++) {
        float t=fps ? start+float(i)/fps : atof(argv[i+2]);
        vector<unsigned char> rgb(W*H*3);
        Scene(sky,tree,t).draw(rgb.data());
        #pragma omp ordered
        {
            if(fwrite(rgb.data(),1,rgb.size(),stdout)!=rgb.size()) exit(2);
            if(i%60==59 || i==frames-1)
                fprintf(stderr,"%d/%d frames in %.1f s\n",i+1,frames,omp_get_wtime()-then);
        }
    }
}
