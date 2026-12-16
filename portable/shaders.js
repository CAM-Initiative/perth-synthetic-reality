// The camera uses metres in east/up/south coordinates. A 1 m near plane
// and an infinite far plane keep the reflection and main view in sync.
const common = `#version 300 es
precision highp float;
uniform vec3 eye, right, up, forward;
uniform float night, time;
uniform vec3 sun;
const vec3 civicOrigin = vec3(-355.,80.,1456.);
vec3 shadowPos(vec3 p,bool closeup) {
    if(closeup) p-=civicOrigin;
    vec3 east = normalize(cross(sun,vec3(0,1,0)));
    vec3 coords=vec3(dot(p,east),dot(p,cross(east,sun)),-dot(p,sun));
    return coords/(closeup ? vec3(112.,112.,1200.) : vec3(2700.,880.,7000.));
}
`;
const atmosphere = `
uniform sampler2D sky;
float hash(vec2 p) {
    vec3 a=fract(p.xyx*vec3(.1031,.103,.0973));
    a+=dot(a,a.yzx+33.33);
    return fract((a.x+a.y)*a.z);
}
float sunlight() {
    return smoothstep(0.,.065,sun.y);
}
vec3 solarTint() {
    return mix(vec3(1.,.76,.41),vec3(1.,.34,.12),smoothstep(.08,.6,night));
}
vec3 solarDisk(vec3 ray) {
    if(sun.y<=0. || ray.y<=0.) return vec3(0.);
    float disk=1.-smoothstep(.004,.006,length(ray-sun));
    float halo=pow(clamp(dot(ray,sun),0.,1.),24000.);
    return solarTint()*(1.45*disk+.56*halo)*smoothstep(0.,.016,sun.y);
}
vec3 skyLight(vec3 ray) {
    float angle=atan(dot(ray.xz,vec2(sun.z,-sun.x)),dot(ray.xz,sun.xz));
    float latitude=asin(clamp(ray.y,0.,1.));
    vec2 uv=vec2(.5+angle/6.283185,.998-latitude*.6356);
    vec3 c=textureLod(sky,uv,0.).rgb;
    // The panorama contains a photographed sun at 8.3°. Sample nearby cloud
    // cover there so only the moving light can create a disk or a reflection.
    float sunDistance=length(vec2(angle,latitude-.145));
    if(sunDistance<.14) {
        vec2 offset=vec2(.024,0.);
        vec3 clouds=.5*(textureLod(sky,uv-offset,0.).rgb+textureLod(sky,uv+offset,0.).rgb);
        c=mix(clouds,c,smoothstep(.045,.14,sunDistance));
    }
    float mu=clamp(dot(ray,sun),0.,1.);
    float glow=pow(mu,10.)*(1.-smoothstep(.55,1.,night));
    float edge=exp(-latitude*4.5);
    // Night uses the cloud layer alone, before adding the sun and its halo.
    vec3 dusk=c*vec3(.075,.107,.202)+vec3(.067,.035,.066)*edge;
    c*=mix(vec3(.71,.88,1.08),vec3(1.32,.97,.71),clamp(.65*edge+.95*glow,0.,1.));
    vec3 col=mix(c,dusk,night);
    return col+solarTint()*(.19*glow+.32*pow(mu,540.)*sunlight());
}
vec3 air(vec3 ray) {
    return skyLight(ray)+solarDisk(ray);
}
vec3 horizon(vec3 dir) {
    vec3 low=normalize(vec3(dir.x,.003,dir.z));
    return mix(skyLight(low),mix(vec3(.79,.74,.74),vec3(.13,.13,.21),night),.44);
}
float outskirts(vec2 p) {
    return smoothstep(2300.,3950.,max(abs(p.x),abs(p.y)));

}
`;
export const meshVS =
  common +
  `
layout(location=0) in vec4 point;
layout(location=1) in vec2 tex;
layout(location=2) in vec4 rgba;
// Drive mode, mobile 1: the vertices of a car use 1/256 m in the car frame (car.js).
// Each instance has the position and the heading of its car (place), the road slope
// along the car and across it (tilt), paint colour and roof profile.
layout(location=3) in vec4 place;
layout(location=4) in vec2 tilt;
layout(location=5) in vec4 paint;
uniform int pass;
// With mobile 2 the vertices are the road layer (road_mesh.py): metres, matte.
uniform highp int mobile;
// With hide 1 the vertices with bit 5 of the material field are not drawn: the
// stationary vehicles of the city, which the drive mode replaces with whole cars.
uniform int hide;
out vec3 p;
out vec2 uv;
out vec4 color;
flat out int kind;
flat out int civic;
void main(){
    civic=(int(point.w)>>4)&1;
    p=civic==1 ? civicOrigin+point.xyz/256. : point.xyz/vec3(8.,64.,8.);
    uv=tex/16.;
    color=rgba;
    kind=int(point.w)&15;
    if(mobile==1){
        vec3 q=point.xyz/256.;
        // Keep the same tyre contact patches and beltline. Raise the
        // crossover roof and carry it further back over the rear axle.
        float roof=paint.a*clamp((q.y-.95)*2.1,0.,1.);
        q.y+=.187*roof;
        q.z-=.365*roof*smoothstep(.15,1.15,-q.z);
        float s=sin(place.w),c=cos(place.w);
        p=place.xyz+vec3(q.x*c+q.z*s,q.y+dot(q.zx,tilt),q.z*c-q.x*s);
        if(kind==13) color.rgb=paint.rgb;
    }
    if(mobile==2){p=point.xyz;kind=0;}
    if(hide==1&&mobile==0&&(int(point.w)&32)!=0){gl_Position=vec4(2.,2.,2.,1.);return;}
    if(pass==0||pass==3){gl_Position=vec4(shadowPos(p,pass==3),1.);return;}
    vec3 v=p*vec3(1,pass==1?-1:1,1)-eye;
    float z=dot(v,forward);
    gl_Position=vec4(dot(v,right),dot(v,up),z-2.,z);
}
`;
export const meshFS =
  common +
  atmosphere +
  `
in vec3 p;
in vec2 uv;
in vec4 color;
flat in int kind;
flat in int civic;
uniform highp int mobile;
uniform sampler2D ground;
uniform highp sampler2DShadow shadow;
uniform highp sampler2DShadow localShadow;
out vec4 frag;
void main(){
    vec3 N=normalize(cross(dFdx(p),dFdy(p)));
    if(N.y<0. && kind==5) N=-N;
    vec3 v=normalize(p-eye);
    vec3 coord=.5+.5*shadowPos(p+N*(civic==1?.055:.45),civic==1);
    coord.z-=civic==1?.000035:.00014;
    float visibility=civic==1 ? texture(localShadow,coord) : texture(shadow,coord);
    float direct=max(0.,dot(N,sun))*visibility*sunlight();
    vec3 col=color.rgb;
    if(kind==5) col*=texture(ground,p.xz/7800.+.5).rgb;
    vec3 lit=col*(vec3(.39,.48,.62)+N.y*.14+direct*vec3(.75,.46,.24));
    lit*=mix(vec3(1),vec3(.2,.23,.35),night);
    if(mobile==1 && (kind==3||kind==13||kind==9)){
        // Automotive glass has a dark cabin behind it. The reflected sky
        // brightens at grazing angles and each panel catches a sun glint.
        vec3 r=reflect(v,N);
        float edge=pow(1.-clamp(abs(dot(v,N)),0.,1.),4.);
        vec3 sheen=skyLight(r)*smoothstep(-.36,.14,r.y);
        float glint=pow(max(0.,dot(r,sun)),112.)*sunlight()*visibility;
        if(kind==3) lit=.57*lit+sheen*(.22+.44*edge);
        else lit+=sheen*(.09+.13*max(N.y,0.)+.26*edge);
        lit+=solarTint()*glint*.54;
    }else if(kind==1||kind==2||kind==3){
        vec2 grid=uv/vec2(kind==2?3.3:1.65,max(2.7,color.a*15.94));
        vec2 cell=fract(grid);
        float fade=1.-smoothstep(.55,1.5,fwidth(grid.x)+fwidth(grid.y));
        float pane=hash(floor(grid)+floor(color.rg*30.));
        vec2 edges=min(cell,1.-cell);
        float glazing=kind==2 ? step(.18,min(edges.x,edges.y)) : step(.035,edges.x)*step(.105,edges.y);
        glazing=mix(kind==2?.42:.8,glazing,fade);
        if(kind==3) glazing=1.;
        vec3 r=reflect(v,N);
        vec3 reflection=air(r)*mix(.34,.77,smoothstep(-.12,.09,r.y));
        reflection*=1.+(pane-.5)*fade*.22;
        float lamps=mix(.52,.95,hash(floor(grid*.23)));
        float litPane=smoothstep(.62,.85,pane);
        if(civic==1) {
            // Continuous balcony glass reflects sky but doesn't emit apartment light.
            float room=hash(floor(grid/vec2(2.,1.))+floor(p.y/3.8));
            litPane=kind==3 ? 0. : smoothstep(.44,.73,room)*(.72+.28*pane);
        }
        vec3 light=vec3(1.,.88,.71)*litPane*lamps*night*night;
        lit=mix(lit,.26*lit+.74*reflection+light,glazing);
    }
    if(kind==7||kind==14) {
        if(mobile==1) lit+=col*((kind==14?.51:.16)+night*.89);
        else if(civic==1) lit+=col*(.22+1.45*night)*min(2.,max(.8,color.a*15.94));
        else lit+=vec3(1.,.73,.35)*night;
    }
    float fog=1.-exp(-length(p-eye)*.00032);
    vec3 haze=mix(vec3(.78,.72,.7),vec3(.14,.14,.24),night);
    lit=mix(lit,haze,fog);
    frag=vec4(mix(lit,horizon(v),outskirts(p.xz)),1.);
}
`;
export const planeVS =
  common +
  `
out vec2 screen;
void main(){
    screen=vec2(gl_VertexID==1?3.:-1.,gl_VertexID==2?3.:-1.);
    gl_Position=vec4(screen,0,1);
}
`;
export const planeFS =
  common +
  atmosphere +
  `
in vec2 screen;
uniform sampler2D mirror;
out vec4 frag;
float noise(vec2 p){
    vec2 q=floor(p),u=fract(p);
    u=u*u*(3.-2.*u);
    return mix(mix(hash(q),hash(q+vec2(1,0)),u.x),
               mix(hash(q+vec2(0,1)),hash(q+1.),u.x),u.y);
}
void main(){
    vec3 d=forward+screen.x*right/dot(right,right)+screen.y*up/dot(up,up);
    vec3 v=normalize(d);
    if(v.y>=-.002){
        vec3 skyColor=mix(horizon(v),skyLight(v),smoothstep(.0,.06,v.y));
        frag=vec4(skyColor+solarDisk(v),1.);
        gl_FragDepth=1.;
        return;
    }
    float dist=-eye.y/d.y;
    vec2 p=eye.xz+d.xz*dist;
    float a=noise(p*vec2(.44,1.2)+vec2(time*.32,time*.72))-.5;
    float b=noise(p*vec2(.085,.21)-time*.34)-.5;
    vec2 ripple=vec2(a*.006+b*.005,a*.031+b*.016);
    vec4 reflected=texture(mirror,screen*.5+.5+ripple);
    vec3 r=normalize(vec3(v.x,-v.y,v.z)+vec3(ripple*1.9,.0));
    vec3 surface=mix(air(r),reflected.rgb,reflected.a);
    vec3 deep=mix(vec3(.055,.16,.23),vec3(.013,.028,.064),night);
    vec3 water=mix(deep,surface,.31+.62*pow(1.+v.y,4.));
    water+=vec3(1.,.79,.5)*sunlight()*(1.-night)*pow(max(0.,dot(r,sun)),1750.);
    vec3 distant=mix(horizon(v),mix(vec3(.55,.55,.61),vec3(.07,.085,.15),night),
                     .7*smoothstep(.0,.115,-v.y));
    float blend=max(outskirts(p),smoothstep(2250.,3800.,dist));
    frag=vec4(mix(water*(1.+a*.075),distant,blend),1.);
    gl_FragDepth=1.-1./dist;
}
`;
