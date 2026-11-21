struct Inst {float4 x,y,z,p,ox,oy,oz,op,color,params;};
struct Light {float4 pos,color,dir;};
cbuffer View : register(b0) {
 float4 eye,right,up,front,oldEye,oldRight,oldUp,oldFront; // eye.w = tangent, right.w = aspect
 float4 screen; // resolution, current jitter in NDC
 float4 oldJ; // previous jitter, time, dt
 float4 flags; // lights, tilesX, history valid, quality
 float4 post; // AO, SSR, bloom, exposure bias
 float4 optics; // shutter, focus distance, dof, TAA
 float4 tuning; // automatic exposure, adaptation rate, history weight, reflection gain
 float4 feet[8]; // contact occlusion under walking rigs
};
StructuredBuffer<Inst> instances:register(t0);
StructuredBuffer<Light> lights:register(t1);
StructuredBuffer<uint> tileList:register(t2);
Texture2D<float4> baseTex:register(t3),normalTex:register(t4),motionTex:register(t5);
Texture2D<float> depthTex:register(t6),shadowTex:register(t7);
Texture2D<float4> hdrTex:register(t8),historyTex:register(t9),bloomTex:register(t10),fontTex:register(t11);
StructuredBuffer<float> meter:register(t12);
StructuredBuffer<float4> sparks:register(t13);
Texture2DArray<float4> surfaces:register(t14);
Texture2D<float3> dusk:register(t15);
Texture2DArray<float4> compressorMaps:register(t16);
RWStructuredBuffer<uint> outTiles:register(u0);
RWStructuredBuffer<float> outMeter:register(u1);
SamplerState linearClamp:register(s0);
SamplerState materialWrap:register(s1);
static const float nearZ=.07,farZ=125;
float4 clipPos(float3 p,float4 e,float4 r,float4 u,float4 f,float2 jitter){
 float3 d=p-e.xyz;float z=dot(d,f.xyz);return float4(float2(dot(d,r.xyz)/(e.w*r.w),dot(d,u.xyz)/e.w)+jitter*z,(z-nearZ)*farZ/(farZ-nearZ),z);
}
float4 project(float3 p){return clipPos(p,eye,right,up,front,screen.zw);}
float2 uvOf(float4 p){return p.xy/max(.001,p.w)*float2(.5,-.5)+.5;}
float viewZ(float z){return nearZ*farZ/(farZ-z*(farZ-nearZ));}
float3 worldAt(float2 uv,float z){float2 q=(uv*2-1)*float2(1,-1)-screen.zw;return eye.xyz+(front.xyz+right.xyz*q.x*eye.w*right.w+up.xyz*q.y*eye.w)*z;}
static const float3 sun= float3(.324,.398,.8586);
float4 lightClip(float3 p){float3 r=normalize(cross(float3(0,1,0),-sun)),u=cross(-sun,r);return float4(dot(p,r)/37,dot(p,u)/37,(55-dot(p,sun))/110,1);}
struct Vert{float3 p:POSITION;float3 n:NORMAL;float2 uv:TEXCOORD;};
struct Geo{float4 pos:SV_Position;float3 w:WORLD;float3 n:NORMAL;float2 uv:TEXCOORD0;float4 previous:TEXCOORD1;nointerpolation uint id:INDEX;};
float3 location(Inst i,float3 p){return i.p.xyz+i.x.xyz*p.x+i.y.xyz*p.y+i.z.xyz*p.z;}
Geo Geometry(Vert v,uint id:SV_InstanceID){Inst i=instances[id];Geo o;o.w=location(i,v.p);o.n=normalize(i.x.xyz*v.n.x/max(.000001,dot(i.x.xyz,i.x.xyz))+i.y.xyz*v.n.y/max(.000001,dot(i.y.xyz,i.y.xyz))+i.z.xyz*v.n.z/max(.000001,dot(i.z.xyz,i.z.xyz)));o.pos=project(o.w);o.uv=v.uv;o.id=id;o.previous=clipPos(i.op.xyz+i.ox.xyz*v.p.x+i.oy.xyz*v.p.y+i.oz.xyz*v.p.z,oldEye,oldRight,oldUp,oldFront,oldJ.xy);return o;}
float4 Shadow(Vert v,uint id:SV_InstanceID):SV_Position{return lightClip(location(instances[id],v.p));}
float hash(float3 p){p=frac(p*.1031);p+=dot(p,p.yzx+33.33);return frac((p.x+p.y)*p.z);}
float noise(float3 p){float3 i=floor(p),f=frac(p);f=f*f*(3-2*f);return lerp(lerp(lerp(hash(i),hash(i+float3(1,0,0)),f.x),lerp(hash(i+float3(0,1,0)),hash(i+float3(1,1,0)),f.x),f.y),lerp(lerp(hash(i+float3(0,0,1)),hash(i+float3(1,0,1)),f.x),lerp(hash(i+float3(0,1,1)),hash(i+1),f.x),f.y),f.z);}
struct GBuffer{float4 base:SV_Target0;float4 norm:SV_Target1;float4 motion:SV_Target2;};
GBuffer Material(Geo g){Inst i=instances[g.id];int mat=(int)i.params.x;float3 n=normalize(g.n),p=g.w,c=i.color.rgb;
 if(i.params.z>0||i.params.w>0){float3 d=g.w-i.p.xyz;p=float3(dot(d,normalize(i.x.xyz)),dot(d,normalize(i.y.xyz)),dot(d,normalize(i.z.xyz)));}
 if(mat==8){clip(-dot(n,normalize(i.z.xyz))-.97);uint k=(uint)i.params.y-32;float2 uv=(float2(k%16,k/16)*64+g.uv*float2(56,64))/float2(1024,384);clip(fontTex.Sample(linearClamp,uv).r-.35);}
 float grain=noise(p*38),patch=noise(p*1.23),stain=noise(p*.32+3);float3 an=abs(n);float2 q=an.y>max(an.x,an.z)?p.xz:an.x>an.z?p.zy:p.xy;
 float rough=mat==0?.32:mat==1?.78:mat==6?.87:.49;float metal=mat==0?.83:mat==3?.72:mat==2?.40:.06;
 if(mat==1||mat==2||mat==0){int layer=mat==1?0:3;float3 t=an.y>max(an.x,an.z)?float3(1,0,0):an.x>an.z?float3(0,0,1):float3(1,0,0);
  float3 b=an.y>max(an.x,an.z)?float3(0,0,1):float3(0,1,0);t=normalize(t-n*dot(t,n));b=normalize(b-n*dot(b,n)-t*dot(b,t));
  float2 uv=q*(i.params.z>.5?1.5:mat==1?.35:.52);float3 albedo=pow(max(.001,surfaces.Sample(materialWrap,float3(uv,layer)).rgb),2.2);
  float3 tangent=surfaces.Sample(materialWrap,float3(uv,layer+1)).rgb*2-1,arm=surfaces.Sample(materialWrap,float3(uv,layer+2)).rgb;
  c=mat==1?albedo*.78:c*lerp(.46,1.48,saturate(dot(albedo,float3(.3,.59,.11))*2.5));c*=lerp(.66,1,arm.r);
  rough=lerp(rough,arm.g,mat==1?.8:.53);if(mat==0)metal=lerp(metal,arm.b,.4);n=normalize(n+t*tangent.x*.7+b*tangent.y*.7);}
 if(mat==11){
    float3 arm=compressorMaps.Sample(materialWrap,float3(g.uv,2)).rgb;
    c=pow(max(.001,compressorMaps.Sample(materialWrap,float3(g.uv,0)).rgb),2.2)*lerp(.52,1,arm.r);
    float3 bump=compressorMaps.Sample(materialWrap,float3(g.uv,1)).rgb*2-1;
    float3 dp1=ddx(g.w),dp2=ddy(g.w);float2 uv1=ddx(g.uv),uv2=ddy(g.uv);
    float det=uv1.x*uv2.y-uv2.x*uv1.y;
    if(abs(det)>1e-12){float3 T=normalize((dp1*uv2.y-dp2*uv1.y)*sign(det));
        float3 B=normalize((dp2*uv1.x-dp1*uv2.x)*sign(det));n=normalize(T*bump.x-B*bump.y+n*bump.z);}
    rough=arm.g;metal=arm.b;
 }
 if(mat!=4&&mat!=8&&mat!=11){
  if(mat==9){float2 weave=q*390;float detail=saturate(1-max(fwidth(weave.x),fwidth(weave.y)));
    c*=.83+.13*grain+.08*detail*(cos(weave.x)*sin(weave.y));rough=.88;metal=0;}
  if(mat==10){float3 dl=g.w-i.p.xyz;float3 local=abs(float3(dot(dl,i.x.xyz)/dot(i.x.xyz,i.x.xyz),dot(dl,i.y.xyz)/dot(i.y.xyz,i.y.xyz),dot(dl,i.z.xyz)/dot(i.z.xyz,i.z.xyz)));
    float rim=smoothstep(.405,.485,max(min(local.x,local.y),max(min(local.y,local.z),min(local.x,local.z))));
    float chip=rim*smoothstep(.42,.64,grain*.7+patch*.3);c=lerp(c,float3(.33,.30,.25),chip*.74);rough=.43+.12*patch;metal=.24+chip*.45;
    if(i.params.w>0){
      // Model-local folded panel returns, finish scuffs and recessed quarter-turn
      // fasteners. Only broad enamel panels carry inspection covers.
      float3 dims=float3(length(i.x.xyz),length(i.y.xyz),length(i.z.xyz));
      float3 coord=p/dims,ln=abs(float3(dot(n,normalize(i.x.xyz)),dot(n,normalize(i.y.xyz)),dot(n,normalize(i.z.xyz))));
      float2 uv,metric;
      if(ln.x>max(ln.y,ln.z)){uv=coord.zy;metric=dims.zy;}else if(ln.y>ln.z){uv=coord.xz;metric=dims.xz;}else{uv=coord.xy;metric=dims.xy;}
      float2 aq=abs(uv-float2(.015,-.012));float mm=i.params.z>.5?.00075:.0019;
      float2 trim=(aq-float2(.345,.334))*metric;float edgeD=max(max(trim.x,trim.y),dot(trim,float2(.707,.707))+.055*min(metric.x,metric.y));
      float aa=max(fwidth(edgeD),mm*.35);
      float panelSeam=1-smoothstep(mm,mm+aa,abs(edgeD));float mask=step(i.params.z>.5?.052:.15,min(metric.x,metric.y));
      float2 pins=(aq-float2(.286,.260))*metric;float d=length(pins);
      float pinRing=1-smoothstep(mm*.6,mm*.6+aa,abs(d-mm*2.3));
      float slot=(1-smoothstep(mm*.38,mm*.38+aa,abs(pins.x+pins.y*.55)))*(1-smoothstep(mm*1.55,mm*2.1,d));
      float scratch=noise(float3(uv*float2(21,176),3))*.45+noise(float3(uv*16,4))*.55;
      c*=1-mask*(.60*panelSeam+.40*pinRing+.33*slot);c=lerp(c,float3(.38,.37,.326),.47*mask*smoothstep(.66,.81,scratch)*(.3+.7*rim));
      rough=clamp(rough+.11*(scratch-.45)-.14*pinRing*mask,.18,.7);
    }}
  c*=.75+.23*patch+.17*grain;
  float grime=smoothstep(.49,.89,stain+.16*patch);c=lerp(c,c*float3(.49,.38,.25),.63*grime);rough+=.16*grime;
  if(mat==0||mat==2){float rust=smoothstep(.68,.84,.56*stain+.29*patch+.15*grain);c=lerp(c,float3(.29,.106,.039),rust);metal*=1-rust;rough+=rust*.24;}
  float2 grid=abs(frac(q*float2(.58,.83)+.5)-.5);float seam=1-smoothstep(.003,.012,min(grid.x,grid.y));if(mat==1||mat==2){c*=1-.31*seam;rough+=.1*seam;}
  float drip=noise(float3(q.x*6,q.y*.26,2))*noise(float3(q.x*1.9,q.y*.56,1));float oxide=smoothstep(.38,.64,drip+.18*stain)*(.4+.6*(1-abs(n.y)));
  if(mat==0||mat==2){c=lerp(c,float3(.22,.09,.035),oxide*.58);rough+=.14*oxide;}
  if(mat==1){float cracks=noise(float3(q*2.4,3))+.21*noise(float3(q*8,1));c*=1-.32*(1-smoothstep(.003,.013,abs(cracks-.57)))*smoothstep(.50,.73,patch);}
  if(mat==3){float2 gr=abs(frac(q*9)-.5);c*=.46+.54*smoothstep(.16,.31,max(gr.x,gr.y));}
  if(mat==5)c*=lerp(.13,1,smoothstep(.45,.52,frac((q.x+q.y)*2.7)));
  if(!i.params.w&&mat!=1&&abs(g.n.y)<.3){float tide=1.16+.027*noise(float3(p.xz*2,4));float damp=1-smoothstep(tide-.10,tide+.07,p.y);
    c*=lerp(1,float3(.53,.65,.55),damp);rough=lerp(rough,.38,damp*.65);
    c=lerp(c,float3(.29,.31,.26),.48*(1-smoothstep(.006,.032,abs(p.y-tide))));}
  // Surface-space procedural height field converted to a world-space perturbation.
  float height=(grain*(mat==1?.003:.0010)+patch*.006)*(i.params.z||i.params.w?.24:1);float3 t=cross(ddy(g.w),n),b=cross(n,ddx(g.w));float det=dot(ddx(g.w),t);
  n=normalize(n-sign(det)*(ddx(height)*t+ddy(height)*b)/max(abs(det),.00001));
 }
 // Rain collects on slab low spots and beside trench drains. Raised, porous islands
 // keep their normal map; shallow water flattens it and reveals the sky and lamps.
 if(mat==1 && g.n.y>.87 && g.w.y<.1){float2 q0=g.w.xz;
  float field=.51*noise(float3(q0*.36,7))+.30*noise(float3(q0*.95,2))+.19*noise(float3(q0*2.6,8));
  field+=.14*exp(-abs(abs(q0.x)-3.45)*1.7);
  float wet=smoothstep(.42,.60,field);float pool=smoothstep(.54,.605,field);
  c*=lerp(.55,.14,wet);n=normalize(lerp(n,float3(0,1,0),pool*.96));rough=lerp(rough,.145,pool);metal=lerp(metal,.085,pool);}
 GBuffer o;o.base=float4(saturate(c),metal);o.norm=float4(n,clamp(rough,.09,1));o.motion=float4(g.pos.xy/screen.xy-uvOf(g.previous),i.color.w,i.params.z>0?1:i.params.w>0?.25:0);return o;
}
struct Full{float4 p:SV_Position;float2 uv:TEXCOORD;};
Full Screen(uint id:SV_VertexID){Full o;o.uv=float2((id<<1)&2,id&2);o.p=float4(o.uv*float2(2,-2)+float2(-1,1),0,1);return o;}
#define TILE_SIZE 16
#define TILE_CAP 48
[numthreads(64,1,1)]
void Tile(uint3 group:SV_GroupID,uint lane:SV_GroupIndex){
 uint offset=(group.x+group.y*(uint)flags.y)*(TILE_CAP+1);
 // One group per tile. Conservative screen-space sphere bounds cover transparent depths too.
 if(lane==0)outTiles[offset]=0;
 DeviceMemoryBarrierWithGroupSync();
 for(uint i=lane;i<(uint)flags.x;i+=64){Light l=lights[i];float3 d=l.pos.xyz-eye.xyz;float z=dot(d,front.xyz),r=l.pos.w;if(z+r<=nearZ)continue;
 float2 a=float2(dot(d,right.xyz)/(eye.w*right.w),-dot(d,up.xyz)/eye.w);float2 c=.5+.5*a/max(nearZ,z);
 float2 extent=.5*r/max(nearZ,z-r)*(1/float2(eye.w*right.w,eye.w)+abs(a)/max(nearZ,z));
 float2 lo=group.xy*TILE_SIZE/screen.xy,hi=(group.xy+1)*TILE_SIZE/screen.xy;
 if(z<=r||(all(c+extent>=lo)&&all(c-extent<=hi))){uint ix;InterlockedAdd(outTiles[offset],1,ix);if(ix<TILE_CAP)outTiles[offset+1+ix]=i;}}
}
float3 fres(float3 f,float h){return f+(1-f)*pow(1-saturate(h),5);}
float3 brdf(float3 c,float m,float rough,float3 n,float3 v,float3 l){float3 h=normalize(v+l);float nv=max(.015,dot(n,v)),nl=saturate(dot(n,l)),nh=saturate(dot(n,h)),vh=saturate(dot(v,h));
 float a=rough*rough,a2=a*a,t=nh*nh*(a2-1)+1,D=a2/(3.14159*t*t+.00001);
 float G=.5/max(.0001,nl*sqrt(nv*nv*(1-a2)+a2)+nv*sqrt(nl*nl*(1-a2)+a2));float3 F=fres(lerp(.04,c,m),vh);return ((1-F)*(1-m)*c*.31831+D*G*F)*nl;}
float shadowAt(float3 p,float3 n){float3 q=lightClip(p+n*.025).xyz;float2 uv=q.xy*float2(.5,-.5)+.5;float s=0;[unroll]for(int x=-1;x<=1;x++)[unroll]for(int y=-1;y<=1;y++){float z=shadowTex.SampleLevel(linearClamp,uv+float2(x,y)/2048,0);s+=q.z-.00065<=z?1:0;}return s/9;}
float3 skyAt(float3 d,float lod){float x=d.x*.936-d.z*.352,z=d.x*.352+d.z*.936;
 float y=d.y*.932-z*.362;z=z*.932+d.y*.362;
 float2 uv=float2(frac(.5996+atan2(x,z)/6.283185),acos(clamp(y,-1,1))/3.14159);
 return dusk.SampleLevel(materialWrap,uv,lod)*float3(1.03,.93,.87);}
float3 env(float3 d){return lerp(float3(.031,.034,.034),min(2.1,skyAt(d,6))*.44,smoothstep(-.1,.65,d.y));}
float wallHorizon(float3 p,float3 d){
 float2 dist=(float2(d.x>0?21.6:-21.6,d.z>0?25:-25)-p.xz)/(d.xz+float2(.00001,.00001));
 float t=max(0,min(dist.x,dist.y));return smoothstep(8.7,12.1,p.y+t*d.y);}
uint listAt(float2 p){return ((uint)p.x/TILE_SIZE+(uint)p.y/TILE_SIZE*(uint)flags.y)*(TILE_CAP+1);}
float3 incident(Light l,float3 p,out float3 dir){float3 delta=l.pos.xyz-p;float d=max(.02,length(delta));dir=delta/d;float fall=saturate(1-pow(d/l.pos.w,4));float cone=l.dir.w<0?1:smoothstep(l.dir.w,min(.999,l.dir.w+.17),dot(-dir,l.dir.xyz));return l.color.rgb*(l.color.w*fall*fall*cone/(1+d*d));}
float4 Illuminate(Full i):SV_Target{int2 ix=int2(i.p.xy);float z=depthTex.Load(int3(ix,0));float3 p=worldAt(i.uv,viewZ(z)),v=normalize(eye.xyz-p);
 if(z>=.999999)return float4(min(6,skyAt(-v,0)*.25),1);float4 c=baseTex.Load(int3(ix,0)),nr=normalTex.Load(int3(ix,0)),extra=motionTex.Load(int3(ix,0));float3 n=normalize(nr.xyz);
 float ao=1;if(post.x>0){float blocked=0;float dz=viewZ(z);int count=flags.w>1?12:flags.w>0?7:4;for(int k=0;k<count;k++){float a=k*2.39996;float2 uv=i.uv+float2(cos(a),sin(a))*((.20+.075*k)/max(1,dz))/float2(right.w,1);float3 dp=worldAt(uv,viewZ(depthTex.SampleLevel(linearClamp,uv,0)))-p;blocked+=saturate(dot(n,normalize(dp+.00001))-.06)*saturate(1-length(dp)/2.1);}ao=saturate(1-post.x*blocked/count*2);}
 float shelter=lerp(.95,.46,smoothstep(10,18,abs(p.x)));float3 R=reflect(-v,n);
 if(n.y>.5){[unroll]for(int j=0;j<8;j++){float4 foot=feet[j];float2 dp=(p.xz-foot.xz)/max(.01,foot.w);float contact=exp(-dot(dp,dp)*.76)*saturate(1-abs(p.y-foot.y)*6);ao*=1-contact*.72*step(.01,foot.w);}}
 float3 F=fres(lerp(.04,c.rgb,c.a),saturate(dot(n,v)));float3 result=ao*shelter*((1-c.a)*c.rgb*(float3(.047,.064,.082)+env(n)*.36)+lerp(float3(.026,.033,.037),min(1.7,skyAt(R,2+nr.w*7)),wallHorizon(p,R)*smoothstep(-.12,.40,R.y))*F*(.72-.35*nr.w));
 // Small curved forms still see the cool overhead hemisphere inside the yard.
 if(extra.w>0){float hemi=.4+.6*saturate(.5+.5*dot(n,normalize(float3(-.52,.78,-.35))));
   result+=hemi*(c.rgb*float3(.091,.123,.147)+F*float3(.073,.094,.113));}
 result+=brdf(c.rgb,c.a,nr.w,n,v,sun)*float3(3.3,1.97,1.13)*shadowAt(p,n);
 uint o=listAt(i.p.xy);for(uint k=0;k<min(tileList[o],(uint)TILE_CAP);k++){float3 l;float3 rad=incident(lights[tileList[o+1+k]],p,l);result+=brdf(c.rgb,c.a,nr.w,n,v,l)*rad;}
 float dist=length(p-eye.xyz);float fog=1-exp(-dist*(.0039+.0027*exp(-max(p.y,0)*.20)));
 float3 air=lerp(float3(.062,.083,.105),float3(.30,.196,.113),pow(saturate(dot(-v,sun)),8));
 return float4(lerp(result+c.rgb*extra.z,air,fog),1);}
float4 WindowGlass(Geo g):SV_Target{float3 n=normalize(g.n),v=normalize(eye.xyz-g.w);if(dot(n,v)<0)discard;
 float f=.04+.77*pow(1-saturate(dot(n,v)),5);float3 c=instances[g.id].color.rgb*.22+env(reflect(-v,n))*f;uint o=listAt(g.pos.xy);
 for(uint k=0;k<min(tileList[o],(uint)TILE_CAP);k++){float3 l;float3 rad=incident(lights[tileList[o+k+1]],g.w,l);c+=brdf(.16,0,.15,n,v,l)*rad;}
 return float4(c,.19+.5*f);}
struct Dust{float4 pos:SV_Position;float2 uv:TEXCOORD;float4 c:COLOR;float3 w:WORLD;};
Dust Billboard(uint id:SV_VertexID,uint inst:SV_InstanceID){float2 q=float2((id==1||id==4||id==5)?1:-1,(id==2||id==3||id==5)?1:-1);float4 p=sparks[inst*2];Dust o;o.w=p.xyz+ (right.xyz*q.x+up.xyz*q.y)*abs(p.w);o.pos=project(o.w);o.uv=q;o.c=sparks[inst*2+1];if(p.w<0)o.c.a=-o.c.a;return o;}
float4 Particle(Dust i):SV_Target{float f=saturate(1-dot(i.uv,i.uv));if(i.c.a<0){float density=noise(i.w*4+float3(0,-oldJ.z*.35,0))*.65+noise(i.w*9)*.35;return float4(i.c.rgb,f*f*smoothstep(.26,.66,density)*-i.c.a);}
 uint o=listAt(i.pos.xy);float3 rad=.12;for(uint k=0;k<min(tileList[o],(uint)TILE_CAP);k++){float3 l;rad+=incident(lights[tileList[o+k+1]],i.w,l)*.08;}return float4(i.c.rgb*(3+rad),f*f*i.c.a);}
struct CloudVertex {float4 pos:SV_Position;float2 uv:TEXCOORD;float3 w:WORLD;float4 tint:COLOR;nointerpolation float4 shape:PARAM;};
CloudVertex Plume(uint id:SV_VertexID,uint inst:SV_InstanceID){
 float2 q=float2((id==1||id==4||id==5)?1:-1,(id==2||id==3||id==5)?1:-1);
 float4 p=sparks[inst*3],s=sparks[inst*3+2];float a=s.x*6.28+s.y*.75;
 CloudVertex o;o.w=p.xyz+(right.xyz*q.x+up.xyz*q.y)*p.w;
 o.uv=float2(q.x*cos(a)-q.y*sin(a),q.x*sin(a)+q.y*cos(a));o.pos=project(o.w);
 o.tint=sparks[inst*3+1];o.shape=s;return o;
}
float4 Aerosol(CloudVertex i):SV_Target {
 float3 q=float3(i.uv*2.6,i.shape.x*51+i.shape.w*.82);
 float n=noise(q)*.56+noise(q*2.09+1.9)*.30+noise(q*4.16)*.14;
 float density=saturate((1-dot(i.uv,i.uv))*.96+(n-.56)*1.5);
 float soft=saturate((viewZ(depthTex.Load(int3(int2(i.pos.xy),0)))-dot(i.w-eye.xyz,front.xyz))*7);
 float alpha=density*density*i.tint.a*soft;
 float3 colour;
 if(i.shape.z>1.5){colour=i.tint.rgb*(2.2+5*n);alpha*=saturate((n+.35-length(i.uv)) * 2);}
 else if(i.shape.z>.5){float heat=saturate(n*1.5+(.5-length(i.uv))*.65-i.shape.y*.96);
   colour=lerp(float3(.22,.08,.032),float3(2.8,.51,.067),smoothstep(.03,.51,heat));
   colour=lerp(colour,float3(7.6,4.1,1.25),smoothstep(.54,.94,heat));}
 else {uint o=listAt(i.pos.xy);float3 light=.38;
   for(uint k=0;k<min(tileList[o],(uint)TILE_CAP);k++){float3 l;light+=incident(lights[tileList[o+k+1]],i.w,l)*.085;}
   colour=i.tint.rgb*light*(.55+.87*n);}
 return float4(colour,alpha);
}
float4 Temporal(Full i):SV_Target{int2 ix=int2(i.p.xy);float4 extra=motionTex.Load(int3(ix,0));float3 c=hdrTex.Load(int3(ix,0)).rgb;
 float z=viewZ(depthTex.Load(int3(ix,0)));float4 nr=normalTex.Load(int3(ix,0));
 if(post.y>0&&nr.w<.56&&z<80&&extra.w==0){float3 p=worldAt(i.uv,z),r=reflect(normalize(p-eye.xyz),normalize(nr.xyz)),q=p+nr.xyz*.045;int steps=flags.w>1?36:flags.w>0?25:12;
  float lastT=0;for(int k=1;k<=steps;k++){float t=.13*k+.049*k*k;float4 cp=project(q+r*t);float2 uv=uvOf(cp);if(cp.w<nearZ||any(uv<0)||any(uv>1))break;
   float diff=cp.w-viewZ(depthTex.SampleLevel(linearClamp,uv,0));if(diff>0&&diff<.30+t*.14){
    float a=lastT,b=t;[unroll]for(int j=0;j<4;j++){float mid=.5*(a+b);float4 hit=project(q+r*mid);float delta=hit.w-viewZ(depthTex.SampleLevel(linearClamp,uvOf(hit),0));if(delta>0)b=mid;else a=mid;}
    uv=uvOf(project(q+r*b));int2 tapIx=clamp(int2(uv*screen.xy),0,int2(screen.xy)-1);
    if(motionTex.Load(int3(tapIx,0)).w>.5||dot(r,normalTex.Load(int3(tapIx,0)).xyz)>-.075||length(uv-i.uv)<.003)break;
    float edge=saturate(min(min(uv.x,1-uv.x),min(uv.y,1-uv.y))*10);
  float metal=baseTex.Load(int3(ix,0)).a;float weight=tuning.w*edge*(1-nr.w)*(.022+.14*metal+.58*(1-smoothstep(.12,.27,nr.w)));float3 refl=hdrTex.SampleLevel(linearClamp,uv,0).rgb;
  float2 spread=(1+3*nr.w)/screen.xy;refl=(refl*2+hdrTex.SampleLevel(linearClamp,uv+spread,0).rgb+hdrTex.SampleLevel(linearClamp,uv-spread,0).rgb)*.25;
  c=lerp(c,min(refl,2.7),weight);break;}lastT=t;}}
 if(flags.z&&optics.w){float2 prev=i.uv-extra.xy;float4 hist=historyTex.SampleLevel(linearClamp,prev,0);
  float3 lo=c,hi=c;[unroll]for(int k=0;k<4;k++){float2 d=float2(k==0?1:k==1?-1:0,k==2?1:k==3?-1:0);float3 tap=hdrTex.SampleLevel(linearClamp,i.uv+d/screen.xy,0).rgb;lo=min(lo,tap);hi=max(hi,tap);}
  float3 wp=worldAt(i.uv,z);float predicted=dot(wp-oldEye.xyz,oldFront.xyz);float valid=all(prev>=0)&&all(prev<=1)&&abs(hist.a-predicted)<.15+.018*z;float blend=extra.w>.5?.29:tuning.z;c=lerp(c,clamp(hist.rgb,lo-.025,hi+.025),valid*blend*exp(-length(extra.xy)*9));}
 return float4(c,z);}
float4 Bloom(Full i):SV_Target{float3 sum=0;float weights=0;[unroll]for(int x=-2;x<=2;x++)[unroll]for(int y=-2;y<=2;y++){float w=1/(1.+x*x+y*y);float3 c=historyTex.SampleLevel(linearClamp,i.uv+float2(x,y)*4/screen.xy,0).rgb;sum+=max(0,c-.94)*w;weights+=w;}return float4(sum/weights,1);}
groupshared float lum[256];
[numthreads(16,16,1)]void Meter(uint3 t:SV_GroupThreadID,uint lane:SV_GroupIndex){float3 c=historyTex.SampleLevel(linearClamp,(t.xy+.5)/16,0).rgb;lum[lane]=log(max(.015,dot(c,float3(.2126,.7152,.0722))));GroupMemoryBarrierWithGroupSync();
 for(int n=128;n;n/=2){if(lane<(uint)n)lum[lane]+=lum[lane+n];GroupMemoryBarrierWithGroupSync();}if(!lane){float target=clamp(.135/exp(lum[0]/256),.25,1.45);outMeter[0]=!tuning.x?1:flags.z?lerp(outMeter[0],target,1-exp(-oldJ.w*tuning.y)):target;}}
float4 Finish(Full i):SV_Target{float4 data=historyTex.SampleLevel(linearClamp,i.uv,0);float3 c=data.rgb;
 if(optics.x>0||optics.z){float2 vel=clamp(motionTex.SampleLevel(linearClamp,i.uv,0).xy*optics.x,-.035,.035);
 float coc=optics.z*saturate(abs(data.a-optics.y)/max(1,data.a)*.65);float w=1;for(int k=1;k<=8;k++){float a=k*2.39996;float2 d=vel*(k/8.-.5)+float2(cos(a),sin(a))*coc*3/screen.xy;
 float4 tap=historyTex.SampleLevel(linearClamp,i.uv+d,0);float accept=abs(tap.a-data.a)<max(.25,data.a*.07);c+=tap.rgb*accept;w+=accept;}c/=w;}
 if(post.z>0)c+=bloomTex.SampleLevel(linearClamp,i.uv,0).rgb*post.z;
 c*=meter[0]*post.w*(1-.31*dot(i.uv-.5,i.uv-.5));float luminance=dot(c,float3(.2126,.7152,.0722));c=lerp(c,luminance,smoothstep(2,10,luminance)*.70);
 c=saturate(c*(2.51*c+.03)/(c*(2.43*c+.59)+.14));return float4(pow(c,1/2.2),1);}
struct Glyph{float2 p:POSITION;float2 uv:TEXCOORD;float4 c:COLOR;};
struct GlyphOut{float4 p:SV_Position;float2 uv:TEXCOORD;float4 c:COLOR;};
GlyphOut Interface(Glyph g){GlyphOut o;o.p=float4(g.p,0,1);o.uv=g.uv;o.c=g.c;return o;}
float4 Ink(GlyphOut i):SV_Target{return float4(i.c.rgb,i.c.a*fontTex.Sample(linearClamp,i.uv).r);}
