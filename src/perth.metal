#include <metal_stdlib>
#include <metal_raytracing>
using namespace metal;
using namespace raytracing;
constant float pi=3.14159265;
struct Frame {
    float4 eye,right,up,forward,sun,lightX,lightY,viewport,settings;
    float4 wake[64];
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
    p-=float3(0,90,200);
    return float3(dot(p,f.lightX.xyz)/f.lightX.w,dot(p,f.lightY.xyz)/f.lightY.w,.5+dot(p,f.sun.xyz)/26000.);
}
float3 transform(float3 p,float angle){
    float s=sin(angle),c=cos(angle);
    return float3(c*p.x-s*p.z,p.y,s*p.x+c*p.z);
}
float3 worldPoint(Vertex a,Instance obj,float time){
    float3 p=transform(a.p.xyz,obj.tint.x)*obj.pos.w+obj.pos.xyz;
    if(a.c.w>1000.){
        // Each instance wraps at the edge of the Narrows deck as a whole car.
        float z0=a.c.w-1000.;
        float z1=200.+340.*fract((z0-200.+time*a.uv.w)/340.);
        float2 u=(float2(z0,z1)-189.)/359.;
        p.xz+=a.uv.zw*((z1-z0)/a.uv.w);
        p.y+=18.4*(u.y*(1.-u.y)-u.x*(1.-u.x));
    }else if(any(a.uv.zw!=0))p+=float3(a.uv.z,a.c.w,a.uv.w)*time;
    if(a.p.w==6. && a.n.w>0.)p.x+=a.n.w*.045*sin(time*1.9+dot(p,float3(.19,.5,.1)));
    return p;
}
vertex float4 lightVertex(uint i [[vertex_id]],uint k [[instance_id]],device const Vertex *v [[buffer(0)]],
                          device const Instance *instances [[buffer(1)]],constant Frame &f [[buffer(2)]]){
    return float4(sunCoord(worldPoint(v[i],instances[k],f.eye.w),f),1);
}
vertex Interpolants mainVertex(uint i [[vertex_id]],uint k [[instance_id]],device const Vertex *verts [[buffer(0)]],
                               device const Instance *instances [[buffer(1)]],constant Frame &f [[buffer(2)]]){
    Vertex a=verts[i];Instance inst=instances[k];
    float3 p=worldPoint(a,inst,f.eye.w);
    float3 d=p-f.eye.xyz;
    float z=dot(d,f.forward.xyz);
    float2 screen=float2(dot(d,f.right.xyz),dot(d,f.up.xyz)/f.up.w)/f.right.w;
    screen+=z*float2(2,-2)*f.viewport.zw/f.viewport.xy;
    Interpolants o;
    o.pos=float4(screen,.5,z);
    o.world=p;o.normal=float4(transform(a.n.xyz,inst.tint.x),a.n.w);
    o.albedo=float4(a.c.xyz*inst.tint.yzw,a.c.w);
    o.uv=a.uv.xy;o.kind=a.p.w;
    return o;
}
float lineAA(float x,float width,float pixel){
    float dx=abs(fract(x+.5)-.5);
    float fine=1.-smoothstep(width-pixel*.45,width+pixel*.45,dx);
    return mix(fine,min(1.,2.*width),smoothstep(.28,.9,pixel));
}
fragment Surface materials(Interpolants in [[stage_in]],texture2d<float> map [[texture(0)]],constant Frame &f [[buffer(2)]]){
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
            c=mix(c,glassTint*(.24+.8*blinds),window);
            c=mix(c,c*.4,mullion*window);
            glass=window*.48;
        }
        float inhabited=smoothstep(.60,.85,.59*suite+.23*pane+.18*level);
        float officeLight=.22+.78*smoothstep(.29,.41,local.y)*(1.-smoothstep(.81,.91,local.y));
        inhabited*=mix(.66,officeLight,resolvable);
        emission=glass*inhabited*(.015+1.28*night*night)*mix(.35,1.62,pane);
        N=unit(N+float3(pane-.5,level-.5,suite-.5)*.012*resolvable);
    }else if(m==3){glass=.7;c*=.25;}
    else if(m==4){
        float2 q=p.xz;
        float stain=noise(q*.12)*.16+noise(q*1.17)*.12;
        c*=.72+stain+.17*noise(q*.03);
        c*=1.-.11*lineAA(q.x*.5,.02,footprint*.31);
        c*=1.-.09*lineAA(q.y*.25,.01,footprint*.2);
    }else if(m==5){
        constexpr sampler groundSampler(coord::normalized,address::clamp_to_edge,filter::linear,mip_filter::linear,max_anisotropy(4));
        c*=map.sample(groundSampler,uv).xyz;
        c*=.89+.15*noise(p.xz*.22)+.11*noise(p.xz*2.1);
    }else if(m==6){
        float detail=noise(seed*2.4)*.65+noise(seed*6.)*.35;
        if(param>.1&&footprint<.55){
            if(param>1.2&&detail<.41)discard_fragment();
            if(detail<.36&&abs(dot(N,unit(p-f.eye.xyz)))<.75)discard_fragment();
        }
        c*=mix(.47,1.48,detail)*(.82+.36*noise(seed*.61));
        N=unit(N+float3(detail-.5,.16,noise(seed*1.6)-.5)*.86);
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
    }else if(m==13){glass=.21;}
    else if(m==0){c*=.94+.12*noise(seed*.72);}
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
    float3 T=exp(-dist*extinction*float3(.88,1.,1.18));
    return mix(haze,c,T);
}
float shadeAt(float3 p,float3 N,constant Frame &f,depth2d<float> sm){
    constexpr sampler pc(coord::normalized,address::clamp_to_edge,filter::linear,compare_func::greater_equal);
    float3 sc=sunCoord(p+N*.24,f);
    float2 uv=sc.xy*float2(.5,-.5)+.5;
    if(f.sun.w==0.)return 0.;
    if(any(abs(sc.xy)>.999))return .80*f.sun.w;
    float z=sc.z+.31/26000.;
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
    if(kind==1||kind==2||kind==3){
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
        float2 offset=p-(w.xy+f.eye.w*w.zw);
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
        float3 delta=f.eye.xyz+viewVector(q,f)*(.5/z)-p;
        float len=length(delta);
        occ+=saturate((dot(delta,n)-.023)/max(.02,len)-.05)*saturate(1.-len/10.);
    }
    return max(.31,1.-occ*.148);
}
kernel void illuminate(uint2 xy [[thread_position_in_grid]],constant Frame &f [[buffer(0)]],
            device const Vertex *mesh [[buffer(1)]],primitive_acceleration_structure city [[buffer(2)]],
            texture2d<half,access::read> albedo [[texture(0)]],texture2d<half,access::read> normals [[texture(1)]],
            depth2d<float,access::read> depth [[texture(2)]],depth2d<float> shadow [[texture(3)]],
            texture2d<half> sky [[texture(4)]],texture2d<half,access::read_write> hdr [[texture(5)]]){
    float3 v=viewVector(float2(xy),f);
    float3 d=unit(v);
    float distZ=.5/max(1.e-8f,depth.read(xy));
    float3 p=f.eye.xyz+v*distZ;
    float dist=distZ*length(v);
    float3 color;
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
        if(f.settings.z<.5&&dist<2400.&&m!=6&&m!=7&&m!=14)
            ao*=mix(ambientVisibility(p,n,xy,f,city),1.,smoothstep(1100.,2400.,dist));
        color=diffuse(b.xyz,n,p,sun,ao,m==6,f);
        float spec=b.w;
        if(spec>.001){
            if(dot(n,d)>0.)n=-n;
            float3 r=reflect(d,n);
            float3 env=skyLight(r,f,sky,3.);
            if(r.y<0.)env*=mix(.13,.87,exp(9.*r.y));
            float3 reflection=env;
            if(dist<3600.&&f.settings.z<.5&&r.y<.9)
                reflection=traceReflect(p+n*.095,r,env,.08,f,mesh,city,shadow);
            float fresnel=pow5(1.-saturate(-dot(n,d)));
            float strength=mix(.31*spec,.68,fresnel);
            color=color*(1.-strength)+reflection*strength*float3(.63,.83,1.)*(.61+.39*ao);
            color+=sun*spec*float3(7.,4.5,2.1)*pow(saturate(dot(r,f.sun.xyz)),1100.)*(1.-f.forward.w);
        }
        if(m==7||m==14)color+=b.xyz*encoded.w;
        else color+=mix(float3(1.,.54,.25),float3(.69,.84,1.),noise(floor(p.xz*.022)+floor(p.y*.26)))*encoded.w;
        if(m==5||m==8){
            float light=noise(p.xz*.052);
            color+=float3(.15,.074,.026)*pow(light,5.)*f.forward.w;
        }
        color=aerial(color,d,dist,f);
    }
    float sample=f.settings.x;
    if(sample>0.)color=mix(float3(hdr.read(xy).xyz),color,1./(sample+1.));
    hdr.write(half4(half3(clamp(color,0.,48.)),1.h),xy);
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
kernel void grade(uint2 xy [[thread_position_in_grid]],constant Frame &f [[buffer(0)]],
           texture2d<half> hdr [[texture(0)]],texture2d<half> glow [[texture(1)]],
           texture2d<half,access::write> out [[texture(2)]]){
    constexpr sampler tap(coord::normalized,address::clamp_to_edge,filter::linear,mip_filter::linear);
    float2 uv=(float2(xy)+.5)/f.viewport.xy,q=uv-.5;
    float r2=dot(q,q);
    uv-=q*r2*.008;
    float3 c=float3(hdr.sample(tap,uv,level(0)).rgb);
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
    float grain=(hash21(float2(xy)+fract(f.eye.w*1.17)*64.)-.5)*.013;
    graded=graded*.972+float3(.023,.024,.031)+grain;
    out.write(half4(half3(graded),1.h),xy);
}
