// Materials and light for the streets outside the hand-made foreshore strip. perth.metal includes
// this file (shaderSource in main.mm resolves the include). Kinds match street::Kind in C++.

// Small tileable noise with mips, made once at launch: four independent fractal fields.
constexpr sampler tiled(coord::normalized,address::repeat,filter::linear,mip_filter::linear,max_anisotropy(4));
constexpr sampler smoothClamp(coord::normalized,address::clamp_to_edge,filter::linear);
float hash11(float p){p=fract(p*.1031);p*=p+33.33;p*=p+p;return fract(p);}
float3 hash32(float2 p){float3 q=fract(p.xyx*float3(.1031,.1030,.0973));q+=dot(q,q.yxz+33.33);return fract((q.xxy+q.yzz)*q.zyx);}
// Packed codes reach 2^24, where adding a half before truncating would round odd numbers up.
int whole(float v){return int(v<8388608.?v+.5:v);}
float edgeAA(float d,float w){return saturate(d/max(w,1.e-4f)+.5);}
constant float layerMetres[24]={3.,3.,3.6,2.4,2.07,2.6,2.6,2.4,1.6,3.,2.4,2.24,1.92,1.92,2.,3.,2.4,3.,2.4,2.4,4.,4.,3.,3.};

// Daylight -------------------------------------------------------------------------------------
// The table holds clear-sky radiance by angle from the sun's azimuth and by elevation.
float3 skyRadiance(float3 d,constant Frame &f,texture2d<float> table){
    float e=asin(clamp(d.y,-1.,1.));
    float2 h=d.xz/max(length(d.xz),1.e-5f);
    float u=acos(clamp(dot(h,f.azimuth.xy),-1.,1.))/pi;
    float v=sign(e)*sqrt(abs(e)/(.5*pi))*.5+.5;
    float2 size=float2(96.,80.);
    return table.sample(smoothClamp,(float2(u,v)*(size-1.)+.5)/size,level(0.)).rgb+f.glow.rgb*(1.-.75*saturate(d.y));
}
// Irradiance over pi. The filmed golden hour keeps its original two-colour ambient.
float3 irradiance(float3 n,constant Frame &f){
    if(f.live.x<.5){
        float skylight=saturate(.52+.48*n.y);
        float3 day=mix(float3(.122,.108,.108),float3(.308,.365,.474),skylight);
        return mix(day,float3(.023,.036,.082)*(.5+skylight),f.forward.w);
    }
    float3 d=float3(dot(n.xz,f.azimuth.xy),n.y,n.z*f.azimuth.x-n.x*f.azimuth.y);
    float3 c=f.sh[0].xyz*.282095+.488603*(f.sh[1].xyz*d.y+f.sh[2].xyz*d.z+f.sh[3].xyz*d.x)
        +1.092548*(f.sh[4].xyz*d.x*d.y+f.sh[5].xyz*d.y*d.z+f.sh[7].xyz*d.x*d.z)
        +f.sh[6].xyz*.315392*(3.*d.z*d.z-1.)+f.sh[8].xyz*.546274*(d.x*d.x-d.y*d.y);
    return max(c,0.)/pi;
}
// Radiance of a white surface facing the sun.
float3 sunWhite(constant Frame &f){return f.live.x<.5?float3(3.76,1.89,.79)*(1.-f.forward.w):f.beam.rgb/pi;}
// How much sky a point between buildings can see: the open share at street level, its lean east and
// south, and the height where the view clears (streets/openness.py).
float openness(float3 p,float3 n,constant Frame &f,texture2d<float> open,texture2d<float> levels){
    float2 uv=(p.xz-f.region.xy)*f.region.zw;
    if(any(uv<0.)||any(uv>1.))return 1.;
    float4 o=open.sample(smoothClamp,uv,level(0.));
    float g=levels.sample(smoothClamp,uv,level(0.)).r,top=o.a*280.;
    float t=saturate((p.y-g)/max(top-g,1.));
    float base=saturate(o.r+dot(n.xz,o.gb*2.-1.)*.55*(1.-o.r)*1.6);
    return mix(max(base,.04),1.,t*t*(3.-2.*t));
}
// Close shadows from their own map around the viewer, then the wide one.
float3 nearSun(float3 p,constant Frame &f){
    p-=f.nearC.xyz;
    return float3(dot(p,f.nearX.xyz)/f.nearX.w,dot(p,f.nearY.xyz)/f.nearY.w,.5+dot(p,f.sun.xyz)/1600.);
}
float sunlight(float3 p,float3 n,constant Frame &f,depth2d<float> wide,depth2d<float> close){
    if(f.sun.w<=0.)return 0.;
    if(f.nearX.w>0.){
        constexpr sampler pc(coord::normalized,address::clamp_to_edge,filter::linear,compare_func::greater_equal);
        float3 c=nearSun(p+n*.035,f);
        float inside=max(abs(c.x),abs(c.y));
        if(inside<.97){
            float2 uv=c.xy*float2(.5,-.5)+.5,r=1.3/float2(close.get_width());
            float z=c.z+.030/1600.,s=0.;
            s+=close.sample_compare(pc,uv+r*float2(.36,.93),z)+close.sample_compare(pc,uv+r*float2(-.93,.36),z);
            s+=close.sample_compare(pc,uv+r*float2(-.36,-.93),z)+close.sample_compare(pc,uv+r*float2(.93,-.36),z);
            s+=close.sample_compare(pc,uv,z);
            return s*.2*f.sun.w;
        }
    }
    return shadeAt(p,n,f,wide);
}

// Surfaces --------------------------------------------------------------------------------------
struct Skin {
    float3 albedo; float f0;     // f0 below zero marks bare metal
    float3 normal; float sun;    // share of direct sun left after the material's own shading
    float3 emit; float ao,rough;
};
Skin plainSkin(float3 c,float3 n,float rough){
    Skin s;s.albedo=c;s.f0=.04;s.normal=n;s.sun=1.;s.emit=float3(0.);s.ao=1.;s.rough=rough;return s;
}
Skin blendSkin(Skin a,Skin b,float t){
    Skin s;s.albedo=mix(a.albedo,b.albedo,t);s.f0=mix(a.f0,b.f0,t);s.normal=unit(mix(a.normal,b.normal,t));
    s.sun=mix(a.sun,b.sun,t);s.emit=mix(a.emit,b.emit,t);s.ao=mix(a.ao,b.ao,t);s.rough=mix(a.rough,b.rough,t);return s;
}
struct Texel {float3 c; float3 d;};
Texel layerAt(int k,float2 uv,texture2d_array<float> colour,texture2d_array<float> detail){
    Texel t;float2 q=uv/layerMetres[k];
    t.c=colour.sample(tiled,q,uint(k)).rgb;t.d=detail.sample(tiled,q,uint(k)).rgb;return t;
}
// Two rotated copies blended by noise, so grass, asphalt and sand never show a grid.
Texel scattered(int k,float2 p,texture2d_array<float> colour,texture2d_array<float> detail,texture2d<float> noises){
    float w=smoothstep(.35,.65,noises.sample(tiled,p*.037).g);
    Texel a=layerAt(k,p,colour,detail),b=layerAt(k,float2(.7986*p.x-.6018*p.y,.6018*p.x+.7986*p.y)+3.7,colour,detail);
    a.c=mix(a.c,b.c,w);a.d=mix(a.d,b.d,w);return a;
}

// One room behind the glass. at: metres in the room's own cell; ray: sideways and up per metre in.
float3 room(float2 at,float2 size,float2 ray,float deep,float id,float style,float3 day,float lit,float night){
    float3 h=hash32(float2(id,style*3.7+1.3));
    float tx=ray.x>0.?(size.x-at.x)/ray.x:ray.x<0.?-at.x/ray.x:1.e4;
    float ty=ray.y>0.?(size.y-at.y)/ray.y:ray.y<0.?-at.y/ray.y:1.e4;
    float t=min(min(tx,ty),deep);
    float2 q=at+ray*t;
    float3 paint=mix(float3(.62,.60,.56),mix(float3(.72,.66,.55),float3(.50,.56,.60),h.y),h.x*.7);
    float3 c;float lamp=0.;
    if(t==ty&&ray.y>0.){
        c=float3(.74);
        float2 g=abs(fract(float2(q.x,t)/float2(1.8,2.4))-.5);
        lamp=step(g.x,.34)*step(g.y,.09);
    }else if(t==ty)c=mix(float3(.24,.22,.21),float3(.42,.31,.21),step(.55,h.z));
    else if(t==tx)c=paint*.82;
    else{
        // Shelves, desks and people read as darker shapes low on the far wall.
        float2 k=float2(floor(q.x*1.4),id);
        float tall=.55+1.1*hash21(k);
        c=mix(paint,paint*(.25+.5*hash21(k+7.))*mix(float3(1.),hash32(k+3.)*1.4+.3,.55),step(q.y,tall));
    }
    float fall=exp(-t*.32);
    float3 glow=mix(float3(1.,.80,.56),float3(.96,.97,1.),step(.42,h.z))*mix(.7,1.25,h.x);
    // Room lights hardly show against the sun outside.
    float3 light=day*(.10+.55*fall)+glow*lit*mix(.025,.085,night);
    return c*light+lamp*glow*lit*mix(.22,.62,night);
}

// Perth's bricks are browner than the picture of them, as measured on the photographs.
float3 fired(float3 c){return mix(float3(dot(c,float3(.21,.72,.07))),c,.84)*float3(.95,1.08,.99);}
// The wall shader: one quad per wall becomes floors of windows with recessed glass, frames, blinds,
// furnished rooms and shopfronts. Rays are traced into each opening, so depth and shadow are right
// from any angle without extra triangles.
// A block of rooms seen from afar: how many have lights on, how many have blinds down, and a tone of its own.
// One room answers just as it does close up.
float3 roomGroup(float2 cell,float size,float often,float veiled,float seed,float3 N){
    float2 g=floor(cell/size);
    float id=g.x*1.71+g.y*31.7+seed*2.3+N.x*17.+N.z*71.+(size-1.)*13.7;
    float h=hash11(id*1.31+5.),bl=hash11(id*2.17+1.),tone=hash32(float2(id,seed*3.7+1.3)).z;
    if(size<1.5)return float3(step(h,often)*(.65+.5*hash11(id+9.)),step(bl,veiled),tone);
    float2 p=saturate(float2(often,veiled));
    return float3(saturate(p+(float2(h,bl)*2.-1.)*1.73*sqrt(p*(1.-p))/size)*float2(.9,1.),tone);
}
Skin facade(float3 P,float3 N,float2 vuv,float4 wallData,float code,constant Frame &f,constant float4 *styles,
            float sunHere,float sky,texture2d_array<float> colour,texture2d_array<float> detail,texture2d<float> noises){
    int bits=whole(code);
    int style=bits%128;
    float seed=float((bits/128)%128);
    int fl=(bits/16384)%32;
    float vTint=float(bits/524288)/31.;
    float4 s0=styles[style*8],s1=styles[style*8+1],s2=styles[style*8+2],s3=styles[style*8+3];
    float4 s4=styles[style*8+4],s5=styles[style*8+5],s6=styles[style*8+6],s7=styles[style*8+7];
    float3 V=f.eye.xyz-P;float dist=length(V);V/=dist;
    float3 T=float3(-N.z,0.,N.x);
    // The wall's bay width also carries the number of bays, 64 apart.
    float count=floor(wallData.x/64.),bay=wallData.x-64.*count,bay0=bay,floorH=wallData.y,H=wallData.z,gH=wallData.w,night=f.live.x<.5?f.forward.w:f.beam.w,evening=f.bounce.w;
    int flags=int(s2.y+.5);
    bool front=(fl&1)!=0,party=(fl&2)!=0;
    bool curtain=(flags&1)!=0,slab=(flags&2)!=0,arch=(flags&4)!=0,open=(flags&8)!=0,ribbon=(flags&16)!=0,fins=(flags&32)!=0;
    bool pointed=(flags&64)!=0,trim=(flags&256)!=0;
    float2 uv=float2(vuv.x*bay,vuv.y);
    float2 px=float2(length(float2(dfdx(uv.x),dfdy(uv.x))),length(float2(dfdx(uv.y),dfdy(uv.y))))+1.e-4;

    // Palette and weathering for this building.
    float3 vary=hash32(float2(seed,11.3));
    float3 tint=s3.rgb*(1.+(vTint-.5)*.16)*mix(float3(1.),float3(1.05,1.,.94),vary.x-.5);
    int layer=int(s2.z+.5);
    float m=layerMetres[layer];
    float2 tuv=uv/m+vary.xy;
    float3 tex=colour.sample(tiled,tuv,uint(layer)).rgb;
    float3 det=detail.sample(tiled,tuv,uint(layer)).rgb;
    float dirt=noises.sample(tiled,float2(uv.x*.021+vary.z,uv.y*.034)).r,streak=noises.sample(tiled,float2(uv.x*.16,uv.y*.006+vary.x)).g;
    if(layer==12)tex=fired(tex);
    float3 wall=tex*tint*tint;
    wall*=mix(1.,.74+.5*dirt,.55)*mix(1.,.80+.4*streak,.4);
    wall*=1.-.28*exp(-max(vuv.y,0.)*1.6)*(.5+dirt);
    float2 bump=(det.xy*2.-1.)*saturate(1.4-px.x*26.);
    Skin w=plainSkin(wall,unit(N+T*bump.x+float3(0.,-bump.y,0.)),saturate(det.z));

    // Which cell of the facade is this?
    float v=vuv.y,vg=v-gH;
    bool atGround=v<gH&&gH>0.;
    float fi=floor(vg/floorH),cy=vg-fi*floorH,levels=floor((H-gH)/floorH+.02);
    float bi=floor(vuv.x),cx=(vuv.x-bi)*bay;
    bool band=!atGround&&(fi>=levels||fi<0.);
    float x0=(1.-s0.z)*.5*bay,x1=bay-x0,y0=s1.x*floorH,y1=s1.y*floorH,d=s0.w;
    int mode=int(s3.w+.5);
    float mull=max(s1.z,1.f),transom=s1.w,frameW=s2.x;
    float id=bi*1.37+fi*57.13+seed*3.1+N.x*91.+N.z*37.;
    bool wide=s0.z>.985,shop=false,blank=party||s0.z<.01,roller=false;
    float roomDeep=5.2;
    if(atGround){
        fi=-1.;cy=v;y0=.02;y1=gH;
        float unit_=mode==2?max(1.f,round(3./bay)):max(1.f,round(4.6/bay));
        bi=floor(vuv.x/unit_);
        float wd=bay*unit_;
        cx=(vuv.x/unit_-bi)*wd;
        id=bi*2.31+seed*5.7+N.x*63.+N.z*29.;
        bay=wd;
        float r=hash11(id);
        if(!front){
            // Side lanes and yards: plain wall, now and then a roller door.
            blank=true;wide=false;open=false;curtain=false;
            if(r>.72&&wd>3.&&!party){x0=wd*.5-1.3;x1=wd*.5+1.3;y0=0.;y1=2.9;d=.12;blank=false;roller=true;mull=1.;}
        }else if(mode==1){
            shop=true;wide=false;curtain=false;arch=false;ribbon=false;
            x0=.16;x1=wd-.16;y0=r>.5?.42:.06;y1=min(gH-1.05f,3.05f);d=.10+.5*step(.7,r);mull=max(2.f,floor(wd/1.5));transom=.82;frameW=.045;roomDeep=7.5;
        }else if(mode==2){
            wide=false;curtain=false;arch=false;ribbon=false;
            x0=.11;x1=wd-.11;y0=.03;y1=gH-.7;d=.35;mull=max(1.f,floor(wd/1.6));transom=.5;frameW=.04;roomDeep=9.;
        }else{
            wide=false;curtain=false;ribbon=false;
            arch=mode==3;x0=wd*.24;x1=wd*.76;y0=r>.6?.05:1.0;y1=gH*.80;d=.45;mull=2.;transom=.68;
            float joint=abs(fract(v/.62)-.5)*.62; // rusticated base
            w.albedo*=mix(.60,1.,smoothstep(0.,.03,.31-joint));
        }
    }
    if(band)blank=true;
    float3 r=float3(dot(V,T),V.y,max(dot(V,N),.03f));
    float2 ray=-r.xy/r.z;
    float2 slope=float2(dot(f.sun.xyz,T),f.sun.y)/max(dot(f.sun.xyz,N),.02f);

    // Fins stand in front of the glass line, so the eye and the sun may meet one first.
    float finHit=0.,finShade=1.;
    if(fins&&!atGround&&!blank){
        float reach=.42,e=cx-ray.x*reach,sx=cx+slope.x*reach;
        finHit=max(edgeAA(-e,px.x),edgeAA(e-bay,px.x));
        finShade=1.-.85*max(edgeAA(-sx,.05),edgeAA(sx-bay,.05));
    }
    float2 q=float2(cx,cy);
    float ax=wide?1.:edgeAA(cx-x0,px.x)*edgeAA(x1-cx,px.x),ay=edgeAA(cy-y0,px.y)*edgeAA(y1-cy,px.y);
    if(arch&&!blank){
        float R=(x1-x0)*.5,k=cy-(y1-(pointed?1.732*R:R)),off=cx-(x0+x1)*.5;
        if(k>0.)ay*=edgeAA(pointed?2.*R-length(float2(abs(off)+R,k)):R-length(float2(off,k)),max(px.x,px.y));
    }
    float inside=blank?0.:ax*ay;

    // The wall itself: spandrels, slab edges, fascia boards.
    if(curtain&&!atGround&&!blank){
        w.albedo=s4.rgb*s4.rgb;w.normal=N;w.rough=.22;w.f0=.05+.5*s4.w;
        if(int(s2.w+.5)==3){w.albedo=colour.sample(tiled,uv/2.4,3u).rgb*s4.rgb;w.rough=.45;w.f0=.04;}
    }else if(!blank&&!atGround&&s7.y>.5&&!ribbon&&!trim&&cx>x0&&cx<x1){w.albedo=s4.rgb*s4.rgb;w.rough=.4;w.normal=N;}
    if(trim&&!party){
        // Pale dressings: around each opening, at each floor, and as toothed quoins at the corners.
        float e=0.;
        if(!blank&&!shop&&!roller){
            float R=(x1-x0)*.5,off=abs(cx-(x0+x1)*.5),k=cy-(y1-(pointed?1.732*R:R));
            float beyond=arch&&k>0.?(pointed?length(float2(off+R,k))-2.*R:length(float2(off,k))-R):max(off-R,max(y0-cy,cy-y1));
            e=edgeAA(.23-beyond,max(px.x,px.y));
        }
        float last=min(vuv.x,count-vuv.x)*bay0,course=atGround?gH-v:min(cy,abs(H-.3-v));
        if((fl&8)==0)e=max(e,edgeAA((fract(v/.84)<.5?.64:.38)-last,px.x));
        e=max(e,edgeAA(.15-abs(course),px.y));
        float3 stone=s4.rgb*s4.rgb*colour.sample(tiled,uv*.5,14u).rgb/float3(.477,.396,.253)*(.74+.42*dirt);
        w.albedo=mix(w.albedo,stone,e);
    }
    if(slab&&!atGround&&!blank)w.albedo=mix(w.albedo,float3(.62,.61,.58),edgeAA(.24-cy,px.y)*.8);
    if(shop){
        float e=edgeAA(cy-y1-.08,px.y)*edgeAA(gH-.16-cy,px.y);
        float3 h=hash32(float2(floor(id*7.),4.4));
        float3 board=h.x<.35?float3(.055,.06,.065):h.x<.6?float3(.80,.79,.75):mix(float3(.45,.07,.05),mix(float3(.05,.16,.30),float3(.07,.24,.16),h.z),h.y);
        w.albedo=mix(w.albedo,board,e);w.rough=mix(w.rough,.45,e);w.normal=unit(mix(w.normal,N,e));w.emit+=board*e*night*.05;
    }
    if(roller){
        float rib=sin(cy*78.)*saturate(1.2-px.y*40.);
        w.albedo=mix(w.albedo,float3(.42,.43,.43)*(1.+.12*rib),inside);w.rough=mix(w.rough,.5,inside);
        inside=0.;
    }
    Skin out=w;
    if(inside>.002){
        float th=1.e3;float3 side=N;
        if(!wide){
            float tx=ray.x>0.?(x1-cx)/ray.x:(x0-cx)/min(ray.x,-1.e-4f);
            if(tx<th){th=tx;side=-sign(ray.x)*T;}
        }
        float ty=ray.y>0.?(y1-cy)/ray.y:(y0-cy)/min(ray.y,-1.e-4f);
        if(ty<th){th=ty;side=float3(0.,-sign(ray.y),0.);}
        Skin c;
        if(th<d){
            // The side of the opening. It sees less sky the deeper it goes.
            float2 l=q+(ray+slope)*th;
            float lit=(wide||(l.x>x0&&l.x<x1))&&l.y>y0&&l.y<y1?1.:0.;
            c=plainSkin(curtain?s6.rgb*s6.rgb:wall*.92,side,.8);
            c.sun=dot(side,f.sun.xyz)>0.?lit:0.;c.ao=mix(.85,.5,th/d);
        }else{
            float2 p=q+ray*d,l=p+slope*d;
            float soft=.015+d*.02;
            float lit=finShade*(wide?1.:edgeAA(l.x-x0,soft)*edgeAA(x1-l.x,soft))*edgeAA(l.y-y0,soft)*edgeAA(y1-l.y,soft);
            float paneW=(wide?bay:x1-x0)/mull,a=(wide?p.x:p.x-x0)/paneW,k=floor(a);
            float fx=min(fract(a),1.-fract(a))*paneW;
            float bar=edgeAA(frameW*.5-fx,px.x),rail=edgeAA(frameW*.8-min(p.y-y0,y1-p.y),px.y);
            if(transom>0.)rail=max(rail,edgeAA(frameW*.4-abs(p.y-mix(y0,y1,transom)),px.y));
            float frame=max(bar,rail);
            float3 pane=hash32(float2(id+k*3.1,seed+floor(p.y/2.6)*step(4.,y1-y0)));
            float2 wob=(noises.sample(tiled,float2(uv.x*.05,uv.y*.043)+pane.xy).rg-.5)*.020+(pane.xy-.5)*.012;
            float3 gn=unit(N+T*wob.x+float3(0.,wob.y,0.));
            float nv=saturate(dot(gn,V)),F=s4.w+(1.-s4.w)*pow5(1.-nv);
            // The room behind.
            float cells=atGround?1.:curtain||ribbon?max(1.f,round(3.6/bay)):1.;
            float ri=floor((bi+p.x/bay)/cells),rw=bay*cells,rx=((bi+p.x/bay)/cells-ri)*rw;
            float rid=ri*1.71+fi*31.7+seed*2.3+N.x*17.+N.z*71.;
            float awake=hash11(rid*1.31+5.);
            float on=step(awake,shop?.35+.6*evening:(evening*1.9+.12*step(.5,s6.w))*s6.w)*(.65+.5*hash11(rid+9.));
            if(open){rw=60.;rx=uv.x-60.*floor(uv.x/60.);roomDeep=16.;on=.35;}
            float3 shine=irradiance(N,f)*sky;
            float3 dayIn=shine*1.5+sunWhite(f)*lit*sunHere*.11;
            float3 inner=room(float2(rx,p.y),float2(rw,floorH-.22+(atGround?gH-floorH:0.)),ray,roomDeep,rid,seed,dayIn,on,night);
            float bl=hash11(rid*2.17+1.);
            if(!shop&&!open&&bl<s5.w){
                // Blinds and curtains.
                float drop=mix(.12,1.,pow(bl/max(s5.w,.01f),.7));
                float slat=curtain||ribbon?.92+.08*sin(p.y*90.)*saturate(1.-px.y*30.):.85+.15*sin(rx*26.+3.*sin(p.y*.7));
                float hang=edgeAA(p.y-(y1-drop*(y1-y0)),px.y);
                float3 cloth=mix(float3(.62,.60,.55),float3(.46,.44,.40),pane.z)*slat;
                inner=mix(inner,cloth*(shine*.55+sunWhite(f)*lit*sunHere*max(dot(N,f.sun.xyz),0.)*.5+mix(float3(1.,.78,.52),float3(.95,.97,1.),step(.42,hash32(float2(rid,seed*3.7+1.3)).z))*on*mix(.018,.024,night)*(.55+.8*saturate((p.y-y0)/(y1-y0)))),hang);
            }
            Skin g=plainSkin(float3(0.),gn,.03);
            g.f0=s4.w;g.sun=lit;g.ao=mix(sky,1.,.55);
            g.emit=open?inner*.7:inner*mix(s5.rgb,float3(1.),curtain?.08:.35)*(1.-F)*(shop?1.25:1.);
            if(open){g.f0=0.;g.rough=1.;}
            Skin b=plainSkin(s6.rgb*s6.rgb,N,.42);b.sun=lit;b.ao=.85;
            c=blendSkin(g,b,open?0.:frame);
        }
        out=blendSkin(w,c,inside);
    }
    if(curtain&&!atGround&&!blank){
        // Mullion caps run the full height of the wall.
        float cap=edgeAA(frameW*.5-min(cx,bay-cx),px.x)*saturate(1.3-px.x);
        Skin b=plainSkin(s6.rgb*s6.rgb,N,.35);b.f0=.12;
        out=blendSkin(out,b,cap);
    }
    if(finHit>.01){
        float3 fn=(cx-ray.x*.42<0.?1.:-1.)*T;
        Skin b=plainSkin(s6.rgb*s6.rgb,fn,.4);b.f0=.08;
        out=blendSkin(out,b,finHit);
    }
    // Far away a pixel holds several windows: settle on their average instead of a moire. Groups of rooms
    // that still fill a few pixels keep their own lights and blinds, or towers would turn into plain boxes.
    float across=px.x/bay,upward=px.y/floorH,blurX=smoothstep(.26,.72,across),blurY=smoothstep(.34,.80,upward),blurry=max(blurX,blurY);
    if(blurry>.01&&!blank&&!atGround){
        float share=(wide?1.:s0.z)*mix(ay,s1.y-s1.x,blurY);
        float F=s4.w+(1.-s4.w)*pow5(1.-saturate(dot(N,V)));
        float cells=curtain||ribbon?max(1.f,round(3.6/bay)):1.,ri=floor(bi/cells);
        float lod=max(log2(max(across/cells,upward)*2.4),0.f),size=exp2(floor(lod));
        float often=(evening*1.9+.12*step(.5,s6.w))*s6.w;
        float3 near_=roomGroup(float2(ri,fi),size,often,s5.w,seed,N),group=mix(near_,roomGroup(float2(ri,fi),size*2.,often,s5.w,seed,N),fract(lod));
        Skin g=plainSkin(float3(0.),unit(N+T*(group.z-.5)*.03),.12);
        g.f0=s4.w;g.ao=mix(sky,1.,.55);
        g.emit=(irradiance(N,f)*sky*(.10*s5.rgb+float3(.31,.30,.27)*(curtain?mix(s5.rgb,float3(1.),.08):float3(1.))*group.y)+mix(float3(1.,.78,.52),float3(.95,.97,1.),step(.42,group.z))*group.x*.62*mix(.014,.035,night))*(1.-F);
        Skin b=w;b.normal=N;
        out=blendSkin(out,blendSkin(b,g,share),blurry);
    }
    return out;
}

// Ground cover classes of the 1 m map (streets/ground.py) to texture layers.
int coverLayer(int c,float n){
    if(c==1)return 2;
    if(c==2||c==3)return 5;
    if(c==4)return 6;
    if(c==5)return n>.80?6:7;
    if(c==6)return n>.72?5:8;
    if(c==7)return 9;
    if(c==8)return 0;
    if(c==9)return 10;
    if(c==10)return 11;
    if(c==11)return 1;
    if(c==12)return 9;
    if(c==13)return 21;
    if(c==14)return 10;
    return 1;
}
int coverAt(float2 cell,texture2d<float> cover){
    float2 size=float2(cover.get_width(),cover.get_height());
    return int(cover.read(uint2(clamp(cell,float2(0.),size-1.))).r*255.+.5)%32;
}
// The commonest of the four nearest cells.
int coverNear(float2 g,texture2d<float> cover){
    float2 c=floor(g),t=g-c;
    float4 w=float4((1.-t.x)*(1.-t.y),t.x*(1.-t.y),(1.-t.x)*t.y,t.x*t.y);
    int c0=coverAt(c,cover),c1=coverAt(c+float2(1.,0.),cover),c2=coverAt(c+float2(0.,1.),cover),c3=coverAt(c+1.,cover);
    int best=c0;float bw=w.x+(c1==c0?w.y:0.)+(c2==c0?w.z:0.)+(c3==c0?w.w:0.);
    float b1=w.y+(c2==c1?w.z:0.)+(c3==c1?w.w:0.);
    if(b1>bw){best=c1;bw=b1;}
    float b2=w.z+(c3==c2?w.w:0.);
    if(b2>bw){best=c2;bw=b2;}
    if(w.w>bw)best=c3;
    return best!=0?best:c0!=0?c0:c1!=0?c1:c2!=0?c2:c3!=0?c3:1;
}
bool laid(int c){return c==1||c==8||c==10||c==11;}
Skin earth(float3 P,float3 N,int data,constant Frame &f,texture2d_array<float> colour,texture2d_array<float> detail,
           texture2d<float> noises,texture2d<float> cover){
    float2 p=P.xz;
    int k=data%16;
    float turn=float(data/16)/256.*pi;
    float dist=distance(P,f.eye.xyz);
    float4 broad=noises.sample(tiled,p*.0041),fine=noises.sample(tiled,p*.061);
    // Along and across the nearest street.
    float2 q=float2(cos(turn)*p.x+sin(turn)*p.y,-sin(turn)*p.x+cos(turn)*p.y);
    Texel m;float3 mul=float3(1.);float f0=.04;
    if(k==1){
        m=scattered(0,p,colour,detail,noises);
        // Resurfaced panels, seams, tyre polish and old oil.
        float patchy=noises.sample(tiled,p*.0127).g;
        mul=float3(.80+.42*smoothstep(.3,.7,patchy))*(.9+.2*fine.r);
        float seam=abs(noises.sample(tiled,p*.011+.31).r-.5);
        mul*=mix(.72,1.,smoothstep(0.,.006,seam)*.6+.4);
        mul*=.92+.16*noises.sample(tiled,float2(q.x*.006,q.y*.41)).b;
    }else if(k==0){
        float2 g=p-.5-f.region.xy;
        float n=saturate((noises.sample(tiled,p*.019).r*.62+noises.sample(tiled,p*.083).g*.38-.5)*1.9+.5);
        // Lawn, bush and garden beds run into each other. Paving, car parks, decks and courts keep straight edges.
        int best=coverNear(g,cover),loose=coverNear(g+(noises.sample(tiled,p*.13).rg-.5)*1.7,cover);
        if(!laid(best)&&!laid(loose))best=loose;
        int l=coverLayer(best,n),other=l;
        float share=0.;
        if(best==3||best==5||best==12){
            // Lawns yellow gently where the soil is poor. Bare lots grow a few weeds.
            other=6;share=best==3?.75*smoothstep(.66,.98,n):best==5?.6*smoothstep(.55,.9,n):.45*smoothstep(.45,.9,n);
        }else if(best==2){
            // Private ground follows the town grid: lawns, courtyards and planted borders.
            float2 r=float2(.938*p.x-.346*p.y,.346*p.x+.938*p.y),lot=r/float2(17.,11.5);
            lot.x+=.37*floor(lot.y);
            float2 id=floor(lot),in_=fract(lot);
            float h=hash21(id+3.),edge=min(min(in_.x,1.-in_.x)*17.,min(in_.y,1.-in_.y)*11.5);
            l=h<.66?5:h<.86?1:8;other=6;share=l==5?.7*smoothstep(.45,.9,n+.25*hash21(id+11.)-.1):0.;
            if(l==5&&edge<.7+.8*fine.r&&hash21(id+27.)<.55){l=8;share=0.;}
        }
        if(best==15){other=l;m.c=float3(.02,.22,.30);m.d=float3(.5,.5,.06);f0=.03;}
        else if(l==2)m=layerAt(2,float2(.938*p.x-.346*p.y,.346*p.x+.938*p.y),colour,detail);
        else m=scattered(l,p,colour,detail,noises);
        if(share>.01&&other!=l){
            Texel o=scattered(other,p,colour,detail,noises);
            m.c=mix(m.c,o.c,share);m.d=mix(m.d,o.d,share);
        }
        if(best==11)mul=mix(float3(.30,.48,.50),float3(.72,.40,.30),step(.55,hash21(floor(p/60.))));
        if(l==5)m.c*=float3(1.07,.97,1.22); // watered couch grass, as in the photographs of the foreshore and Kings Park
        if(l==5||l==6)mul=mix(float3(.78,.84,.72),float3(1.16,1.08,.95),broad.g)*(.82+.36*fine.g);
        if(l==0)mul=float3(.86,.87,.89)*(.86+.28*fine.r);
        if(l==8)mul=float3(.80,.92,1.05); // bark mulch that the sun has greyed
    }else if(k==3||k==4){
        m=layerAt(3,q,colour,detail);
        if(k==3)mul=float3(1.05,1.,.95);
        mul*=.86+.28*broad.r;f0=.05;
    }else if(k==7){m=layerAt(2,q,colour,detail);mul=float3(1.02)*(.84+.3*broad.g);}
    else if(k==2){m=layerAt(1,p,colour,detail);float s=fract(q.x/.34);mul=float3(.72+.36*smoothstep(0.,.12,s)*smoothstep(1.,.9,s));}
    else if(k==5){m=scattered(22,p,colour,detail,noises);mul=float3(.84,1.42,1.75);} // faded by the sun
    else if(k==8){m=layerAt(23,p,colour,detail);mul=float3(1.45,1.46,1.44);f0=.06;}
    else if(k==6){m=scattered(0,p,colour,detail,noises);mul=float3(1.2,1.18,1.15);}
    else if(k==9){m=scattered(0,p,colour,detail,noises);mul=float3(2.35,1.50,.92);} // brown exposed aggregate
    else{m=scattered(9,p,colour,detail,noises);mul=float3(.86,.78,.68);}
    float2 b=(m.d.xy*2.-1.)*saturate(1.5-dist*.022);
    Skin s=plainSkin(m.c*mul,unit(N+float3(b.x,0.,-b.y)),clamp(m.d.z,.05,1.));
    s.f0=f0;
    return s;
}
Skin kerb(float3 P,float3 N,float2 uv,int data,texture2d_array<float> colour,texture2d_array<float> detail,texture2d<float> noises){
    int e=data/4,row=data%4;
    float2 p=P.xz;
    Texel m;float3 mul=float3(1.);
    if(e==0){
        m=layerAt(1,uv,colour,detail);
        mul=float3(1.06,1.05,1.02)*(.86+.3*noises.sample(tiled,p*.061).r);
        if(row==0)mul*=.72+.28*smoothstep(0.,.1,uv.y);
        mul*=mix(.55,1.,smoothstep(0.,.006,abs(fract(uv.x/2.4)-.5)*2.4)); // cast joints
    }else if(e==1)m=layerAt(6,p,colour,detail);
    else{m=scattered(9,p,colour,detail,noises);mul=mix(float3(.52,.49,.43),float3(1.),smoothstep(0.,.35,P.y));}
    return plainSkin(m.c*mul,N,m.d.z);
}
// Painted solids: street furniture, vehicles, roofs. The code holds a texture layer and a finish.
Skin solid(float3 P,float3 N,float2 uv,int data,float3 tint,constant Frame &f,texture2d_array<float> colour,
           texture2d_array<float> detail,texture2d<float> noises){
    int layer=data%32,finish=data/32;
    float3 c=tint*tint;float night=f.live.x<.5?f.forward.w:f.beam.w;
    Skin s=plainSkin(c,N,.82);
    if(layer<24){
        Texel m;
        if(layer==20){
            // Membrane roofs from the air: the picture gives way to its average, so it never shows a grid, and
            // ponding and patches of a size that suits the roof take over.
            m=scattered(20,uv,colour,detail,noises);
            float far=smoothstep(25.,110.,distance(P,f.eye.xyz)),wet=noises.sample(tiled,uv*.021).r,old=noises.sample(tiled,uv*.0073+.37).g;
            m.c=mix(m.c,colour.sample(tiled,uv/layerMetres[20],uint(20),level(8.)).rgb,far*.8)*(.72+.38*smoothstep(.30,.62,wet))*(.86+.28*old);
        }else m=layerAt(layer,uv,colour,detail);
        if(layer==12)m.c=fired(m.c);
        // The tile picture is red clay. Slate and concrete tiles, painted bluer than red, take only its pattern.
        if(layer==19)m.c=mix(m.c,float3(dot(m.c,float3(.30,.45,.25))),tint.b>tint.r*1.02?1.:.24);
        s.albedo=c*m.c*1.62;s.rough=m.d.z; // a tint of .78 leaves the texture as it is
        float3 T=unit(cross(float3(0.,1.,.001),N)),B=cross(N,T);
        float2 b=(m.d.xy*2.-1.)*saturate(1.5-distance(P,f.eye.xyz)*.02);
        s.normal=unit(N+T*b.x+B*b.y);
    }else s.albedo*=.92+.16*noises.sample(tiled,P.xz*.05+P.y*.07).r;
    if(finish==1)s.rough=min(s.rough,.42f);
    else if(finish==2){s.rough=.38;s.f0=-.85;}
    else if(finish==3){s.rough=.10;s.f0=-1.;}
    else if(finish==4){s.rough=.03;s.f0=.08;s.albedo*=.25;}
    else if(finish==5)s.emit=c*mix(.55,9.,night);
    else if(finish==6)s.rough=.7;
    else if(finish==8){s.emit=c*mix(1.3,1.,night);s.albedo=float3(.02);s.rough=.2;}
    else if(finish==9){
        // Clear-coated paint. uv holds the place along the body and the height above the road.
        float dust=exp(-max(uv.y-.25,0.)*4.5)*(.25+.5*noises.sample(tiled,uv*.31).r);
        s.albedo=mix(c,float3(.20,.17,.13),dust*.45);s.f0=.045;s.rough=.055+.30*dust;
    }
    return s;
}
// Light for the street materials -----------------------------------------------------------------
float3 beamLobe(float3 L,float3 radiance,float3 n,float3 v,float3 diffuseColour,float3 f0,float rough){
    float nl=dot(n,L);
    if(nl<=0.)return float3(0.);
    float3 h=unit(L+v);
    float nh=saturate(dot(n,h)),nv=max(dot(n,v),1.e-3f),vh=saturate(dot(v,h));
    float a=max(rough*rough,.0025f),a2=a*a,d=nh*nh*(a2-1.)+1.;
    float D=a2/(pi*d*d),G=.5/(nl*sqrt(nv*nv*(1.-a2)+a2)+nv*sqrt(nl*nl*(1.-a2)+a2));
    float3 F=f0+(1.-f0)*pow5(1.-vh);
    return (diffuseColour*(1.-F)/pi+min(D*G,260.f)*F)*radiance*nl;
}
float3 envBRDF(float3 f0,float rough,float nv){
    float4 r=rough*float4(-1.,-.0275,-.572,.022)+float4(1.,.0425,1.04,-.04);
    float a=min(r.x*r.x,exp2(-9.28*nv))*r.x+r.y;
    return f0*(-1.04*a+r.z)+(1.04*a+r.w);
}
// Road paint: thermoplastic worn thin where tyres cross it.
Skin marking(float3 P,float3 N,float2 uv,float worn,float3 tint,texture2d_array<float> colour,texture2d_array<float> detail,
             texture2d<float> noises){
    Texel m=scattered(0,P.xz,colour,detail,noises);
    float n=noises.sample(tiled,P.xz*.47).r*.6+noises.sample(tiled,P.xz*3.1).g*.4;
    float keep=smoothstep(worn-.12,worn+.16,n+m.d.z*.15);
    float3 c=mix(m.c*.9,tint*tint*(.80+.35*m.c.g/.10*.35),keep);
    return plainSkin(c,N,mix(m.d.z,.55,keep));
}
// Signal lanterns: LED discs, arrows and the walking and standing figures.
Skin lens(float3 N,float2 uv,int data,constant float *state,constant Frame &f){
    int aspect=data%16;float now=state[data/16];
    float r=length(uv);
    float3 colour=float3(1.,.035,.02);bool on;float shape=1.-smoothstep(.93,1.,r);
    if(aspect<3){
        on=int(now+.5)==2-aspect;
        colour=aspect==0?float3(1.,.035,.02):aspect==1?float3(1.,.42,.02):float3(.02,.95,.42);
    }else if(aspect<6){
        // A right-turn arrow, drawn as a shaft and a head.
        int k=aspect-3;
        on=now<2.5&&int(now+.5)==2-k;
        colour=k==0?float3(1.,.035,.02):k==1?float3(1.,.42,.02):float3(.02,.95,.42);
        float2 q=float2(-uv.x,uv.y); // the lens faces the driver
        float shaft=step(abs(q.y),.13)*step(-.62,q.x)*step(q.x,.15);
        float head=step(abs(q.y),.52-(q.x-.10)*.9)*step(.10,q.x)*step(q.x,.68);
        shape*=max(shaft,head);
    }else{
        bool go=aspect==7;
        on=go?now<.5:now>.5&&(now>1.5||fract(f.eye.w*1.1)<.55);
        colour=go?float3(.02,.95,.42):float3(1.,.035,.02);
        float2 q=float2(-uv.x,uv.y);
        float body=step(abs(q.x),.17)*step(-.12,q.y)*step(q.y,.42),face=1.-step(.15,length(q-float2(0.,.62)));
        float spread=go?.34:.12;
        float leg=step(-.82,q.y)*step(q.y,-.08)*step(abs(abs(q.x)-(.07-(q.y+.08)*spread)),.075);
        float arm=go?step(abs(q.y-(.24-abs(q.x)*.7)),.07)*step(abs(q.x),.46):step(abs(abs(q.x)-.25),.06)*step(-.08,q.y)*step(q.y,.40);
        shape=max(max(body,face),max(leg,arm));
    }
    float night=f.live.x<.5?f.forward.w:f.beam.w;
    // Individual LEDs show from close up.
    float2 g=fract(uv*8.)-.5;float led=.72+.5*smoothstep(.42,.18,length(g));
    Skin s=plainSkin(float3(.012)+colour*.02,N,.25);
    if(on)s.emit=colour*shape*led*mix(6.5,1.5,night);
    return s;
}
// Letters from the atlas. The code sets how strongly the sign is lit from inside.
Skin lettering(float3 N,float2 uv,float glow,float3 tint,constant Frame &f,texture2d<float> letters){
    constexpr sampler soft(coord::normalized,address::clamp_to_edge,filter::linear,mip_filter::linear);
    float a=letters.sample(soft,uv).r;
    if(a<.5)pierce();
    float night=f.live.x<.5?f.forward.w:f.beam.w;
    Skin s=plainSkin(tint*tint,N,.5);
    s.emit=tint*tint*(glow>=2.?mix(3.2,1.5,night)*(glow-1.):glow*night*1.2);
    return s;
}
// The dome seen directly: clear sky, thin summer cloud, the sun's disc, moon and stars.
float cloudField(float2 p,texture2d<float> noises){
    float a=0.,w=.5;
    for(int i=0;i<5;i++){a+=w*noises.sample(tiled,p,level(0.)).r;p=float2(1.62*p.x-1.18*p.y,1.18*p.x+1.62*p.y)+.13;w*=.52;}
    return a;
}
float3 dome(float3 v,constant Frame &f,texture2d<float> table,texture2d<float> noises){
    float3 d=unit(float3(v.x,max(v.y,-.01f),v.z));
    float3 c=skyRadiance(d,f,table);
    float mu=dot(d,f.sun.xyz),cloud=f.live.w,t=f.eye.w;
    if(d.y>.012&&cloud>0.){
        float2 q=d.xz/(d.y+.06),wind=float2(.00009,.00005)*t,lq=d.xz/(d.y+.025);
        float streak=cloudField(q*float2(.030,.075)+wind+.1*noises.sample(tiled,q*.02,level(0.)).g,noises);
        float high=smoothstep(.60-.18*cloud,1.02,streak)*.55*cloud;
        float body=cloudField(lq*.026+wind*2.6,noises),lee=cloudField(lq*.026+wind*2.6+f.sun.xz*.012,noises);
        float low=smoothstep(.62-.20*cloud,.78-.12*cloud,body)*cloud,relief=saturate((body-lee)*5.+.62),gate=smoothstep(.02,.16,d.y);
        float3 lit=f.beam.rgb*(.055+.16*pow(saturate(mu*.5+.5),6.))+irradiance(float3(0.,1.,0.),f)*.62;
        c=mix(c,lit*1.35,high*gate);
        c=mix(c,lit*mix(.62,1.75,relief),low*gate*.92);
    }
    c+=f.beam.rgb*(smoothstep(.999958,.999975,mu)*smoothstep(-.012,.004,d.y)*60.+pow(saturate(mu),900.)*.55+pow(saturate(mu),90.)*.035);
    float night=f.beam.w;
    if(night>.05){
        c+=float3(.95,.93,.86)*smoothstep(.99995,.99997,dot(d,f.moon.xyz))*.55*night;
        // One star at most in a cell of the sky, about a pixel wide.
        float3 g=floor(d*210.),h=hash32(g.xy+g.z*17.);
        float away=length(d-unit(g+.5))*210.;
        c+=step(.9945,h.x)*pow(h.y,5.)*exp(-away*away*16.)*smoothstep(.05,.5,d.y)*.11*night*mix(float3(.8,.9,1.),float3(1.,.85,.7),h.z);
    }
    return c;
}
// A photographic curve with a firm toe and a soft shoulder (after Hajime Uchimura, 2017).
float3 film(float3 x){
    const float P=1.,a=1.,m=.20,l=.40,c=1.10;
    float l0=(P-m)*l/a,S0=m+l0,S1=m+a*l0,C2=a*P/(P-S1);
    float3 w0=1.-smoothstep(float3(0.),float3(m),x),w2=step(float3(m+l0),x),w1=1.-w0-w2;
    return m*pow(x/m,float3(c))*w0+(m+a*(x-m))*w1+(P-(P-S1)*exp(-C2*(x-S0)/P))*w2;
}

// Darkness under the nearest vehicles, where the sky cannot reach.
float underCars(float3 p,constant Frame &f){
    float open=1.;
    for(int i=0;i<int(f.driveInfo.y);++i){
        float4 car=f.cars[i],size=f.bulk[i];
        if(abs(p.y-size.w)>1.2)continue;
        float2 d=p.xz-car.xy,q=abs(float2(dot(d,car.zw),dot(d,float2(-car.w,car.z))));
        open*=.10+.90*smoothstep(0.,.85,length(max(q-size.xy+float2(.14,.26),0.)));
    }
    return open;
}
// Street lights from the map made at launch, the city's glow, and the beams of nearby vehicles.
float3 afterDark(float3 p,float3 n,float3 d,float3 flat_,float3 f0,float rough,float shade,constant Frame &f,texture2d<float> lampMap,
                 texture2d<float> noises){
    float night=f.beam.w;
    if(night<=.01)return float3(0.);
    float3 light=float3(0.),sum=float3(0.);
    float2 uv=(p.xz+n.xz*1.2-f.region.xy)*f.region.zw;
    if(all(uv>0.)&&all(uv<1.)){
        float e=lampMap.sample(smoothClamp,uv,level(0.)).r*2.;
        // Newer LED lamps in the centre, older sodium ones in the suburbs.
        float old=smoothstep(.42,.62,noises.sample(tiled,p.xz*.0011,level(0.)).r);
        float3 tint=mix(float3(1.,.86,.68),float3(1.,.62,.30),old);
        float high=exp(-max(0.,p.y-f.eye.y+1.)*.055);
        light=tint*(e*e*high*(max(n.y,0.)*.85+.15+.42*(1.-abs(n.y))));
    }
    for(int i=0;i<int(f.instruments.z);++i){
        float4 car=f.cars[i],size=f.bulk[i];
        float2 axis=float2(car.w,-car.z);
        float3 from=float3(car.x+axis.x*size.y,size.w+.68,car.y+axis.y*size.y),v=p-from;
        float ahead=dot(v.xz,axis);
        if(ahead<.2||ahead>48.)continue;
        float across=dot(v.xz,float2(axis.y,-axis.x)),r2=dot(v,v);
        // Low beam: wide and flat, dipped below the horizon, a little to the left.
        float side=(across/ahead-.04)/.34,rise=v.y/ahead;
        float beam=exp(-side*side)*(1.-smoothstep(-.012,.035,rise))*(1.-smoothstep(30.,48.,ahead));
        float3 l=-v*rsqrt(max(r2,1.e-3f));
        light+=float3(1.,.95,.86)*(26.*beam*max(dot(n,l)*.92+.08,0.)/(2.2+r2));
        // Wet-looking gleam towards the viewer.
        sum+=float3(1.,.95,.86)*beam*pow(saturate(dot(reflect(d,n),l)),18.)*(1.-rough)*2.2/(1.+ahead*.25);
    }
    return (flat_*light*(.35+.65*shade)/pi*1.15+f0*sum*.6)*night*.80;
}
// Vehicles --------------------------------------------------------------------------------------
// One vehicle, as street::Actor in street_vehicles.hpp lays it out.
struct Actor {float4 place,turn,paint,accent,spin,drop,open,was,wasTurn,spare,dentAt[4],dentBy[4];};
struct Rig {float4 hub[4],hinge[2];}; // wheel centres with their radius; hinges of the right and left door
struct Posed {float3 p,n,before;};
float3 turned(float4 q,float3 v){float3 t=2.*cross(q.xyz,v);return v+q.w*t+cross(q.xyz,t);}
// Move the vertex with its part, dent it, then place the whole vehicle in the world.
Posed actorPose(Vertex a,device const Actor &o,constant Rig &rig){
    float3 p=a.p.xyz,n=a.n.xyz;
    int part=int(a.uv.z+.5);
    if(part==0||part==7||part==8||part>=20){
        for(int i=0;i<4;i++){
            float4 at=o.dentAt[i];
            float3 d=p-at.xyz;
            float r=dot(d,d)/max(at.w*at.w,1.e-4f);
            if(at.w<=0.||r>=1.)continue;
            float w=sq(1.-r),phase=dot(d,float3(23.,31.,19.)),cross_=dot(d,float3(-37.,17.,29.));
            float fold=1.+.16*sin(phase)+.10*sin(cross_);
            float3 by=o.dentBy[i].xyz;
            float along=dot(by,n);
            // Slope of the dented surface: the bowl plus the creases across it.
            float3 g=along*(-4.*(1.-r)/max(at.w*at.w,1.e-4f)*d*fold+w*(.16*cos(phase)*float3(23.,31.,19.)+.10*cos(cross_)*float3(-37.,17.,29.))*.6);
            p+=by*w*fold;
            n=unit(n-(g-n*dot(g,n)));
        }
    }else if(part<=6){
        int k=part<=4?part-1:part-5;
        float4 h=rig.hub[k];
        float3 q=p-h.xyz;
        if(part<=4){
            float t=o.spin[k],s=sin(t),c=cos(t);
            q=float3(q.x,q.y*c+q.z*s,q.z*c-q.y*s);n=float3(n.x,n.y*c+n.z*s,n.z*c-n.y*s);
        }
        if(k<2){
            float s=sin(o.place.w),c=cos(o.place.w);
            q=float3(q.x*c-q.z*s,q.y,q.x*s+q.z*c);n=float3(n.x*c-n.z*s,n.y,n.x*s+n.z*c);
        }
        p=h.xyz+q+float3(0.,o.drop[k],0.);
    }else if(part>=9&&part<=12){
        // Bus door leaves slide out, then along the side.
        int door=(part-9)/2;
        float t=o.open[2+door];
        p.x-=.085*min(1.f,t*4.);
        p.z+=((part-9)%2==0?-.56:.56)*smoothstep(.15,1.,t);
    }else if(part==14&&o.open.x+o.open.y>0.)p.y=min(p.y,.27f);
    if(part==7||part==8){
        float4 h=rig.hinge[part-7];
        float t=o.open[part-7]*1.12*h.w,s=sin(t),c=cos(t);
        float3 q=p-h.xyz;
        p=h.xyz+float3(q.x*c+q.z*s,q.y,q.z*c-q.x*s);
        n=float3(n.x*c+n.z*s,n.y,n.z*c-n.x*s);
    }
    Posed r;r.p=o.place.xyz+turned(o.turn,p);r.n=turned(o.turn,n);r.before=o.was.xyz+turned(o.wasTurn,p);return r;
}
vertex float4 actorLight(uint i [[vertex_id]],uint k [[instance_id]],device const Vertex *v [[buffer(0)]],
                         device const Actor *actors [[buffer(1)]],constant Frame &f [[buffer(2)]],constant Rig &rig [[buffer(3)]]){
    return float4(sunCoord(actorPose(v[i],actors[k],rig).p,f),1);
}
vertex float4 actorNear(uint i [[vertex_id]],uint k [[instance_id]],device const Vertex *v [[buffer(0)]],
                        device const Actor *actors [[buffer(1)]],constant Frame &f [[buffer(2)]],constant Rig &rig [[buffer(3)]]){
    return float4(nearSun(actorPose(v[i],actors[k],rig).p,f),1);
}
vertex Interpolants actorVertex(uint i [[vertex_id]],uint k [[instance_id]],device const Vertex *verts [[buffer(0)]],
                                device const Actor *actors [[buffer(1)]],constant Frame &f [[buffer(2)]],constant Rig &rig [[buffer(3)]]){
    Vertex a=verts[i];
    Posed w=actorPose(a,actors[k],rig);
    float3 d=w.p-f.eye.xyz;
    float z=dot(d,f.forward.xyz);
    float2 screen=float2(dot(d,f.right.xyz),dot(d,f.up.xyz)/f.up.w)/f.right.w;
    screen+=z*float2(2,-2)*f.viewport.zw/f.viewport.xy;
    Interpolants o;
    o.pos=float4(screen,nearPlane(f),z);
    o.world=w.p;o.before=w.before;o.normal=float4(w.n,a.n.w);
    o.uv=a.uv.xy;o.kind=a.p.w;o.code=a.n.w;o.wall=float4(0.);
    float4 paint=actors[k].paint,accent=actors[k].accent;
    int kind=int(a.p.w+.5),flags=int(paint.w+.5);
    if(kind==58&&(flags&128)!=0)o.pos=float4(0.,0.,0.,-1.); // clear glass for whoever is on board
    float3 tint=a.c.xyz;
    if(kind==51){
        int which=int(a.c.w+.5);
        if(which==1)tint*=paint.xyz;
        else if(which==2)tint*=accent.xyz;
    }
    o.albedo=float4(tint,a.c.w);
    if(kind==58){
        // Glass carries the eye ray in the vehicle's own frame, to look into the cabin.
        float4 q=actors[k].turn;
        o.albedo=float4(turned(float4(-q.xyz,q.w),d),a.c.w);
        o.wall=float4(a.n.w,accent.w,float(flags),a.c.x);
    }else if(kind==59){
        int lamp=int(a.n.w+.5);
        bool on=(flags&1)!=0,brake=(flags&2)!=0;
        float lit=0.;
        if(lamp==1)lit=on?3.:.10;
        else if(lamp==2)lit=brake?1.6:on?.45:0.;
        else if(lamp==8)lit=brake?1.6:0.;
        else if(lamp==7)lit=(flags&16)!=0?1.2:0.;
        else if(lamp==9)lit=(flags&64)!=0?1.:0.;
        else{
            bool blink=((lamp==3||lamp==5)&&(flags&4)!=0)||((lamp==4||lamp==6)&&(flags&8)!=0);
            if(blink){tint=float3(1.,.62,.08);lit=2.2;}
            else lit=lamp>=5?(on?.35:0.):(on?.5:(flags&32)!=0?.22:0.);
        }
        if(lamp==7&&lit>0.)tint=float3(1.);
        o.albedo.xyz=tint;o.code=lit;
    }else if(kind==57&&a.uv.z>19.5){
        // Number plate: one digit, three letters, three digits.
        int n=int(a.uv.z+.5)-20;
        float h=hash21(float2(accent.w*977.+3.,float(n)*7.3+1.));
        int c=n==0?49:n<4?65+min(25,int(h*26.)):48+min(9,int(h*10.));
        int cell=c-32;
        o.uv=(float2(float(cell%16),float(cell/16))+a.uv.xy)/16.;
    }
    return o;
}
// Trees -------------------------------------------------------------------------------------------
struct Tree {float4 at,look;}; // street_trees.hpp: foot and size; turn, tone, fade, model with its season
struct Grown {float3 p,n;};
Grown treePose(Vertex a,Tree t,float3 local,float time){
    float s=sin(t.look.x),c=cos(t.look.x);
    float3 q=local*t.at.w;
    Grown g;
    g.p=t.at.xyz+float3(q.x*c-q.z*s,q.y,q.x*s+q.z*c);
    g.n=float3(a.n.x*c-a.n.z*s,a.n.y,a.n.x*s+a.n.z*c);
    if(a.p.w>54.5&&a.p.w<55.5&&a.uv.w<1.5){
        // A light sea breeze: whole boughs lean and every spray trembles.
        float gust=.5+.5*sin(time*.41+t.at.x*.021+t.at.z*.017);
        float lean=sin(time*1.27+t.look.x*3.+q.y*.31)*.020*q.y*gust;
        float shiver=sin(time*5.3+dot(a.p.xyz,float3(4.1,2.7,3.3))+t.look.x*7.)*.022*(.4+gust)*a.uv.w;
        g.p+=float3(lean+shiver,shiver*.5,lean*.6-shiver*.7);
    }
    return g;
}
// Shadows skip the leaf cut-outs: smaller cards let the same share of light through.
float3 treeShade(Vertex a,Tree t,constant Frame &f){
    float3 local=a.p.w<55.5?a.p.xyz-a.c.xyz*.24:a.p.xyz;
    return treePose(a,t,local,f.eye.w).p;
}
vertex float4 treeLight(uint i [[vertex_id]],uint k [[instance_id]],device const Vertex *v [[buffer(0)]],
                        device const Tree *trees [[buffer(1)]],constant Frame &f [[buffer(2)]]){
    return float4(sunCoord(treeShade(v[i],trees[k],f),f),1);
}
// Close to the viewer every spray casts its own leaves, so light falls through a crown in flecks.
struct Spray {float4 pos [[position]];float2 uv;float layer,leaf;};
vertex Spray treeNear(uint i [[vertex_id]],uint k [[instance_id]],device const Vertex *v [[buffer(0)]],
                      device const Tree *trees [[buffer(1)]],constant Frame &f [[buffer(2)]]){
    Vertex a=v[i];Tree t=trees[k];
    Spray o;
    o.pos=float4(nearSun(treePose(a,t,a.p.xyz,f.eye.w).p,f),1);
    o.uv=a.uv.xy;o.layer=a.n.w;o.leaf=a.p.w<55.5?1.:0.;
    return o;
}
fragment void treeCut(Spray in [[stage_in]],texture2d_array<float> foliage [[texture(18)]]){
    constexpr sampler card(coord::normalized,address::clamp_to_edge,filter::linear,mip_filter::linear);
    if(in.leaf<.5)return;
    float2 px=dfdx(in.uv*512.),py=dfdy(in.uv*512.);
    float cover=foliage.sample(card,in.uv,uint(in.layer+.5)).a*(1.+.22*max(0.f,.5f*log2(max(dot(px,px),dot(py,py)))));
    if(cover<.5)discard_fragment();
}
vertex Interpolants treeVertex(uint i [[vertex_id]],uint k [[instance_id]],device const Vertex *verts [[buffer(0)]],
                               device const Tree *trees [[buffer(1)]],constant Frame &f [[buffer(2)]]){
    Vertex a=verts[i];Tree t=trees[k];
    Grown w=treePose(a,t,a.p.xyz,f.eye.w),was=treePose(a,t,a.p.xyz,f.eye.w-1./60.);
    float3 d=w.p-f.eye.xyz;
    float z=dot(d,f.forward.xyz);
    float2 screen=float2(dot(d,f.right.xyz),dot(d,f.up.xyz)/f.up.w)/f.right.w;
    screen+=z*float2(2,-2)*f.viewport.zw/f.viewport.xy;
    Interpolants o;
    o.pos=float4(screen,nearPlane(f),z);
    o.world=w.p;o.before=was.p;o.normal=float4(w.n,a.n.w);
    // Every tree differs a little in tone, and the shadows between its leaves are cooler.
    float tone=t.look.y*(.86+.28*a.c.w);
    // Gums, peppermints, paperbarks, sheoaks and banksias are olive and greyer than planted exotics;
    // both shares were measured on the reference photographs.
    int species=int(t.look.w)/2;
    bool native=species==1||species==2||(species>5&&species<10)||species==11;
    const bool bloom=fract(t.look.w)>.25;
    float3 season=bloom?a.uv.w>1.5?float3(1.75,.92,7.):float3(.98,1.18,.80):a.p.w<55.5?(native?float3(1.03,.81,.89):float3(.85,.68,.94)):float3(1.);
    o.albedo=float4(tone*season*float3(1.+.05*sin(t.at.x*3.1),1.,1.+.06*sin(t.at.z*2.3)),a.uv.z);
    float layer=a.n.w;
    if(a.p.w<55.5&&bloom&&a.uv.w<1.5)layer+=9.; // a jacaranda in flower: the last spray and clump
    o.uv=a.uv.xy;o.kind=a.p.w;o.code=layer;
    o.wall=float4(t.look.z,a.uv.w>1.5?1.:0.,t.look.x,t.at.w);
    return o;
}
Skin leaves(float3 p,float3 N,float2 uv,int layer,float4 paint,float4 info,float2 at,constant Frame &f,texture2d_array<float> foliage){
    constexpr sampler card(coord::normalized,address::clamp_to_edge,filter::linear,mip_filter::linear,max_anisotropy(2));
    float4 t=foliage.sample(card,uv,uint(layer));
    float2 px=dfdx(uv*512.),py=dfdy(uv*512.);
    // Small mips lose thin leaves, so raise their cover as they shrink.
    float cover=t.a*(1.+.22*max(0.f,.5f*log2(max(dot(px,px),dot(py,py)))));
    float grain=fract(52.9829189*fract(dot(at+float(int(f.eye.w*60.)%16)*5.588238,float2(.06711056,.00583715))));
    float keep=1.;
    float3 view=unit(p-f.eye.xyz);
    if(info.y>.5){
        // A picture card that is seen nearly edge on gives way to the ones that face the viewer.
        keep=smoothstep(.22,.62,abs(dot(unit(N),view)));
        float3 side=unit(cross(float3(0.,1.,0.),view)+float3(1.e-4,0.,0.));
        float2 q=fract(uv*2.)*2.-1.;
        N=abs(N.y)>.5?float3(q.x*.7,.8,q.y*.7):side*q.x*sign(dot(cross(float3(0.,1.,0.),N),side)+1.e-4)*.75-view*.55+float3(0.,.45-q.y*.5,0.);
    }
    if(info.x>=0.){if(grain>info.x*keep)pierce();}
    else if(grain<=1.+info.x||grain>keep)pierce();
    if(cover<.5)pierce();
    float3 c=t.rgb*paint.rgb*mix(.45,.78,paint.w);
    if(info.y>.5)c*=.74; // the picture already holds its own shadows
    // Each card stands for many leaves at many angles, so its shine is spread wide.
    Skin s=plainSkin(max(c,0.),unit(N),info.y>.5?.92:.84);
    s.ao=info.y>.5?.8:paint.w;s.f0=.012;
    return s;
}
// Bark by kind: mottled plane, smooth gum, furrowed, paper, smooth grey, burnt.
Skin barkSkin(float3 P,float3 N,float2 uv,int type,constant Frame &f,texture2d<float> noises){
    float4 a=noises.sample(tiled,uv*float2(.9,.33)),b=noises.sample(tiled,uv*float2(3.7,1.1)),furrow=noises.sample(tiled,uv*float2(4.6,.42));
    float3 c;float rough=.86,relief=.5;float2 g=b.ba*2.-1.;
    if(type==0){
        c=mix(float3(.30,.27,.19),float3(.50,.47,.35),smoothstep(.42,.50,a.r));
        c=mix(c,float3(.17,.155,.11),smoothstep(.58,.64,a.g)*.8);relief=.35;
    }else if(type==1){
        c=mix(float3(.62,.56,.47),float3(.71,.67,.60),a.r);
        c=mix(c,float3(.46,.36,.30),smoothstep(.60,.80,a.g)*.55);
        c*=.90+.14*b.r;relief=.12;rough=.62;
    }else if(type==2){
        float crack=smoothstep(.30,.62,furrow.g);
        c=mix(float3(.055,.043,.034),float3(.20,.158,.122),crack)*(.8+.4*a.r);relief=1.1;g=furrow.ba*2.-1.;
    }else if(type==3){
        float peel=noises.sample(tiled,uv*float2(.7,3.1)).g;
        c=mix(float3(.33,.26,.19),float3(.60,.52,.42),smoothstep(.34,.60,peel))*(.85+.3*b.r);relief=.7;
    }else if(type==4)c=mix(float3(.145,.125,.105),float3(.30,.275,.235),a.r*.7+b.r*.3),relief=.4;
    else c=float3(.020,.018,.017)*(.6+.9*b.g),relief=1.;
    float3 T=unit(cross(float3(0.,1.,.001),N)),B=cross(N,T);
    Skin s=plainSkin(c,unit(N+(T*g.x+B*g.y)*relief*saturate(1.4-distance(P,f.eye.xyz)*.03)),rough);
    s.ao=.75;
    return s;
}
// Tyre smoke, steam and dust: soft balls that thin out towards their edges.
float3 smokeOver(float3 c,float3 d,float dist,constant Frame &f){
    for(int i=0;i<8;i++){
        float4 q=f.puffs[i];
        if(q.w<=0.)continue;
        float r=floor(q.w)/64.,dense=fract(q.w);
        float3 o=q.xyz-f.eye.xyz;
        float along=dot(o,d),miss=dot(o,o)-along*along;
        if(miss>r*r)continue;
        float reach=sqrt(r*r-miss),from=max(along-reach,0.f),to=min(along+reach,dist);
        if(to<=from)continue;
        float3 at=f.eye.xyz+d*(from+to)*.5;
        float curl=noise(at.xz*2.1+at.y*float2(1.7,-1.1)+float(i)*7.3)*.65+noise(at.xz*6.3-at.y*float2(2.9,3.7))*.35;
        // Ragged, feathered edges, or a dense puff would show its sphere.
        float edge=saturate(1.-miss/(r*r)*(.70+.62*curl));
        float a=.82*(1.-exp(-dense*3.6*(to-from)/(2.*r)*edge*edge*edge*(.25+1.5*curl)));
        float3 light=irradiance(float3(0.,1.,0.),f)*.8+sunWhite(f)*f.sun.w*.30+float3(.020,.016,.012)*f.beam.w;
        c=mix(c,light*.60,a);
    }
    return c;
}
// People ------------------------------------------------------------------------------------------
// Figures bend with four joints per vertex. rows holds three lines of a matrix for each joint.
struct Someone {float4 place,look,was;}; // feet and heading; figure, first row, lean, random number and height; last frame's feet
Posed bodyPose(Vertex a,Someone who,device const float4 *rows){
    int first=int(who.look.y+.5);
    int pair0=int(a.uv.z+.5),pair1=int(a.uv.w+.5);
    int joints[4]={pair0%32,pair0/32,pair1%32,pair1/32};
    float weights[4]={a.c.x,a.c.y,a.c.z,a.c.w};
    float4 p=float4(a.p.xyz,1.);
    float3 q=float3(0.),n=float3(0.);
    for(int i=0;i<4;i++){
        if(weights[i]<=0.)continue;
        int k=first+joints[i]*3;
        float4 r0=rows[k],r1=rows[k+1],r2=rows[k+2];
        q+=weights[i]*float3(dot(r0,p),dot(r1,p),dot(r2,p));
        n+=weights[i]*float3(dot(r0.xyz,a.n.xyz),dot(r1.xyz,a.n.xyz),dot(r2.xyz,a.n.xyz));
    }
    q*=fract(who.look.w)*2.;
    // Somebody who has fallen lies on their back.
    float t=who.look.z*1.5,s=sin(t),c=cos(t);
    q=float3(q.x,q.y*c-q.z*s+.14*who.look.z,q.y*s+q.z*c);n=float3(n.x,n.y*c-n.z*s,n.y*s+n.z*c);
    s=sin(who.was.w);c=cos(who.was.w);
    Posed r;
    r.before=who.was.xyz+float3(q.x*c-q.z*s,q.y,q.x*s+q.z*c);
    s=sin(who.place.w);c=cos(who.place.w);
    r.p=who.place.xyz+float3(q.x*c-q.z*s,q.y,q.x*s+q.z*c);
    r.n=unit(float3(n.x*c-n.z*s,n.y,n.x*s+n.z*c));
    return r;
}
vertex float4 personLight(uint i [[vertex_id]],uint k [[instance_id]],device const Vertex *v [[buffer(0)]],
                          device const Someone *people [[buffer(1)]],constant Frame &f [[buffer(2)]],device const float4 *rows [[buffer(3)]]){
    return float4(sunCoord(bodyPose(v[i],people[k],rows).p,f),1);
}
vertex float4 personNear(uint i [[vertex_id]],uint k [[instance_id]],device const Vertex *v [[buffer(0)]],
                         device const Someone *people [[buffer(1)]],constant Frame &f [[buffer(2)]],device const float4 *rows [[buffer(3)]]){
    return float4(nearSun(bodyPose(v[i],people[k],rows).p,f),1);
}
vertex Interpolants personVertex(uint i [[vertex_id]],uint k [[instance_id]],device const Vertex *verts [[buffer(0)]],
                                 device const Someone *people [[buffer(1)]],constant Frame &f [[buffer(2)]],device const float4 *rows [[buffer(3)]]){
    Vertex a=verts[i];
    Posed w=bodyPose(a,people[k],rows);
    float3 d=w.p-f.eye.xyz;
    float z=dot(d,f.forward.xyz);
    float2 screen=float2(dot(d,f.right.xyz),dot(d,f.up.xyz)/f.up.w)/f.right.w;
    screen+=z*float2(2,-2)*f.viewport.zw/f.viewport.xy;
    Interpolants o;
    o.pos=float4(screen,nearPlane(f),z);
    o.world=w.p;o.before=w.before;o.normal=float4(w.n,a.n.w);
    o.albedo=float4(a.p.xyz,0.);
    o.uv=a.uv.xy;o.kind=60.;o.code=a.n.w;
    o.wall=float4(people[k].look.x,floor(people[k].look.w)/999.,0.,0.);
    return o;
}
// Skin, hair and cloth from the figure's page. Clothes shift in hue and tone from person to person.
Skin person(float3 N,float2 uv,float part,float4 info,float height,texture2d_array<float> pages,texture2d_array<float> cuts){
    constexpr sampler page(coord::normalized,address::clamp_to_edge,filter::linear,mip_filter::linear,max_anisotropy(4));
    uint who=uint(info.x+.5);
    float3 c=pages.sample(page,uv,who).rgb;
    if(part>1.5){
        float2 cut=float2((uv.x*1152.-768.)/384.,(uv.y*768.-384.)/384.);
        if(cuts.sample(page,cut,who).r<.42)pierce();
    }
    if(part<.5){
        float3 s=pow(max(c,1.e-4),float3(1./2.2));
        float light=dot(s,float3(.3,.59,.11));
        float3 t=s/max(light,.05);
        // Bare skin keeps its colour: warm, red over green over blue in fixed proportion.
        float skin=(1.-smoothstep(.10,.24,distance(t,float3(1.34,.93,.67))))*step(.18,light);
        float a=(info.y-.5)*2.2,x=t.x-1.,y=(t.y-1.)*1.2,z=t.z-1.;
        float ca=cos(a),sa=sin(a);
        float3 k=float3(.57735),v=float3(x,y,z);
        v=v*ca+cross(k,v)*sa+k*dot(k,v)*(1.-ca);
        float tone=mix(.62,1.18,fract(info.y*7.31));
        float3 cloth=max(float3(1.)+v*.82,0.)*light*tone;
        s=mix(cloth,s,skin);
        c=pow(max(s,0.),float3(2.2));
    }
    Skin o=plainSkin(c*.92,N,part<.5?.78:.55);
    o.f0=part>1.5?.03:.04;
    o.ao=mix(.55,1.,smoothstep(0.,.35,height));
    return o;
}
Skin bulb(float3 N,float lit,float3 tint,constant Frame &f){
    float night=f.live.x<.5?f.forward.w:f.beam.w;
    Skin s=plainSkin(tint*tint*.10+.02,N,.10);
    s.f0=.06;s.emit=tint*tint*lit*mix(4.5,1.6,night);
    return s;
}
// What the glass of a vehicle shows: a shallow cabin with seats, whoever sits in them, and daylight
// through the far windows. Positions and rays are in the vehicle's frame (+x right, -z forward).
struct Cab {float half_,floor_,belt,roof,front,back,seat;};
Cab cabOf(int model){
    Cab c;
    if(model==0){c.half_=.72;c.floor_=.45;c.belt=.88;c.roof=1.36;c.front=-.92;c.back=1.25;c.seat=.30;}
    else if(model==1){c.half_=.75;c.floor_=.55;c.belt=.98;c.roof=1.56;c.front=-.92;c.back=1.50;c.seat=.30;}
    else if(model==2){c.half_=.74;c.floor_=.45;c.belt=.88;c.roof=1.43;c.front=-.92;c.back=1.62;c.seat=.30;}
    else if(model==3){c.half_=.76;c.floor_=.65;c.belt=1.10;c.roof=1.74;c.front=-.98;c.back=1.02;c.seat=.30;}
    else if(model==4){c.half_=.84;c.floor_=.70;c.belt=1.17;c.roof=1.88;c.front=-1.75;c.back=-.25;c.seat=-.72;}
    else{c.half_=1.0;c.floor_=1.0;c.belt=1.45;c.roof=2.38;c.front=-3.9;c.back=-2.42;c.seat=-2.82;}
    return c;
}
float3 carCabin(float3 p,float3 r,int model,float seed,bool driven,float3 inside,float3 outside){
    Cab b=cabOf(model);
    float3 lo=float3(-b.half_,b.floor_,b.front),hi=float3(b.half_,b.roof,b.back);
    float3 to=(select(lo,hi,r>0.)-p)/select(max(r,1.e-4f),min(r,-1.e-4f),r<0.);
    float t=max(0.f,min(to.x,min(to.y,to.z)));
    float3 q=p+r*t;
    // The far windows, between the belt line and the roof, less the pillars.
    float open=smoothstep(b.belt-.02,b.belt+.03,q.y)*(1.-smoothstep(b.roof-.10,b.roof-.05,q.y));
    if(t==to.x)open*=smoothstep(.030,.055,abs(q.z-(b.seat-.03)))*(1.-smoothstep(b.back-.34,b.back-.22,q.z));
    else if(t!=to.z)open=0.;
    float3 c=mix(inside*float3(.045,.046,.050),outside*.27,open);
    float3 cloth=inside*mix(float3(.040,.042,.046),float3(.16,.14,.11),step(.7,fract(seed*7.3)));
    for(int i=0;i<4;i++){
        float side=i%2==0?.37:-.37,row=i<2?b.seat:b.seat+.86;
        if(i>=2&&b.back<b.seat+.9)break;
        float seat=max(seatOcclusion(p,r,float3(side,b.belt-.05,row),float3(.24,.30,.10)),seatOcclusion(p,r,float3(side,b.belt+.30,row+.02),float3(.13,.10,.07)));
        c=mix(c,cloth,seat*step(0.,dot(float3(side,b.belt,row)-p,r)));
        float who=fract(seed*13.7+float(i)*.379);
        if(driven&&(i==0||who<(i==1?.34:.12))){
            float3 h=hash32(float2(seed*311.,float(i)*3.1)),shirt=mix(float3(dot(h,float3(.333))),h,.35)*.40+.03,skin=mix(float3(.36,.21,.14),float3(.10,.055,.035),fract(who*5.3));
            float body=seatOcclusion(p,r,float3(side,b.belt-.06,row-.13),float3(.21,.27,.12));
            float head=seatOcclusion(p,r,float3(side,b.belt+.29,row-.15),float3(.085,.125,.10));
            c=mix(c,inside*shirt*.5,body);c=mix(c,inside*skin*.8,head);
        }
    }
    return c;
}
float3 busCabin(float3 p,float3 r,float nose,float seed,bool lit,float3 inside,float3 outside,float3 lamp){
    float3 lo=float3(-1.20,.42,nose+.30),hi=float3(1.20,2.45,nose+20.);
    float3 to=(select(lo,hi,r>0.)-p)/select(max(r,1.e-4f),min(r,-1.e-4f),r<0.);
    float t=max(0.f,min(to.x,min(to.y,to.z)));
    float3 q=p+r*t,light=inside+(lit?lamp:float3(0.)),c;
    float post=smoothstep(.02,.045,abs(fract((q.z-nose-1.62)/1.47+.5)-.5)*1.47);
    if(t==to.y)c=r.y>0.?light*.55+(lit?lamp*3.*(1.-smoothstep(.05,.09,abs(abs(q.x)-.62))):float3(0.)):light*.10;
    else if(t==to.x)c=q.y>1.27?outside*.24*post+light*.04:light*.30;
    else c=light*.16;
    // Rows of seats on both sides of the aisle, some of them taken.
    for(int i=0;i<2;i++){
        float x=(r.x>0.?-1.:1.)*(i==0?.80:-.80);
        x=i==0?(p.x>0.?-.80:.80):(p.x>0.?.80:-.80);
        float s=(x-p.x)/(abs(r.x)<1.e-3?1.e-3:r.x);
        if(s<0.||s>t)continue;
        float3 a=p+r*s;
        float row=(a.z-nose-1.9)/.80,id=floor(row),dz=(row-id-.5)*.80;
        if(id<0.||id>13.)continue;
        float3 h=hash32(float2(id*3.1+x*7.,seed*531.));
        float back=step(abs(dz-.22),.05)*step(a.y,1.30);
        float bench=step(abs(dz),.24)*step(a.y,.88);
        c=mix(c,light*float3(.03,.13,.09),max(back,bench));
        if(h.x<.42){
            float head=1.-smoothstep(.095,.105,length((float2(dz-.08,a.y-1.47))*float2(1.,.82)));
            float body=1.-smoothstep(.20,.22,length((float2(dz-.10,a.y-1.08))*float2(1.15,.72)));
            c=mix(c,light*(mix(float3(h.y),h,.3)*.30+.03),body);c=mix(c,light*mix(float3(.34,.20,.13),float3(.10,.055,.035),h.z),head);
        }
    }
    // Yellow stanchions down the aisle.
    float s=(-p.x)/(abs(r.x)<1.e-3?1.e-3:r.x);
    if(s>0.&&s<t){float3 a=p+r*s;float d=abs(fract((a.z-nose-1.95)/1.6+.5)-.5)*1.6;c=mix(c,light*float3(.75,.42,.03),1.-smoothstep(.016,.026,d));}
    // The driver sits high on the right, behind the windscreen.
    float body=seatOcclusion(p,r,float3(.72,1.52,nose+1.15),float3(.25,.36,.17)),head=seatOcclusion(p,r,float3(.72,1.98,nose+1.10),float3(.09,.13,.11));
    c=mix(c,light*float3(.05,.07,.11),body);c=mix(c,light*float3(.26,.16,.11),head);
    return c;
}
Skin cabinGlass(float3 N,float3 at,float3 ray,float4 info,constant Frame &f){
    int model=int(info.x+.5),flags=int(info.z+.5);
    float3 r=unit(ray),up=irradiance(float3(0.,1.,0.),f),beam=sunWhite(f)*max(f.sun.y,0.f)*f.sun.w;
    float night=f.live.x<.5?f.forward.w:f.beam.w;
    float3 street=(up+beam)*.17,sky=up*1.35;
    float3 outside=mix(street,sky,smoothstep(-.02,.30,r.y))+float3(1.,.72,.42)*night*.03;
    float3 inside=up*.27+beam*.13+float3(.010,.009,.008)*night;
    Skin s=plainSkin(float3(0.),N,.03);
    s.f0=.05;
    float3 c;float tint=.80;
    if(model>=6){
        c=busCabin(at,r,info.w,info.y,(flags&64)!=0,inside,outside,float3(1.,.95,.86)*mix(.30,.62,night));
        tint=model==6?.55:.75;
    }else{
        c=carCabin(at,r,model,info.y,(flags&32)!=0,inside,outside);
        tint=mix(.74,.34,smoothstep(.26,.40,at.z));
    }
    s.emit=c*tint;
    return s;
}
