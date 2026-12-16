#include <metal_stdlib>
#include <metal_raytracing>
using namespace metal;
using namespace raytracing;
constant float pi=3.14159265;
struct Frame {
    float4 eye,right,up,forward,sun,lightX,lightY,viewport,settings;
    float4 wake[64];
    float4 driveInfo, cars[24];
    float4 driver, controls, instruments, lamps[12], roots[24];
    float4 signals;
};
struct Vertex {float4 p,n,uv,c;};
struct Instance {float4 pos,tint;};
struct Interpolants {
    float4 pos [[position]];
    float3 world;
    float4 normal;
    float4 albedo;
    float2 uv;
    float kind [[flat]];
};
struct Surface {
    half4 base [[color(0)]];
    half4 normal [[color(1)]];
};
float hash21(float2 p){
    float3 h=fract(p.xyx*float3(.1031,.1030,.0973));
    h+=dot(h,h.yzx+33.33);
    return fract((h.x+h.y)*h.z);
}
float noise(float2 p){
    float2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);
    return mix(mix(hash21(i),hash21(i+float2(1,0)),f.x),mix(hash21(i+float2(0,1)),hash21(i+1.),f.x),f.y);
}
float sq(float a){return a*a;}
float pow5(float a){float b=a*a;return b*b*a;}
float3 unit(float3 v){return v*rsqrt(max(1.e-12f,dot(v,v)));}
float3 sunCoord(float3 p,constant Frame &f){
    p-=f.driveInfo.x>1.?float3(f.driver.x, f.driver.y+32., f.driver.z):f.driveInfo.x>0.?float3(580,30,-50):float3(0,90,200);
    return float3(dot(p,f.lightX.xyz)/f.lightX.w,dot(p,f.lightY.xyz)/f.lightY.w,.5+dot(p,f.sun.xyz)/26000.);
}
float3 transform(float3 p,float angle){
    float s=sin(angle),c=cos(angle);
    return float3(c*p.x-s*p.z,p.y,s*p.x+c*p.z);
}
// The wheel hubs are encoded in the car template's UV channels. Roll
// about the local axle before rotating the whole vehicle to its heading.
void rollWheel(thread Vertex &a,constant Frame &f){
    if(a.uv.z>-101. || a.uv.x<=0.)return;
    float4 car=f.cars[int(-101.-a.uv.z)];
    float angle=sign(car.w)*(-car.x)*1.073/(a.uv.x-2.46);
    float2 v=a.p.yz-a.uv.xy,n=a.n.yz;
    float s=sin(angle),c=cos(angle);
    a.p.yz=a.uv.xy+c*v+s*float2(-v.y,v.x);
    a.n.yz=c*n+s*float2(-n.y,n.x);
}
float2 spin(float2 v,float angle){
    return v*cos(angle)+float2(-v.y,v.x)*sin(angle);
}
// Negative instance scale selects the live fleet. Part numbers on the
// interior mesh select the steering column and the two instrument needles.
void localPose(thread Vertex &a,thread Instance &obj,constant Frame &f){
    if(obj.pos.w<0.){
        if(a.uv.x>0.){
            float angle=-obj.tint.y/(a.uv.x-2.46);
            a.p.yz=a.uv.xy+spin(a.p.yz-a.uv.xy,angle);
            a.n.yz=spin(a.n.yz,angle);
            if(a.uv.y<0.){
                float2 pivot=float2(sign(a.p.x)*(a.uv.x-2.46+.469),a.uv.y);
                a.p.xz=pivot+spin(a.p.xz-pivot,obj.tint.z);
                a.n.xz=spin(a.n.xz,obj.tint.z);
            }
        }
        if(obj.pos.w< -2.5 && a.p.w==14.)a.n.w=0.;
        else if(a.p.w==14. && a.c.r>a.c.g*2.){
            float braking=obj.pos.w< -1.5?f.controls.w:float(obj.pos.w< -1.);
            a.n.w*=1.+4.*braking;
        }
        a.p.y-=2.46;
        a.p.yz=spin(a.p.yz,obj.tint.w);
        a.n.yz=spin(a.n.yz,obj.tint.w);
        obj.tint.yzw=1.;
        obj.pos.w=1.;
    }else if(a.uv.z==-50.){
        float part=a.uv.w;
        if(part>0.){
            float2 pivot=float2(.308,1.);
            float angle=-f.controls.x*11.;
            if(part>1.){
                pivot=float2(part==2.?.207:.409,.958);
                float t=part==3.?f.instruments.y:f.instruments.x;
                angle=(.5-saturate(t))*4.3633;
            }
            a.p.xy=pivot+spin(a.p.xy-pivot,angle);
            a.n.xy=spin(a.n.xy,angle);
            if(part==1.){
                // The wheel turns about a raked steering column. Gauge needles
                // use independent axes on the instrument panel behind it.
                float2 hub=float2(1.,-.116);
                a.p.yz=hub+spin(a.p.yz-hub,-.265);
                a.n.yz=spin(a.n.yz,-.265);
            }
        }
        a.p.yz=spin(a.p.yz,f.controls.z);
        a.n.yz=spin(a.n.yz,f.controls.z);
        obj.pos=float4(f.driver.xyz,1.);
        obj.tint=float4(f.driver.w,1.,1.,1.);
        a.uv.zw=0.;
    }else rollWheel(a,f);
}
float3 worldPoint(Vertex a,Instance obj,constant Frame &f){
    float time=f.eye.w;
    if(a.uv.z<=-101.) {
        float4 car=f.cars[int(-101.-a.uv.z)];
        float2 q=a.p.xz;
        float2 xz=car.xy+q*car.z+float2(-q.y,q.x)*car.w;
        return float3(xz.x,a.p.y,xz.y);
    }
    float3 p=transform(a.p.xyz,obj.tint.x)*obj.pos.w+obj.pos.xyz;
    if(a.c.w>1000.){
        // Each instance wraps at the edge of the Narrows deck as a whole car.
        float z0=a.c.w-1000.;
        float z1=200.+340.*fract((z0-200.+time*a.uv.w)/340.);
        float2 u=(float2(z0,z1)-189.)/359.;
        p.xz+=a.uv.zw*((z1-z0)/a.uv.w);
        p.y+=18.4*(u.y*(1.-u.y)-u.x*(1.-u.x));
    }else if(any(a.uv.zw!=0)){
        float elapsed=f.driveInfo.x>1.?40.-abs(fmod(time,80.)-40.):time;
        p+=float3(a.uv.z,a.c.w,a.uv.w)*elapsed;
    }
    if(a.p.w==6. && a.n.w>0.)p.x+=a.n.w*.045*sin(time*1.9+dot(p,float3(.19,.5,.1)));
    return p;
}
vertex float4 lightVertex(uint i [[vertex_id]],uint k [[instance_id]],device const Vertex *v [[buffer(0)]],
                          device const Instance *instances [[buffer(1)]],constant Frame &f [[buffer(2)]]){
    Vertex a=v[i]; Instance inst=instances[k]; localPose(a,inst,f);
    return float4(sunCoord(worldPoint(a,inst,f),f),1);
}
// The steering column is close to the driver's eyes, especially when
// looking sideways. Use the same reverse-Z scale for reconstruction.
float nearPlane(constant Frame &f){
    if(f.driveInfo.x<1.5)return .5;
    if(f.driveInfo.z>0.)return .08;
    // Keep nearby poles behind the camera when orbiting at the kerb.
    float back=distance(f.eye.xz,f.driver.xz);
    return back>8.5?.5:clamp(back-3.1,.5,3.7);
}
vertex Interpolants mainVertex(uint i [[vertex_id]],uint k [[instance_id]],device const Vertex *verts [[buffer(0)]],
                               device const Instance *instances [[buffer(1)]],constant Frame &f [[buffer(2)]]){
    Vertex a=verts[i];Instance inst=instances[k];
    localPose(a,inst,f);
    float3 p=worldPoint(a,inst,f);
    if(a.uv.z<=-101.){
        float4 car=f.cars[int(-101.-a.uv.z)];
        a.n.xz=a.n.xz*car.z+float2(-a.n.z,a.n.x)*car.w;
    }
    float3 d=p-f.eye.xyz;
    float z=dot(d,f.forward.xyz);
    float2 screen=float2(dot(d,f.right.xyz),dot(d,f.up.xyz)/f.up.w)/f.right.w;
    screen+=z*float2(2,-2)*f.viewport.zw/f.viewport.xy;
    Interpolants o;
    o.pos=float4(screen,nearPlane(f),z);
    o.world=p;o.normal=float4(transform(a.n.xyz,inst.tint.x),a.n.w);
    o.albedo=float4(a.c.xyz*inst.tint.yzw,a.c.w);
    if(a.p.w==3. && a.n.w>=40. && a.uv.x<0.){
        // Carry the eye ray in vehicle space through the window. Live
        // instances and the scripted Riverside shot encode yaw differently.
        float3 ray=transform(d,-inst.tint.x);
        if(a.uv.z<=-101.){
            float2 cs=f.cars[int(-101.-a.uv.z)].zw;
            ray.xz=d.xz*cs.x+float2(d.z,-d.x)*cs.y;
        }else if(instances[k].pos.w<0.){
            ray.yz=spin(ray.yz,-instances[k].tint.w);
        }
        o.albedo.xyz=ray;
    }
    o.uv=a.uv.xy;o.kind=a.p.w;
    return o;
}
float lineAA(float x,float width,float pixel){
    float dx=abs(fract(x+.5)-.5);
    float fine=1.-smoothstep(width-pixel*.45,width+pixel*.45,dx);
    return mix(fine,min(1.,2.*width),smoothstep(.28,.9,pixel));
}
float3 pavement(float2 q,float2 pixel,float3 base){
    // Sandstone flags with staggered joints, bevels and exposed aggregate.
    float2 tile=q/float2(.61,.409),fw=pixel/float2(.61,.409);
    tile.x+=floor(tile.y)*.5;
    float grout=max(lineAA(tile.x,.005,fw.x),lineAA(tile.y,.007,fw.y));
    float lip=max(lineAA(tile.x-.009,.005,fw.x),lineAA(tile.y-.012,.006,fw.y));
    float stain=.15*noise(q*.77)+.08*noise(q*3.)+.25*noise(q*69.);
    float tone=hash21(floor(tile));
    return base*(.66+stain+.18*tone-.61*grout+.18*lip);
}
float3 masonry(float2 uv,float2 pixel,float3 base){
    float2 size=float2(.243,.086);
    float2 b=uv/size;
    b.x+=.5*floor(b.y);
    float joint=max(lineAA(b.x,.019,pixel.x/size.x),lineAA(b.y,.054,pixel.y/size.y));
    float grain=.68+.39*hash21(floor(b))+.18*noise(uv*65.);
    return mix(base*grain,float3(.46,.397,.305),.59*joint);
}
// A continuous material across the mapped terrain and the modelled verge.
// Mix two differently scaled samples so bare spots don't repeat along a kerb.
float3 parkGrass(float2 p,thread float3 &n,texture2d<float> turf,texture2d<float> turfNormal){
    constexpr sampler lawn(coord::normalized,address::repeat,filter::linear,mip_filter::linear,max_anisotropy(4));
    float2 q=spin(p,-.37);
    float dry=.48*noise(q*.083)+.32*noise(p*.56)+.20*noise(q*1.9);
    float3 fine=turf.sample(lawn,q/2.51).rgb;
    float3 coarse=turf.sample(lawn,float2(-p.y,p.x)/8.36).rgb;
    float2 blade=turfNormal.sample(lawn,q/2.51).rg*2.-1.;
    n=unit(float3(0,1,0)+float3(spin(blade*float2(1.,-1.),.37),0.).xzy*.65);
    float3 fibres=mix(fine,coarse,.34);
    float moisture=1.-smoothstep(.36,.73,dry+.31*(fibres.r-fibres.g));
    float3 pigment=mix(float3(.192,.173,.061),float3(.087,.151,.039),moisture);
    float cut=sin(q.y*2.7+.5*noise(q*.4));
    return pigment*clamp(.17+fibres.g*6.5+fibres.r*.8,.32,2.1)*(1.+.031*cut);
}
// Pigmented bitumen, with pale aggregate breaking through the oxidised binder.
// Use the same mips for the narrow red shoulder and the wider shared path.
float3 redPath(float2 p,thread float3 &n,texture2d<float> stone,texture2d<float> bump,
               texture2d<float> seams,float3 base){
    constexpr sampler path(coord::normalized,address::repeat,filter::linear,mip_filter::linear,max_anisotropy(4));
    float2 st=spin(p,.43)/1.69;
    // Split the fine and broad detail between two independent orientations.
    float2 broad=spin(p,-.94)/3.97+.32;
    float gravel=.57*stone.sample(path,st).g+.43*stone.sample(path,broad).g;
    float2 slope=spin(bump.sample(path,st).rg*2.-1.,-.43);
    float binder=seams.sample(path,spin(p,.71)/18.).r;
    float fade=.47*noise(p*.23)+.33*noise(p*.87)+.20*noise(p*3.2);
    float3 oxide=mix(base,float3(.136,.081,.068),.82);
    float3 hue=mix(oxide,float3(.194,.123,.103),smoothstep(.37,.82,fade)*.69);
    float2 mottling=spin(bump.sample(path,broad).rg*2.-1.,.94);
    slope=mix(slope,mottling,.35);
    n=unit(float3(0,1,0)+float3(slope.x,0.,-slope.y)*.21);
    return hue*clamp(.28+gravel*4.33+binder*1.1+.41*fade,.38,1.81)+
           float3(.12,.11,.098)*smoothstep(.135,.31,gravel);
}
// The deferred pass has one surface per pixel. Look through the laminated
// glass into a shallow cabin volume before applying exterior reflections.
// Distances in this function are car-local metres, with +Z towards the boot.
float seatOcclusion(float3 p,float3 ray,float3 centre,float3 size){
    float3 d=ray/size, q=(p-centre)/size;
    q+=d*max(0.,-dot(q,d)/max(dot(d,d),1.e-6));
    return 1.-smoothstep(.76,1.17,dot(q,q));
}
float3 throughWindow(float3 p,float3 ray,float model){
    float high=abs(model-41.)<.5?.126:0.;
    float roof=1.34+high;
    // Test the sightline against the opposite window, roof and belt.
    float3 bound=select(float3(-.75,.85,-.80),float3(.75,roof,1.22),ray>0.);
    float3 exitDistance=(bound-p)*sign(ray)/max(abs(ray),.001);
    float3 farPane=p+ray*max(0.,min(exitDistance.x,exitDistance.z));
    float y=farPane.y-.06*max(farPane.z,0.);
    float opening=smoothstep(.83,.97,y)*(1.-smoothstep(roof-.085,roof+.008,y));
    opening*=.18+.82*smoothstep(.036,.066,abs(farPane.z-.25));
    float seat=0.;
    for(int i=0;i<2;i++){
        float side=i==0?-.385:.385;
        seat=max(seat,seatOcclusion(p,ray,float3(side,.857,.16),float3(.242,.233,.119)));
        seat=max(seat,seatOcclusion(p,ray,float3(side,1.136+high*.42,.166),float3(.156,.128,.092)));
        seat=max(seat,seatOcclusion(p,ray,float3(side,1.062+high*.42,.97),float3(.165,.132,.085)));
    }
    float sky=opening*(1.-.96*seat);
    float tint=mix(1.,.36,smoothstep(.22,.32,p.z));
    return float3(.006,.010,.015)+float3(.104,.144,.163)*sky*tint;
}
fragment Surface materials(Interpolants in [[stage_in]],texture2d<float> map [[texture(0)]],texture2d<float> cover [[texture(1)]],
                           texture2d<float> aggregate [[texture(2)]],texture2d<float> relief [[texture(3)]],
                           texture2d<float> cracks [[texture(4)]],texture2d<float> turf [[texture(5)]],
                           texture2d<float> turfNormal [[texture(6)]],constant Frame &f [[buffer(2)]]){
    constexpr sampler asphalt(coord::normalized,address::repeat,filter::linear,mip_filter::linear,max_anisotropy(4));
    float3 N=unit(in.normal.xyz),p=in.world;
    float3 paint=in.albedo.rgb;
    float3 c=pow(max(paint,0.),float3(2.15));
    float2 uv=in.uv;
    float param=in.normal.w,aux=in.albedo.w;
    float night=f.forward.w;
    float glass=0.,emission=0.;
    int m=int(in.kind+.5);
    float2 pixel=max(float2(.0005),fwidth(uv));
    float footprint=max(.01,fwidth(p.x)+fwidth(p.z)+fwidth(p.y));
    float2 seed=p.xz+float2(.7,-.43)*p.y;
    if(m==1||m==2){
        float2 unitSize=float2(aux>.2?aux:(m==1?1.55:3.45),param>.5?param:3.45);
        float2 cell=uv/unitSize,fw=pixel/unitSize;
        float2 id=floor(cell);
        float2 local=fract(cell);
        float building=hash21(floor(paint.rg*125.)+floor(N.xz*10.));
        float pane=hash21(id+floor(building*137.));
        float suite=hash21(float2(floor(cell.x*.22),floor(cell.y))+building*53.);
        float level=hash21(float2(floor(cell.y),floor(building*140.)));
        float resolvable=1.-smoothstep(.18,1.,max(fw.x,fw.y));
        float strips=lineAA(cell.x,.018,fw.x);
        float lintel=lineAA(cell.y,.028,fw.y);
        float spandrel=lineAA(cell.y-.025,.09+.064*building,fw.y);
        float blinds=smoothstep(.1,.86,suite*.68+pane*.32);
        float3 glassTint=float3(.046,.087,.118);
        if(m==1){
            float3 panel=c*(.65+.7*level);
            float3 frame=mix(float3(.032,.041,.049),float3(.38,.4,.39),building*building);
            float3 interior=c*(.16+.31*blinds+.09*level)+float3(.011,.014,.015);
            interior+=float3(.10,.087,.061)*step(.71,pane)*step(.66,local.y)*resolvable;
            c=mix(interior,panel*.7,spandrel);
            c=mix(c,frame,max(strips,lintel));
            glass=(.48+resolvable*(pane-.5)*.19+.10*level)*(1.-.8*max(strips,lintel))*(1.-.45*spandrel);
        }else{
            float mullion=lineAA(cell.x-.5,.011,fw.x);
            float window=(1.-lineAA(cell.x,.168+.056*building,fw.x))*(1.-lineAA(cell.y-.045,.186,fw.y));
            c*=.77+.23*smoothstep(.14,.23,local.y);
            if(f.driveInfo.x>1. && building<.42 && footprint<.25){
                float3 brick=masonry(uv,pixel,c);
                c=mix(brick,c,smoothstep(.09,.25,footprint));
            }
            c=mix(c,glassTint*(.24+.8*blinds),window);
            c=mix(c,c*.4,mullion*window);
            glass=window*.48;
        }
        float inhabited=smoothstep(.60,.85,.59*suite+.23*pane+.18*level);
        float officeLight=.22+.78*smoothstep(.29,.41,local.y)*(1.-smoothstep(.81,.91,local.y));
        inhabited*=mix(.66,officeLight,resolvable);
        emission=glass*inhabited*(.015+1.28*night*night)*mix(.35,1.62,pane);
        if(f.driveInfo.x>0.) emission+=.44*glass*inhabited*step(.58,suite)*pane;
        N=unit(N+float3(pane-.5,level-.5,suite-.5)*.012*resolvable);
    }else if(m==3){
        if(param>=40. && uv.x<0.){
            bool rearPane=param>42.5;
            c=throughWindow(float3(uv.x+2.,uv.y,aux),unit(paint),rearPane?param-3.:param);
            glass=.29-.087*smoothstep(.22,.32,aux);
            if(rearPane){
                float y=aux*12.;
                float wire=lineAA(y,.016,max(fwidth(y),.001));
                glass*=1.-.36*wire;
                c=mix(c,float3(.058,.029,.014),wire*.64);
            }
        }else{glass=.7;c*=.25;}
    }
    else if(m==4){
        float2 q=p.xz;
        float stain=noise(q*.12)*.16+noise(q*1.17)*.12;
        c*=.72+stain+.17*noise(q*.03);
        c*=1.-.11*lineAA(q.x*.5,.02,footprint*.31);
        c*=1.-.09*lineAA(q.y*.25,.01,footprint*.2);
    }else if(m==5){
        constexpr sampler groundSampler(coord::normalized,address::clamp_to_edge,filter::linear,mip_filter::linear,max_anisotropy(4));
        c*=map.sample(groundSampler,uv).xyz;
        float2 district=(p.xz+float2(2400.,2600.))/4800.;
        if(f.driveInfo.x>1. && all(district>=0.) && all(district<1.)){
            constexpr sampler pointSample(coord::normalized,address::clamp_to_edge,filter::nearest);
            int tag=int(cover.sample(pointSample,district).x*255.+.5);
            float grit=noise(p.xz*62.)-.5, patches=noise(p.xz*.68);
            float2 q=float2(dot(p.xz,float2(.93,.368)),dot(p.xz,float2(-.368,.93)));
            float3 surface;
            if(tag==2 || tag==3 || tag==9){
                surface=parkGrass(p.xz,N,turf,turfNormal);
                if(tag==3)surface*=.52;
                if(tag==9)surface=mix(surface,c,.56);
            }else if(tag==6){
                surface=redPath(p.xz,N,aggregate,relief,cracks,float3(.245,.058,.032));
            }else if(tag==4||tag==8){
                surface=float3(.073,.075,.079)*(.83+.48*grit+.34*patches);
            }else if(tag==7){
                surface=float3(.288,.201,.129)*(.62+.63*patches+.35*grit+.12*noise(q*4.));
            }else{
                float3 stone=tag==5?float3(.37,.334,.262):float3(.242,.227,.196);
                if(tag==10)stone*=.61;
                surface=pavement(q,float2(footprint*.42),stone);
            }
            c=mix(surface,c,smoothstep(80.,230.,distance(f.eye.xz,p.xz)));
        }else if(f.driveInfo.x>0. && p.x>286. && p.x<908. && p.y<3.2) {
            float verge=p.z-.39*p.x+273.;
            if(verge>5. && verge<30.) {
                float turf=.5*noise(p.xz*56.)+.36*noise(p.xz*6.)+.14*noise(p.xz*.37);
                c=mix(c,float3(.082,.105,.038)*(.38+1.24*turf),smoothstep(6.,9.,verge)*(1.-smoothstep(19.,26.,verge)));
            }
        }
        c*=.89+.15*noise(p.xz*.22)+.11*noise(p.xz*2.1);
    }else if(m==6){
        float detail=noise(seed*2.4)*.65+noise(seed*6.)*.35;
        if(f.driveInfo.x>0. && param>.1){
            float lace=noise(seed*11.7)*.37+noise((p.xy+p.z*float2(.47,.18))*23.9)*.22+.41*detail;
            float cutoff=param>1.2?.55:(param>.98?.30:.465);
            if(lace<cutoff)discard_fragment();
            c*=.56+1.15*lace;
            c+=float3(.02,.013,.003)*saturate(dot(unit(p-f.eye.xyz),f.sun.xyz));
        }else if(param>.1&&footprint<.55){
            if(param>1.2&&detail<.41)discard_fragment();
            if(detail<.36&&abs(dot(N,unit(p-f.eye.xyz)))<.75)discard_fragment();
        }
        c*=mix(.47,1.48,detail)*(.82+.36*noise(seed*.61));
        N=unit(N+float3(detail-.5,.16,noise(seed*1.6)-.5)*.86);
    }else if(m==42){
        // The driver, traffic and all heads share the CPU signal plan.
        // Signed lens codes group each green/amber/red triplet by approach.
        int code=int(abs(param)+.5)-1;
        float phase=f.signals[clamp(code/3,0,2)]*sign(param);
        int live=phase==1.?0:phase==2.?1:2;
        float facing=smoothstep(.32,.77,dot(N,unit(f.eye.xyz-p)));
        float on=live==code%3?facing:0.;
        c=mix(.009+c*.042,c,on);
        emission=on*(live==0?5.5:4.8);
        m=14;
    }else if(m==7||m==14){
        emission=param*(m==7?.015+night:1.);
    }else if(m==8){
        c*=.84+.18*noise(p.xz*.38)+.16*noise(p.xz*3.);
    }else if(m==9){glass=.39;c*=.56;}
    else if(m==10){
        c*=.87+.15*noise(p.xz*2.);
        c*=1.-.18*lineAA(seed.x*3.1,.075,footprint*2.);
    }else if(m==11){
        c*=.63+.33*noise(p.xz*.08)+.31*noise(p.xz*.7)+.12*noise(p.xz*3.);
    }else if(m==13){
        glass=f.driveInfo.x>1.?.34:.21;
    }
    else if(m==0){
        c*=.94+.12*noise(seed*.72);
        // arch_bridge in landmarks/build.py maps the second UV coordinate
        // across the 5.24 m deck. The rail strips wash the planks from both sides.
        if(f.driveInfo.x>1. && N.y>.98 && p.x>27. && p.x<123. && p.z< -40. && p.z> -118.
           && abs(paint.r-.63)<.001 && abs(paint.g-.53)<.001){
            float edge=abs(uv.y-2.62);
            float plank=uv.x*6.;
            float seam=lineAA(plank,.027,pixel.x*6.);
            c*=(.72+.43*noise(float2(plank*4.,uv.y*.8)))*(1.-.66*seam);
            float wood=.54+.56*noise(float2(uv.x*49.,uv.y*2.))+.22*noise(p.xz*.83);
            emission=night*wood*(.025+.54*exp(-2.75*abs(2.44-edge)))*(1.-.86*seam);
        }
    }
    else if(m==15 && f.driveInfo.x>1.){
        // Two physical scales. Individual stones disappear into wheel wear
        // and the broad repaired seams as the view approaches the horizon.
        float2 tile=p.xz/2.05;
        float chip=aggregate.sample(asphalt,tile).g;
        float2 slope=relief.sample(asphalt,tile).rg*2.-1.;
        float repair=cracks.sample(asphalt,p.xz/30.+.13).g;
        float grain=noise(p.xz*82.)-.5;
        float grit=clamp((chip-.071)*6.3+.51*grain,-.34,.54);
        float edge=uv.x>0.?param:3.95;
        float x=abs(uv.x+(uv.x< -4.95?9.9:0.));
        float inset=edge-x;
        float weather=noise(uv*float2(2.7,.07));
        float track=1.-smoothstep(.08,.43,abs(abs(x-1.75)-.79));
        float patch=.43*noise(p.xz*.48)+.34*noise(p.xz*.13)+.23*weather;
        float join=1.-smoothstep(.008,.027+pixel.x,abs(x-.11-.035*noise(p.xz*.57)));
        c*=max(.23,.40+1.87*repair+grit+.41*patch+.17*weather-.14*track-.15*join);
        float line=(1.-smoothstep(.038,.065+pixel.x,x))*lineAA(uv.y/12.,.125,pixel.y/12.);
        if(p.x<(uv.x> -4.?384.:338.))line=0.;
        // The parking edge appears only where the carriageway fans out.
        float parking=smoothstep(5.1,6.4,edge)*(1.-smoothstep(.033,.057+pixel.x,abs(x-3.98)));
        if(p.x>=394.)line=max(line,parking*lineAA(uv.y/2.,.19,pixel.y/2.));
        float mark=line*saturate(.64+.24*noise(p.xz*27.)+.64*grit);
        c=mix(c,float3(.57,.56,.51),mark);
        float gutter=1.-smoothstep(.07,.28,inset);
        c*=1.-.46*gutter;
        float damp=.12+.52*smoothstep(.32,.77,patch)+.13*track+.14*gutter;
        glass=saturate(damp*(.97+grit))*(1.-.72*mark);
        N=unit(float3(.235*slope.x,1.,-.235*slope.y));
    }else if(m==27){
        c=parkGrass(p.xz,N,turf,turfNormal);
    }else if(m==38){
        c=redPath(p.xz,N,aggregate,relief,cracks,c);
    }else if(m==39){
        // Exposed flecks of quartz and mica in the station's polished stone.
        float fleck=noise(seed*127.);
        float vein=noise(seed*8.);
        float close=1.-smoothstep(.01,.066,footprint);
        c*=.85+.3*vein+close*(fleck-.5)*1.26;
        c+=close*smoothstep(.77,.98,fleck)*.157;
        glass=.105+.14*close*smoothstep(.66,.88,fleck);
    }else if(m==40){
        // The pale folds on the upper part of the Perth Station sculpture.
        float ripple=sin(129.*noise(seed*1.3)+p.y*103.);
        float detail=1.-smoothstep(.013,.085,footprint);
        c*=.85+.14*detail*ripple;
        emission=(.06+.46*night)*(.68+.32*ripple*detail);
        c*=float3(1.,.886,.677);
    }else if(m==26){
        float2 tile=p.xz/4.6;
        float2 slope=relief.sample(asphalt,tile).rg*2.-1.;
        float coarse=noise(p.xz*.64);
        float grit=noise(p.xz*31.);
        c*=.44+.76*grit+.39*coarse;
        N=unit(N+float3(slope.x,0.,-slope.y)*.94);
    }else if(m==28||m==30){
        if(dot(N,p-f.eye.xyz)>0.)N=-N;
        float facing=pow(saturate(dot(unit(p-f.eye.xyz),f.sun.xyz)),6.);
        c*=.82+.34*noise(seed*6.);
        if(m==30){
            float rib=1.-smoothstep(.01,.055+pixel.x,abs(uv.x-.5));
            c*=.94+.19*rib+.12*uv.y;
        }
        c+=c*float3(1.45,.93,.29)*facing*f.sun.w;
    }else if(m==29){
        float2 bark=uv*float2(param>.5?15.:12.,param>.5?6.6:11.);
        float ring=lineAA(bark.y+.15*noise(bark),.097,pixel.y*9.);
        float scar=hash21(floor(bark+float2(.5*floor(bark.y),0.)));
        c*=.55+.64*noise(seed*39.)+.31*scar-.24*ring;
    }else if(m==32){
        // Hotel glazing. Room divisions stay fixed in metres as the view
        // moves. Adjacent panes bow slightly differently in their frames.
        float2 pitch=max(float2(param,aux),float2(.25));
        float2 q=uv/pitch,fw=pixel/pitch,bay=fract(q);
        float2 id=floor(q)+floor(31.*N.xz);
        float room=hash21(id),shade=hash21(id+29.);
        float frame=max(lineAA(q.x,.025/pitch.x,fw.x),lineAA(q.y,.036/pitch.y,fw.y));
        float drape=1.-smoothstep(.5*shade,.5*shade+.04+fw.x,min(bay.x,1.-bay.x));
        float pleats=.5+.5*sin(uv.x*42.);
        float lamp=smoothstep(.58,.77,room)*(1.-frame);
        float soffit=smoothstep(.74,.93,bay.y)*(1.-smoothstep(.93,.98,bay.y));
        float detail=1.-smoothstep(.05,.7,max(fw.x,fw.y));
        // Pale curtains on the hotel floors catch the evening light. Keep
        // the adjacent smoked glass and the apartments much more reflective.
        float sheer=smoothstep(.51,.73,paint.g);
        c*=.52+.32*room+.37*detail*drape*(.68+.32*pleats)+.32*sheer;
        c=mix(c,float3(.075,.076,.075),frame);
        glass=(.82-.24*drape*detail-.22*sheer)*(1.-.79*frame);
        emission=lamp*(.026+.63*night*night)*(.25+.21*shade+detail*(.53*soffit+.22*drape*pleats));
        float2 bow=(bay-.5)*(.009+.019*room)*detail;
        N=unit(N+float3(N.z*bow.x,bow.y,-N.x*bow.x));
    }else if(m==36){
        // Veined Kimberley sandstone. Displace the grain in each individual
        // slab, with staggered bedding joints and an occasional iron stain.
        float2 q=uv/float2(1.18,.49),fw=pixel/float2(1.18,.49);
        q.x+=.5*floor(q.y);
        float2 slab=floor(q);
        float seedTone=hash21(slab);
        float2 cut=(fract(q)+seedTone*17.)*float2(3.6,5.7);
        float mineral=noise(cut+noise(cut*.64)*1.8);
        float vein=smoothstep(.63,.86,mineral)*smoothstep(.32,.78,seedTone);
        float joint=max(lineAA(q.x,.004,fw.x),lineAA(q.y,.012,fw.y));
        float detail=1.-smoothstep(.17,.96,max(fw.x,fw.y));
        float fleck=noise(uv*87.)-.5;
        c*=1.+detail*(.18*(seedTone-.5)+.15*fleck+.15*(mineral-.5)-.64*joint);
        c*=mix(float3(1.),float3(.65,.52,.45),vein*detail*.71);
        emission=(.013+.035*night)*smoothstep(2.,7.,p.y)*(1.-smoothstep(10.,22.,p.y))*(1.-joint);
    }else if(m==37){
        // Alternating folds of the silver screen on The Towers and the
        // textured metal relief halfway along the hotel frontage.
        float2 cell=uv/float2(.49,.255);
        float2 fw=pixel/float2(.49,.255);
        float tilt=noise(cell*.164)*2.-1.;
        float glint=hash21(floor(cell));
        float seam=max(lineAA(cell.x,.025,fw.x),lineAA(cell.y,.06,fw.y));
        float amount=1.-smoothstep(.27,1.4,max(fw.x,fw.y));
        c*=(.9+.33*tilt+.39*(glint-.5)*amount)*(1.-.83*seam);
        glass=.41*(1.-seam);
        N=unit(N+float3(N.z*.23*tilt,(glint-.5)*amount*.71+.31*tilt,-N.x*.23*tilt));
    }else if(m==33||m==35){
        // Balcony edge panels and the green laminated glass of Swan Bells.
        glass=m==35?.63:.77;
        c*=m==35?.79:.47;
        c*=.93+.15*noise(seed*1.2);
    }else if(m==34){
        // Staggered basalt pavers in the jetty's shared street. Antialias
        // the recessed joints as the individual blocks approach pixel size.
        float2 scale=float2(.32,.162);
        float2 tile=uv/scale,fw=pixel/scale;
        tile.x+=.5*floor(tile.y);
        float seam=max(lineAA(tile.x,.008,fw.x),lineAA(tile.y,.016,fw.y));
        float lip=max(lineAA(tile.x-.016,.008,fw.x),lineAA(tile.y-.032,.014,fw.y));
        float fade=1.-smoothstep(.2,1.,max(fw.x,fw.y));
        float stone=mix(.5,hash21(floor(tile)),fade);
        float fleck=noise(p.xz*78.)-.5;
        float damp=noise(p.xz*.42);
        c*=.78+.36*stone+.36*fleck+.16*damp-.50*seam+.19*lip;
        glass=(.16+.29*damp+.13*stone)*(1.-.75*seam);
        N=unit(N+float3(.096*fleck,0.,.064*fade*(stone-.5)));
    }else if(m==31){
        float grit=aggregate.sample(asphalt,p.xz/2.05).g;
        c*=.32+3.7*grit+.52*noise(p.xz*53.);
        glass=.115;
    }else if(m==15){
        // Aggregate, wheel tracks, broken lane line and solid fog lines.
        float x=abs(uv.x+(uv.x< -5.?9.9:0.));
        float micro=noise(p.xz*111.)-.5;
        float grit=.7*micro+.46*(noise(p.xz*43.)-.5);
        float wear=noise(uv*float2(3.,.063));
        float tracks=smoothstep(.09,.38,abs(abs(x-1.75)-.78));
        float patch=noise(p.xz*.56)*.48+.26*noise(uv*.15)+.26*wear;
        float edge=1.-smoothstep(.037,.08+pixel.x,abs(x-3.54));
        float line=(1.-smoothstep(.036,.07+pixel.x,x))*lineAA(uv.y/12.,.125,pixel.y/12.);
        float mark=max(edge,line)*(.54+.35*noise(p.xz*21.));
        c*=.45+.22*tracks+.42*patch+.14*wear+grit;
        c=mix(c,float3(.61,.60,.52),mark);
        c*=1.-.57*smoothstep(3.67,3.97,x);
        glass=(.16+.59*smoothstep(.28,.73,patch)+.13*(1.-tracks))*(1.-.89*mark);
        glass*=.85+grit;
    }else if(m==16){
        c*=(.62+.42*noise(p.xz*2.)+.31*noise(p.xz*49.))*(1.-.66*lineAA(uv.y*.55,.004,pixel.y*.55));
    }
    else if(m==17){
        // Tyres follow lane centres independently of the surveyed kerbs.
        float lane=max(abs(aux),2.5);
        float x=abs(fract(uv.x/lane+(aux<0.?.5:0.))-.5)*lane;
        float track=1.-smoothstep(.11,.39,abs(x-.78));
        float wear=noise(uv*float2(3.,.063));
        float grit=.66*(noise(p.xz*104.)-.5)+.39*(noise(p.xz*39.)-.5);
        float patch=noise(p.xz*.47)*.47+.31*noise(p.xz*.136)+.22*wear;
        c*=.51-.17*track+.67*patch+.10*wear+grit;
        float inset=param-abs(uv.x);
        // Dark wet seam, precast gutter and occasional slotted drain.
        float close=1.-smoothstep(.035,.14,pixel.x);
        float gutter=close*(1.-smoothstep(.245,.27,inset))*smoothstep(0.,.06,inset);
        float joint=lineAA(uv.y/2.4,.003,pixel.y/2.4);
        float grate=1.-smoothstep(.33,.355,abs(fract(uv.y/28.+.21)-.5)*28.);
        float slot=lineAA(uv.y/.067,.28,pixel.y/.067);
        c=mix(c,float3(.30,.293,.272)*(.77+.43*patch+.46*grit-.4*joint),gutter);
        c*=1.-gutter*grate*(.29+.57*slot);
        c*=.58+.42*smoothstep(.03,.40,inset);
        glass=(.16+.53*smoothstep(.26,.77,patch)+.11*track)*(.89+grit);
        glass=mix(glass,.18+.42*grate,gutter);
    }else if(m==12 && f.driveInfo.x>1.){
        c*=.61+.33*noise(p.xz*23.)+.12*noise(p.xz*81.);
    }else if(m==23){
        c=pavement(uv,pixel,c);
    }else if(m==24){
        // Sight lines through a display window intersect a shallow display
        // shelf, then the back room. Keep the shop fit-out fixed as we pass.
        float3 d=unit(p-f.eye.xyz);
        float2 sight=float2(dot(d,float3(N.z,0.,-N.x)),d.y);
        float2 slope=sight/max(abs(dot(d,N)),.19);
        float shop=hash21(floor(paint.rb*63.)+floor(N.xz*11.)+floor(uv.x/8.46));
        float2 q=uv+(1.6+shop)*slope;
        float2 display=uv+.53*slope;
        float2 pane=uv/float2(1.41,2.42);
        float jamb=lineAA(pane.x,.014,pixel.x/1.41);
        float rail=lineAA(pane.y,.012,pixel.y/2.42);
        float safety=lineAA((uv.y-1.12)/5.,.004,pixel.y*.2);
        float shelf=lineAA(display.y/.42,.04,pixel.y/.42)*step(display.y,1.8);
        float downlight=length(float2((fract(q.x/2.82)-.5)*2.82,q.y-2.56));
        float light=(1.-smoothstep(.055,.13,downlight))+.19*exp(-3.*downlight);
        float room=hash21(floor(q*float2(1.2,.7)));
        float2 cell=display*float2(6.4,2.38);
        float stock=hash21(floor(cell)+floor(shop*37.));
        float goods=step(fract(cell.y),.26+.64*stock)*step(.1,fract(cell.x))*step(display.y,1.68);
        float window=step(.31,shop)*step(0.,display.y)*(1.-smoothstep(.06,.21,footprint));
        float shade=step(shop,.19)*step(1.74+shop*3.,uv.y);
        float frame=max(rail,jamb);
        float3 back=mix(float3(.12,.074,.035),float3(.043,.061,.072),shop)*(.37+.92*room);
        back=mix(back,mix(float3(.025,.039,.035),float3(.31,.129,.044),stock),window*goods);
        back*=1.-.69*window*shelf;
        back=mix(back,float3(.123,.112,.091)*(.69+.31*lineAA(uv.y/.069,.36,pixel.y/.069)),shade);
        c=mix(back,c*.63,frame)+.30*safety;
        glass=(.56+.16*room)*(1.-frame);
        float lit=.19+.81*step(.24,shop);
        emission=(.013+.041*room+.91*light+.045*window*stock*goods)*lit*(.53+2.26*night)*(1.-frame)*(1.-shade);
    }else if(m==25){
        c=masonry(uv,pixel,c);
    }else if(m==18||m==19||m==21){
        // Grain stays fixed in the hide as the car and steering wheel rotate.
        float3 local=transform(p-f.driver.xyz,-f.driver.w);
        local.yz=spin(local.yz,-f.controls.z);
        float3 face=transform(N,-f.driver.w);
        face.yz=spin(face.yz,-f.controls.z);
        // Blend the three projections in cabin space, including the sides
        // of the seat bolsters and the underside of the roof.
        float3 w=face*face;w*=w;w/=dot(w,float3(1.));
        float2 leatherUV=uv*float2(.1689,.0167);
        float3 tex=local*694.;
        float grain=m==21?noise(leatherUV*714.):
            dot(w,float3(noise(tex.yz),noise(tex.xz),noise(tex.xy)));
        c*=1.+(grain-.5)*(m==19?.09:(m==21?.54:.29));
        if(m==21 && abs(sin(uv.x))>.61){
            float2 hole=leatherUV*238.;
            hole.x+=.5*fmod(floor(hole.y),2.);
            c*=.48+.52*smoothstep(.115,.225,length(fract(hole)-.5));
        }
        glass=m==19?.31:.014;
    }else if(m==20)emission=param;
    else if(m==22){
        c=float3(uv,param); // 0 centre, 1 passenger side, 2 driver side
    }
    if(f.driveInfo.x>1. && (m==5||m==23||m==26||m==27) && distance(f.eye.xz,p.xz)<42.){
        // Ground contact follows the instance positions, including palms
        // in paved tree wells. Fade before the nearest set can change.
        float r2=1.;
        for(int j=0;j<int(f.instruments.w);++j){
            float2 dp=p.xz-f.roots[j].xz;
            r2=min(r2,dot(dp,dp)*f.roots[j].w);
        }
        float amount=(1.-smoothstep(21.,42.,distance(f.eye.xz,p.xz)))*(1.-smoothstep(.04,1.,r2));
        c*=1.-.68*amount;
        if(m==27)c=mix(c,float3(.052,.031,.018),amount*.55);
    }
    Surface result;
    result.base=half4(half3(c),half(glass));
    result.normal=half4(half2(N.xy),half((N.z<0.?-1.:1.)*(m+1)),half(emission));
    return result;
}
constexpr sampler envSampler(coord::normalized,s_address::repeat,t_address::clamp_to_edge,filter::linear,mip_filter::linear);
float3 skyLight(float3 v,constant Frame &f,texture2d<half> sky,float blur){
    float2 east=float2(f.sun.z,-f.sun.x);
    float a=atan2(dot(v.xz,east),dot(v.xz,f.sun.xz));
    float t=asin(clamp(v.y,0.,1.));
    float2 uv=float2(.5+a/(2.*pi),.9985-t*(2./pi)*.9985);
    float3 col=float3(sky.sample(envSampler,uv,level(blur)).rgb);
    // Inpaint the bright patch in the fixed HDR panorama as the solar disc moves away.
    // Sample cloud colours on either side at the same altitude to keep the horizon still.
    float offset=length(float2(a,t-.143)); // angular distance from the photographed sun
    if(f.sun.y<.152 && offset<.12){
        float replace=(1.-smoothstep(.055,.12,offset))*(1.-smoothstep(.135,.152,f.sun.y));
        float3 left=float3(sky.sample(envSampler,float2(.480,uv.y),level(blur)).rgb);
        float3 right=float3(sky.sample(envSampler,float2(.520,uv.y),level(blur)).rgb);
        col=mix(col,mix(left,right,smoothstep(-.125,.125,a)),replace);
    }
    float mu=saturate(dot(v,f.sun.xyz));
    float toward=pow(mu,7.);
    float horizon=exp(-t*4.6);
    float3 tint=mix(float3(.58,.76,.99),float3(1.39,.80,.44),saturate(.76*horizon+.74*toward));
    col*=tint;
    col+=float3(.115,.066,.044)*horizon+float3(.035,.056,.086)*(1.-horizon);
    // Compress the broad glow while preserving a hot, sub-degree solar core.
    float shoulder=1.+max(dot(col,float3(.23,.69,.08))-.50,0.)*.39;
    col=col/shoulder;
    col+=f.sun.w*(float3(2.8,1.34,.54)*pow(mu,960.)+float3(35,25,14)*smoothstep(.999977,.999993,mu));
    float3 dusk=float3(.005,.010,.028)+float3(.043,.027,.048)*horizon+float3(.072,.038,.025)*toward*horizon;
    return mix(col,dusk,f.forward.w);
}
float3 aerial(float3 c,float3 v,float dist,constant Frame &f){
    float mu=saturate(dot(f.sun.xyz,v));
    float broad=pow(mu,5.);
    float sunHaze=pow(mu,34.);
    float3 haze=float3(.34,.351,.408)+float3(.59,.27,.102)*broad+float3(.72,.32,.102)*sunHaze;
    haze=mix(haze,float3(.015,.021,.048)+.022*broad,f.forward.w);
    float extinction=(.000133+.00015*broad)*exp(-.00085*max(0.,f.eye.y+.5*dist*v.y));
    if(f.driveInfo.x>0.)extinction*=2.25;
    float3 T=exp(-dist*extinction*float3(.88,1.,1.18));
    return mix(haze,c,T);
}
float shadeAt(float3 p,float3 N,constant Frame &f,depth2d<float> sm){
    constexpr sampler pc(coord::normalized,address::clamp_to_edge,filter::linear,compare_func::greater_equal);
    float3 sc=sunCoord(p+N*(f.driveInfo.x>0.?.055:.24),f);
    float2 uv=sc.xy*float2(.5,-.5)+.5;
    if(f.sun.w==0.)return 0.;
    if(any(abs(sc.xy)>.999))return .80*f.sun.w;
    float z=sc.z+(f.driveInfo.x>0.?.085:.31)/26000.;
    float s=0.;
    float2 r=float2(.73,.39)/float(sm.get_width());
    s+=sm.sample_compare(pc,uv+r,z);s+=sm.sample_compare(pc,uv-r,z);
    r=float2(-r.y,r.x);
    s+=sm.sample_compare(pc,uv+r,z);s+=sm.sample_compare(pc,uv-r,z);
    return s*.25*f.sun.w;
}
float3 diffuse(float3 c,float3 n,float3 pos,float visibility,float occlusion,bool leaves,constant Frame &f){
    float skylight=saturate(.52+.48*n.y);
    float3 bounce=mix(float3(.122,.108,.108),float3(.308,.365,.474),skylight);
    float nl=dot(n,f.sun.xyz);
    float direct=leaves?.24+.63*abs(nl):max(nl,0.);
    float3 sun=float3(3.76,1.89,.79)*direct*visibility;
    float3 nightLight=float3(.023,.036,.082)*(.5+skylight);
    return c*mix(bounce*occlusion+sun*(.64+.36*occlusion),nightLight*occlusion,f.forward.w);
}
float3 traceReflect(float3 p,float3 d,float3 environment,float rough,constant Frame &f,device const Vertex *mesh,
                    primitive_acceleration_structure city,depth2d<float> shadow){
    ray r(p,d,.16,5500.);
    intersector<triangle_data> tracer;
    tracer.assume_geometry_type(geometry_type::triangle);
    tracer.force_opacity(forced_opacity::opaque);
    auto hit=tracer.intersect(r,city);
    if(hit.type==intersection_type::none)return environment;
    device const Vertex* tri=mesh+3*hit.primitive_id;
    float2 b=hit.triangle_barycentric_coord;
    float3 alb=tri[0].c.xyz*(1.-b.x-b.y)+tri[1].c.xyz*b.x+tri[2].c.xyz*b.y;
    float3 q=p+d*hit.distance;
    float3 n=tri[0].n.xyz;
    int kind=int(tri[0].p.w+.5);
    float3 c=alb*alb;
    if(kind==5)c=float3(.075,.088,.061);
    float visibility=shadeAt(q,n,f,shadow);
    c=diffuse(c,n,q,visibility,.82,false,f);
    if(kind==1||kind==2||kind==3||kind==32){
        float2 uv=tri[0].uv.xy*(1.-b.x-b.y)+tri[1].uv.xy*b.x+tri[2].uv.xy*b.y;
        float pane=hash21(floor(uv/float2(1.6,3.65)));
        c=c*(.36+.39*pane)+float3(.043,.06,.074)*(.8-.7*f.forward.w);
        c+=float3(1.,.63,.28)*smoothstep(.78,.92,pane)*f.forward.w;
    }
    float3 air=aerial(c,d,hit.distance,f);
    return mix(air,environment,rough*.15);
}
// Analytic derivative of a smoothed random height lattice. Each frequency
// travels independently with gravity-wave dispersion and a different heading.
float2 slopeNoise(float2 p){
    float2 i=floor(p),x=fract(p);
    float2 u=x*x*x*(x*(x*6.-15.)+10.);
    float2 du=30.*x*x*(x-1.)*(x-1.);
    float a=hash21(i),b=hash21(i+float2(1,0));
    float c=hash21(i+float2(0,1)),d=hash21(i+1.);
    return du*float2(mix(b-a,d-c,u.y),mix(c-a,d-b,u.x));
}
// One low-discrepancy cosine-weighted visibility sample for each subexposure.
// Long occlusion rays preserve directional skylight around balconies and street canyons.
float ambientVisibility(float3 p,float3 n,uint2 xy,constant Frame &f,primitive_acceleration_structure city){
    float pass=f.settings.x;
    float a=fract(hash21(float2(xy%128))+.618033989*pass);
    float b=fract(hash21(float2(xy.yx%131)+37.)+.414213562*pass);
    float3 tangent=unit(cross(n,abs(n.y)<.96?float3(0,1,0):float3(1,0,0)));
    float3 dir=n*sqrt(1.-b)+sqrt(b)*(cos(a*2.*pi)*tangent+sin(a*2.*pi)*cross(n,tangent));
    ray probe(p+n*.065,dir,.05,52.);
    intersector<triangle_data> inter;
    inter.assume_geometry_type(geometry_type::triangle);
    inter.force_opacity(forced_opacity::opaque);
    auto h=inter.intersect(probe,city);
    return h.type==intersection_type::none?1.:.43+.57*smoothstep(0.,52.,h.distance);
}
float2 waveSlope(float2 p,float t,float footprint){
    float2 slope=0.;
    float2 axis=normalize(float2(.93,.35));
    float freq=.24;
    float gain=.011;
    for(int i=0;i<8;i++){
        float fade=1.-smoothstep(.35,1.7,freq*footprint);
        float2 across=float2(-axis.y,axis.x);
        float2 coord=float2(dot(p,axis),dot(p,across)*.48);
        float2 swirl=slopeNoise(coord*freq-float2(t*sqrt(1.56*freq),t*.07));
        slope+=(axis*swirl.x+across*swirl.y*.48)*gain*fade;
        axis=float2(.819*axis.x-.574*axis.y,.574*axis.x+.819*axis.y);
        gain=min(.037,gain*1.29);
        freq*=2.07;
    }
    return slope;
}
float boatWake(float2 p,constant Frame &f){
    float opacity=0.;
    for(int i=0;i<int(f.settings.y);i++){
        float4 w=f.wake[i*2];
        float t=f.driveInfo.x>1.?40.-abs(fmod(f.eye.w,80.)-40.):f.eye.w;
        float2 offset=p-(w.xy+t*w.zw);
        float2 course=normalize(w.zw);
        float along=-dot(offset,course);
        if(along<0.||along>210.)continue;
        float span=abs(dot(offset,float2(course.y,-course.x)));
        float width=f.wake[i*2+1].x;
        float lateral=span-along*.295-width*.41;
        float edge=exp(-abs(lateral)/(.37+along*.021));
        float inside=exp(-span/(width*.5+.041*along));
        opacity+=exp(-along*.019)*(edge*.80+inside*.84);
    }
    return saturate(opacity);
}
float3 river(float3 p,float3 d,float range,float footprint,constant Frame &f,texture2d<half> sky,depth2d<float> shadow,
             device const Vertex *mesh,primitive_acceleration_structure city){
    float wind=.46+.47*noise(p.xz*.014)+.29*noise(p.xz*.051);
    float2 slope=waveSlope(p.xz,f.eye.w,footprint)*wind;
    float foam=boatWake(p.xz,f);
    slope*=1.+1.9*foam;
    float3 n=unit(float3(slope.x,1.,slope.y));
    float3 r=reflect(d,n);r.y=abs(r.y);
    float cosV=saturate(-dot(n,d));
    float fresnel=.026+.94*pow5(1.-cosV);
    float3 env=skyLight(r,f,sky,2.8);
    float3 reflected=env;
    if(r.y<.82&&range<4400.&&f.settings.z<.5)
        reflected=traceReflect(p+float3(0,.04,0),r,env,.22,f,mesh,city,shadow);
    float sun=shadeAt(p,float3(0,1,0),f,shadow);
    float sheen=pow(saturate(dot(r,f.sun.xyz)),1850.);
    float3 depthColor=mix(float3(.008,.019,.028),float3(.019,.041,.052),wind*.62);
    depthColor*=.52+.48*sun;
    float3 col=mix(depthColor*(1.-.88*f.forward.w),reflected,fresnel);
    col+=float3(5.,3.05,1.4)*sheen*sun*(1.-f.forward.w);
    col=mix(col,float3(.69,.69,.6)*(.45+.55*sun)*(1.-.92*f.forward.w),foam*(.48+.52*noise(p.xz*2.)));
    return aerial(col,d,range,f);
}
float3 viewVector(float2 xy,constant Frame &f){
    float2 ndc=((xy+.5-f.viewport.zw)/f.viewport.xy)*float2(2.,-2.)+float2(-1.,1.);
    return f.forward.xyz+(f.right.xyz*ndc.x+f.up.xyz*ndc.y*f.up.w)*f.right.w;
}
float occlusion(uint2 xy,float3 p,float3 n,float dist,constant Frame &f,depth2d<float,access::read> depth){
    float radius=clamp(5.*f.viewport.x/(2.*dist*f.right.w),3.,94.);
    float2 dir=float2(.771,.637);
    float occ=0.;
    for(int i=0;i<12;i++){
        float r=1.5+radius*sq((float(i)+.45)/12.);
        float2 q=round(float2(xy)+dir*r);
        dir=float2(-.73737*dir.x-.67549*dir.y,.67549*dir.x-.73737*dir.y);
        if(any(q<0.)||any(q>=f.viewport.xy))continue;
        float z=depth.read(uint2(q));
        if(z<=0.)continue;
        float3 delta=f.eye.xyz+viewVector(q,f)*(nearPlane(f)/z)-p;
        float len=length(delta);
        occ+=saturate((dot(delta,n)-.023)/max(.02,len)-.05)*saturate(1.-len/10.);
    }
    return max(.31,1.-occ*.148);
}
kernel void illuminate(uint2 xy [[thread_position_in_grid]],constant Frame &f [[buffer(0)]],
            device const Vertex *mesh [[buffer(1)]],primitive_acceleration_structure city [[buffer(2)]],
            texture2d<half,access::read> albedo [[texture(0)]],texture2d<half,access::read> normals [[texture(1)]],
            depth2d<float,access::read> depth [[texture(2)]],depth2d<float> shadow [[texture(3)]],
            texture2d<half> sky [[texture(4)]],texture2d<half,access::read_write> hdr [[texture(5)]],texture2d<half> rear [[texture(6)]],
            texture2d<half> wingLeft [[texture(7)]],texture2d<half> wingRight [[texture(8)]]){
    float3 v=viewVector(float2(xy),f);
    float3 d=unit(v);
    float distZ=nearPlane(f)/max(1.e-8f,depth.read(xy));
    float3 p=f.eye.xyz+v*distZ;
    float dist=distZ*length(v);
    float3 color;
    float road=0.;
    if(d.y<0.&&p.y<0.){
        dist=-f.eye.y/d.y;
        p=f.eye.xyz+d*dist;
        float footprint=2.*dist*f.right.w/f.viewport.x;
        color=river(p,d,dist,footprint,f,sky,shadow,mesh,city);
    }else if(distZ>50000.){
        color=skyLight(d,f,sky,0.);
        color=mix(aerial(float3(.12),d,16000.,f),color,smoothstep(-.006,.024,d.y));
    }else{
        float4 b=float4(albedo.read(xy)), encoded=float4(normals.read(xy));
        float3 n=float3(encoded.xy,sign(encoded.z)*sqrt(saturate(1.-dot(encoded.xy,encoded.xy))));
        int m=int(abs(encoded.z)+.5)-1;
        float sun=shadeAt(p,n,f,shadow);
        float ao=occlusion(xy,p,n,distZ,f,depth);
        if(f.driveInfo.x<2.&&f.settings.z<.5&&dist<2400.&&m!=6&&m!=7&&m!=14)
            ao*=mix(ambientVisibility(p,n,xy,f,city),1.,smoothstep(1100.,2400.,dist));
        color=diffuse(b.xyz,n,p,sun,ao,m==6||m==28||m==30,f);
        float spec=b.w;
        if(m==22){
            // The rear camera looks backwards. A mirror must reverse its image.
            constexpr sampler tap(coord::normalized,address::clamp_to_edge,filter::linear);
            float2 mirror=float2(1.-b.x,b.y);
            if(b.z<.5){
                mirror.y=.5+(mirror.y-.5)*.565;
                color=float3(rear.sample(tap,mirror,level(0.)).rgb);
            }else{
                // Slightly convex wing glass, with a wider field at its edges.
                float2 q=mirror-.5;
                mirror=.5+q*float2(.78,.92)*(.97+.22*dot(q,q));
                color=b.z<1.5?float3(wingLeft.sample(tap,mirror,level(0.)).rgb):
                              float3(wingRight.sample(tap,mirror,level(0.)).rgb);
            }
            color*=float3(.65,.77,.85);
        }else if(m==18||m==19||m==21){
            // Light through the glass above the bonnet. Sample the shadow
            // above the roof so the exterior shell cannot shade its own trim.
            float3 r=reflect(d,n);
            float vis=shadeAt(p+float3(0.,1.18,0.),float3(0.,1.,0.),f,shadow);
            float3 sunDir=f.sun.xyz;
            float direct=saturate(dot(n,sunDir));
            float rim=pow5(1.-saturate(abs(dot(n,d))));
            float sheen=pow(saturate(dot(r,sunDir)),m==19?140.:46.);
            float3 amber=float3(1.,.57,.235)*vis;
            float3 ambient=float3(.36,.42,.49)*(.58+.51*n.y)*(1.-.76*f.forward.w);
            float3 windshield=unit(float3(sin(f.driver.w),.37,-cos(f.driver.w)));
            float fill=saturate(dot(windshield,f.sun.xyz));
            float horizon=pow(saturate(dot(windshield,r)),4.);
            // A soft highlight from the sky, with a narrower low-sun glint.
            float3 windowLight=mix(float3(.55,.70,.96),float3(1.,.78,.54),fill);
            float3 daylight=windowLight*(.16+.84*(1.-f.forward.w));
            amber+=float3(1.,.66,.29)*fill*(1.-f.forward.w)*.17;
            color=b.xyz*(ambient+amber*direct*2.35)*(.42+.58*ao);
            // Bounce off the dash onto the headliner and visors.
            color+=b.xyz*float3(.236,.206,.169)*smoothstep(1.39,1.59,p.y-f.driver.y)*
                   (.24+.76*(1.-f.forward.w))*(.58+.42*ao);
            color+=daylight*(.055*horizon+.010*saturate(n.y))*(m==19?2.4:1.);
            // Broad, grazing window reflections on the curved leather bolsters.
            float leather=m==18?smoothstep(.08,.16,b.r-b.b):0.;
            float3 window=unit(float3(cos(f.driver.w),.51,sin(f.driver.w)));
            float sideWindow=pow(saturate(abs(dot(r,window))),9.);
            color+=leather*daylight*(.041*sideWindow+.061*rim+.023*horizon)*ao;
            color+=amber*(sheen*(m==19?2.2:.24)+rim*(.008+.44*direct));
            color+=amber*.091*pow(saturate(dot(r,sunDir)),17.)*saturate(n.y+.08);
            color+=skyLight(r,f,sky,6.)*spec*pow(saturate(.62+r.y),2.)*(.18+.55*rim)*ao;
        }else if(m==15||m==17||m==31||m==34){
            // Stretch running-light glints along the wet surface between the
            // viewer and each axle. Reject points behind the lights.
            float contact=1.;
            float3 glint=0.;
            float rough=noise(p.xz*27.);

            for(int i=0;i<int(f.driveInfo.y);++i){
                float4 car=f.cars[i];
                float2 delta=p.xz-car.xy;
                float2 q=abs(float2(dot(delta,car.zw),dot(delta,float2(-car.w,car.z))));
                float2 axis=float2(car.w,-car.z);
                float facing=dot(axis,car.xy-f.eye.xz);
                float2 lamp=car.xy-axis*2.37*sign(facing)-f.eye.xz;
                float along=dot(lamp,d.xz);
                float gap=along-dist;
                bool running=f.driveInfo.x<1.5 || i<int(f.instruments.z);
                if(running && gap>0. && gap<along*.65 && along<100.){
                    float lateral=abs(dot(lamp,float2(d.z,-d.x)));
                    float spread=.14+.033*gap;
                    float streak=exp(-sq((lateral-.71)/spread))*exp(-gap*.11)*saturate(1.-along*.01);
                    glint+=streak*(facing<0.?float3(.83,.92,1.15):float3(.87,.025,.005));
                }
                contact*=.16+.84*smoothstep(.0,.72,length(max(q-float2(.80,1.98),0.)));
            }
            if(f.driveInfo.x>1.){
                float2 axis=float2(sin(f.driver.w),-cos(f.driver.w));
                float2 dp=p.xz-f.driver.xz;
                float ahead=dot(dp,axis),across=abs(dot(dp,float2(axis.y,-axis.x)));
                float beam=smoothstep(1.,5.,ahead)*(1.-smoothstep(7.,38.,ahead));
                beam*=1.-smoothstep(.8+ahead*.09,1.7+ahead*.20,across);
                color+=float3(.035,.038,.042)*beam*(.14+f.forward.w);
            }
            color=(color+glint*spec*(.015+.34*rough*rough))*contact;
            if(m==15 && f.driveInfo.x>1.){
                float gloss=pow(saturate(dot(reflect(d,n),f.sun.xyz)),155.);
                color+=float3(3.7,1.86,.79)*gloss*spec*sun*contact;
            }
            road=spec*contact*ao;
        }else if(spec>.001){
            if(dot(n,d)>0.)n=-n;
            float3 r=reflect(d,n);
            float3 env=skyLight(r,f,sky,3.);
            if(r.y<0.)env*=mix(.13,.87,exp(9.*r.y));
            float3 reflection=env;
            if(dist<3600.&&(f.settings.z<.5||(f.driveInfo.x>1.&&dist<20.))&&r.y<.9)
                reflection=traceReflect(p+n*.095,r,env,.08,f,mesh,city,shadow);
            float fresnel=pow5(1.-saturate(-dot(n,d)));
            float strength=mix(.31*spec,.68,fresnel);
            if(f.driveInfo.x>1. && (m==13||m==3)){
                // Bright clearcoat above the base paint, with dark lower panels.
                strength=mix(m==13?.12:min(.33,spec*.5),.82,fresnel);
                color*=float3(.85,.90,.95)*(.64+.36*saturate(.6+n.y));
                color+=sun*float3(.38,.27,.17)*pow(saturate(dot(r,f.sun.xyz)),95.);
            }
            color=color*(1.-strength)+reflection*strength*float3(.63,.83,1.)*(.61+.39*ao);
            color+=sun*spec*float3(7.,4.5,2.1)*pow(saturate(dot(r,f.sun.xyz)),1100.)*(1.-f.forward.w);
        }
        if(f.driveInfo.x>1. && f.forward.w>.01 && dist<86. && (m<18||m>22)){
            for(int i=0;i<12;i++){
                float4 bulb=f.lamps[i];
                float3 ray=bulb.xyz-p;
                float r2=dot(ray,ray);
                if(r2>520.*bulb.w || ray.y<0.)continue;
                float3 l=unit(ray);
                float power=sq(1.-r2/(520.*bulb.w))*bulb.w*l.y*f.forward.w;
                float3 tint=bulb.w<.9?float3(1.,.52,.25):float3(1.,.76,.52);
                float edge=pow(saturate(dot(reflect(d,n),l)),m==13?95.:30.);
                color+=tint*power*((b.xyz+.045)*saturate(dot(n,l))*26./(18.+r2)+edge*spec*.73);
            }
        }
        if(f.driveInfo.x>1. && (m==3||m==9||m==35||m==41)){
            // The existing Quay arches and Bell Tower ribs after dusk.
            float night=f.forward.w;
            if(m==35)color+=b.xyz*.112*(1.-night*.95);
            if(m==41){
                // Warm uplights wash the copper sails from the pool edge.
                float wash=1.-smoothstep(6.,34.,p.y);
                color+=float3(.204,.012,.008)*night*wash*(.36+.64*abs(n.z));
            }else if(p.y>4. && distance(p.xz,float2(304.,-114.))<14.){
                float3 lamp=float3(.024,.063,.085);
                if(p.y>60.)lamp=float3(.79,.86,.91);
                else if(p.y>29.)lamp=float3(.003,.81,.109)*(m==9?1.:.119);
                else if(p.y<9.)lamp=float3(.011,.048,.26);
                else lamp*=.23+.73*smoothstep(16.,27.,p.y);
                color+=lamp*night*(m==9?.89:.53);
            }
            if(m==9 && p.y>5. && p.y<23. && distance(p.xz,float2(78.,-85.))<58.){
                float up=saturate((p.y-6.9)*.12);
                color+=float3(.207,.014,.39)*f.forward.w*(.07+.93*up)*(.31+.69*saturate(-n.y));
            }
        }
        if(m==12&&f.driveInfo.x>1.)color+=b.xyz*.16*f.forward.w;
        if(m==40||m==0)color+=float3(1.,.598,.24)*encoded.w;
        else if(m==7||m==14||m==20)color+=b.xyz*encoded.w;
        else color+=mix(float3(1.,.54,.25),float3(.69,.84,1.),noise(floor(p.xz*.022)+floor(p.y*.26)))*encoded.w;
        if(m==5||m==8){
            float light=noise(p.xz*.052);
            color+=float3(.15,.074,.026)*pow(light,5.)*f.forward.w;
        }
        color=aerial(color,d,dist,f);
        // Reserve negative reflectivity for foreground lens softness.
        if(m>=18&&m<=22)road=m==21?-1.:-.56;
    }
    float sample=f.settings.x;
    float4 result=float4(color,road);
    if(sample>0.)result=mix(float4(hdr.read(xy)),result,1./(sample+1.));
    hdr.write(half4(clamp(result,float4(0.,0.,0.,-1.),float4(48.))),xy);
}
kernel void highlights(uint2 xy [[thread_position_in_grid]],constant Frame& f [[buffer(0)]],
       texture2d<half,access::read> hdr [[texture(0)]],texture2d<half,access::write> glow [[texture(1)]]){
    float3 sum=0.;
    for(uint i=0;i<4;i++)for(uint j=0;j<4;j++){
        float3 c=float3(hdr.read(min(4*xy+uint2(i,j),uint2(f.viewport.xy)-1)).rgb);
        sum+=max(c-.61,0.);
    }
    glow.write(half4(half3(sum/16.),1.h),xy);
}
float3 filmic(float3 x){
    float3 a=x*(2.51*x+.03);
    float3 b=x*(2.43*x+.59)+.14;
    return saturate(a/b);
}
// Trace the eye ray through the raked windscreen or the nearest side
// window. Work in metres in the cabin frame so the glare and reflections
// stay on their panes when looking around. Trim is masked in the HDR pass.
float3 autoGlass(float3 c,float2 uv,float sunlit,float2 delta,constant Frame &f,texture2d<half> hdr){
    constexpr sampler tap(coord::normalized,address::clamp_to_edge,filter::linear);
    float3 dir=unit(viewVector(uv*f.viewport.xy-.5,f));
    float3 d=transform(dir,-f.driver.w);
    d.yz=spin(d.yz,-f.controls.z);
    constexpr float3 eye=float3(.308,1.27,.18);
    float side=d.x<0.?-1.:1.;
    float wall=(.98-.11*(eye.y-.96)-side*eye.x)/max(.01,side*d.x+.11*d.y);
    float plane=max(.01,-d.z+.49*d.y);
    float front=(eye.z+.733-.49*(eye.y-.96))/plane;
    front-=.092*sq(clamp(eye.x+d.x*front,-1.,1.))/plane;
    bool windshield=front<wall;
    float3 pane=eye+d*min(front,wall);
    float3 N=unit(windshield?float3(.184*pane.x,.49,-1.):float3(side,.11,0.));
    float2 st=windshield?pane.xy:pane.zy;
    float incidence=pow5(1.-saturate(dot(N,d)));
    float sky=1.-f.forward.w;
    float roof=smoothstep(1.466,1.644,pane.y+.035*sq(pane.x));
    c*=mix(float3(.974,.99,.996),float3(.59,.765,.82),roof*(windshield?.84:.37));
    // Double reflection from the laminate, plus fine wiping haze and
    // isolated particles that flare only near the unoccluded solar image.
    float mu=saturate(dot(dir,f.sun.xyz));
    float nearSun=pow(mu,23.);
    float film=noise(st*float2(14.,27.))*.48+noise(st*float2(76.,49.))*.52;
    float dust=smoothstep(.78,.97,noise(st*472.));
    float wipe=noise(float2(length(st-float2(.54,.82))*603.,st.x*5.));
    float glare=sunlit*nearSun;
    float halo=exp(-length(delta)*12.);
    float trail=exp(-abs(delta.y+.004)*178.-abs(delta.x)*6.8);
    c+=float3(1.,.63,.29)*sunlit*(halo*(.19+.17*film)+.074*trail);
    c+=float3(1.,.705,.45)*glare*(.016+.029*wipe+.31*dust);
    c+=float3(.024,.034,.042)*sky*(.11+.26*film+incidence);
    if(windshield){
        // Reflect down to the padded dashboard. Reproject its lit surfaces
        // onto this frame, rejecting traffic, sky and the mirrors. Continue
        // the stitched brow and demister vent beyond the camera crop.
        float3 ray=reflect(d,N);
        float3 hit=pane+ray*((pane.y-1.02)/max(.08,-ray.y));
        float z=hit.z-.074*sq(hit.x)-.021*exp(-sq(sq((hit.x-.308)/.339)));
        float patch=smoothstep(-.768,-.694,z)*(1.-smoothstep(-.476,-.395,z))*
                    (1.-smoothstep(.88,.996,abs(hit.x)))*smoothstep(1.,1.077,pane.y);
        float3 local=hit-eye;
        local.yz=spin(local.yz,f.controls.z);
        float3 world=transform(local,f.driver.w);
        float2 pt=.5+.5*float2(dot(world,f.right.xyz),-dot(world,f.up.xyz)/f.up.w)/
                         (f.right.w*max(.001,dot(world,f.forward.xyz)));
        float4 dash=float4(hdr.sample(tap,pt,level(0.)));
        float visible=smoothstep(0.,.04,min(min(pt.x,pt.y),min(1.-pt.x,1.-pt.y)))*step(dash.w,-.12);
        float vent=exp(-sq((z+.662)*57.))*(1.-smoothstep(.56,.67,abs(hit.x)));
        float seam=exp(-sq((z+.497)*153.));
        float3 leather=float3(.046,.039,.031)*(.85+.34*film-.68*vent+.92*seam)*sky;
        float3 reflected=mix(leather,min(dash.rgb,.098)*.85+.47*leather,visible*.65);
        c+=reflected*patch*(.24+.46*sunlit+.71*incidence);
    }else{
        float trim=exp(-sq((pane.y-1.079+.042*pane.z)*56.));
        c+=float3(.019,.019,.018)*(.19+.66*trim+incidence)*sky;
    }
    return c;
}
kernel void grade(uint2 xy [[thread_position_in_grid]],constant Frame &f [[buffer(0)]],
           texture2d<half> hdr [[texture(0)]],texture2d<half> glow [[texture(1)]],
           texture2d<half,access::write> out [[texture(2)]],texture2d<float> cabin [[texture(3)]]){
    constexpr sampler tap(coord::normalized,address::clamp_to_edge,filter::linear,mip_filter::linear);
    float2 uv=(float2(xy)+.5)/f.viewport.xy,q=uv-.5;
    float r2=dot(q,q);
    uv-=q*r2*.008;
    float4 beauty=float4(hdr.sample(tap,uv,level(0)));
    float3 c=beauty.rgb;
    float sunlit=0.;
    float2 lens=uv;
    if(f.driveInfo.x>0.){
        float3 S=f.sun.xyz;
        float solar=dot(S,f.forward.xyz);
        float2 disc=.5+float2(dot(S,f.right.xyz),-dot(S,f.up.xyz)/f.up.w)*.5/(f.right.w*max(.001,solar));
        float flux=0.;
        float footprint=log2(f.viewport.x/330.);
        for(int j=-2;j<=2;j++)
            flux+=float(glow.sample(tap,disc+float2(.002*j,0.),level(footprint)).r);
        // The direct solar streak can wink through leaves, while the veil
        // and cabin respond to a much larger patch of the bright sky.
        float broad=float(glow.sample(tap,disc,level(footprint+3.1)).r);
        float skyFill=smoothstep(.016,.79,broad);
        sunlit=.85*skyFill+.15*smoothstep(.54,4.2,flux);
        float inView=smoothstep(.05,.35,solar)*(1.-smoothstep(.46,.56,max(abs(disc.x-.5),abs(disc.y-.5))))*f.sun.w;
        sunlit*=inView;
        flux*=inView;
        float2 delta=(uv-disc)*float2(1.,f.up.w);
        if(beauty.w>.001){
            // Screen-space reflection broken up by coarse asphalt and shallow puddles.
            float3 d=unit(viewVector(float2(xy),f));
            float3 p=f.eye.xyz+d*(((f.driveInfo.x>1.?f.driver.y:2.46)-f.eye.y)/min(-.0001,d.y));
            float2 ripple=float2(noise(p.xz*6.3),noise(p.zx*8.5))-.5;
            float2 mirror=uv+float2(0.,d.y/(f.up.w*f.right.w*dot(d,f.forward.xyz)));
            float3 reflected=0.;
            for(int j=-5;j<=5;++j) {
                float2 offset=float2(.005,.036)*ripple+float2(.0008*j,.012*j);
                reflected+=min(float3(3.),float3(hdr.sample(tap,mirror+offset,level(0.)).rgb))/11.;
            }
            float wet=beauty.w*(.10+.56*pow5(saturate(1.+d.y)));
            c=mix(c,reflected,wet);
        }
        float r=length(delta);
        c+=float3(1.,.48,.17)*sunlit*(.135*exp(-5.*r)+.30*exp(-16.*r));
        c+=float3(.34,.36,.49)*smoothstep(.54,4.2,flux)*exp(-abs(delta.y)*570.-abs(delta.x)*8.)*.42;
        // Specks on the windscreen catch the sun near the axis of the lens.
        float motes=smoothstep(.78,.97,noise(lens*float2(840.,470.)));
        if(f.driveInfo.x==1.)c+=float3(.15,.09,.05)*exp(-r*9.)*sunlit*motes;
        float2 ghost=(uv-.5+(disc-.5)*.72)*float2(1.,f.up.w);
        c+=float3(.025,.061,.058)*sunlit*exp(-sq(length(ghost)*24.));
        float t=f.eye.w;
        lens=.5+(uv-.5)*.986+float2(.0016*sin(t*2.24),.0021*sin(t*6.1)+.001*sin(t*13.7));
        if(f.driveInfo.z>0.){
            // Reflected light comes from this frame's dash, including the wheel
            // and gauge cluster, so it changes with input, sun direction and shade.
            if(beauty.w<0.){
                float2 radius=float2(.00102,.00181)*(-beauty.w);
                float3 soft=c*2.;
                for(int j=0;j<8;j++){
                    float a=float(j)*pi*.25;
                    soft+=float3(hdr.sample(tap,uv+radius*float2(cos(a),sin(a)),level(0.)).rgb);
                }
                c=mix(c,soft*.1,.75);
            }else{
                c=autoGlass(c,uv,sunlit,delta,f,hdr);
            }
        }else if(f.driveInfo.x==1.){
            float4 reflection=cabin.sample(tap,float2(lens.x,.766+(.84-lens.y)*.78));
            c+=reflection.rgb*.045*smoothstep(.43,.89,uv.y)*(.4+sunlit);
        }
        c*=float3(1.23,1.12,1.01);
        c*=mix(float3(.54,.71,.78),float3(1.),smoothstep(-.05,.33,uv.y));
        lens.y-=.016*smoothstep(23.,39.,t);
        lens.x+=.025*smoothstep(23.,39.,t)-.028*smoothstep(1.,5.,t)*(1.-smoothstep(5.,10.,t));
    }
    float3 bloom=0.;
    for(int i=0;i<6;i++)bloom+=float3(glow.sample(tap,uv,level(float(i)+.6)).rgb)*(.026-i*.0026);
    for(int j=-4;j<=4;j++)bloom+=float3(glow.sample(tap,uv+float2(.011*j,0),level(2)).rgb)*float3(.0008,.0014,.0025);
    c+=bloom*float3(1.2,1.,.94);
    float exposure=mix(.78,1.52,f.forward.w)*(.98-.32*r2)*(.97-.003*f.settings.w);
    c*=exposure;
    // A mild iris response when the lens turns toward the setting sun.
    float angle=saturate(dot(f.forward.xyz,f.sun.xyz));
    c*=1.-.37*pow(angle,6.)*(1.-f.forward.w)*f.sun.w;
    float3 graded=filmic(c);
    float luma=dot(graded,float3(.2126,.7152,.0722));
    graded=mix(float3(luma),graded,.89);
    graded=pow(saturate(graded),float3(.45455));
    if(f.driveInfo.x==1.){
        float4 trim=cabin.sample(tap,lens);
        for(int j=0;j<8;j++){
            float a=float(j)*pi*.25;
            trim+=cabin.sample(tap,lens+.0013*float2(cos(a),1.78*sin(a)));
        }
        trim/=9.;
        graded=graded*(1.-trim.a)+trim.rgb*(.63+.24*sunlit);
    }
    float grain=(hash21(float2(xy)+fract(f.eye.w*1.17)*64.)-.5)*.013;
    graded=graded*.972+float3(.023,.024,.031)+grain;
    out.write(half4(half3(graded),1.h),xy);
}
