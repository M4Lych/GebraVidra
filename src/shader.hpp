// HD space shader shared by the mod and the preview. Author: M4Lych
#pragma once
namespace gv {
inline constexpr const char* kSpaceVs = R"(#version 300 es
void main(){ vec2 p = vec2((gl_VertexID<<1)&2, gl_VertexID&2); gl_Position = vec4(p*2.0-1.0,0.0,1.0); })";

inline constexpr const char* kSpaceFs = R"(#version 300 es
precision highp float;
uniform vec2 u_res; uniform float u_time, u_fade; uniform int u_tab, u_cube, u_n;
uniform vec4 u_org;            // screen origin of world (0,0), pixels per unit, orbit count
uniform vec4 u_body[32];       // screen x, y, radius, kind + seed
out vec4 o;
float h(vec3 p){ p = fract(p*0.3183+0.1); p *= 17.0; return fract(p.x*p.y*p.z*(p.x+p.y+p.z)); }
float noise(vec3 x){ vec3 i=floor(x), f=fract(x); f=f*f*(3.0-2.0*f);
  return mix(mix(mix(h(i),h(i+vec3(1,0,0)),f.x), mix(h(i+vec3(0,1,0)),h(i+vec3(1,1,0)),f.x),f.y),
             mix(mix(h(i+vec3(0,0,1)),h(i+vec3(1,0,1)),f.x), mix(h(i+vec3(0,1,1)),h(i+vec3(1,1,1)),f.x),f.y),f.z); }
float fbm(vec3 p){ float a=0.5, s=0.0; for(int i=0;i<5;i++){ s+=a*noise(p); p=p*2.03+1.7; a*=0.5; } return s; }
vec3 spin(vec3 p, float a){ float c=cos(a), s=sin(a); p.xz=mat2(c,-s,s,c)*p.xz;
  c=cos(0.45); s=sin(0.45); p.yz=mat2(c,-s,s,c)*p.yz; return p; }
// Surface point of a unit sphere or a rotating cube. Returns coverage.
float solid(vec2 d, float ang, out vec3 n, out vec3 tex){
  if(u_cube==0){ float r2=dot(d,d); float aa=fwidth(length(d));
    n=vec3(d.x,-d.y,sqrt(max(0.0,1.0-r2))); tex=spin(n,ang); return 1.0-smoothstep(1.0-aa,1.0+aa,sqrt(r2)); }
  vec3 ro=spin(vec3(d.x,-d.y,4.0),ang), rd=spin(vec3(0,0,-1),ang);
  vec3 m=1.0/rd, k=abs(m)*0.68, t1=-m*ro-k, t2=-m*ro+k;
  float tn=max(max(t1.x,t1.y),t1.z), tf=min(min(t2.x,t2.y),t2.z);
  if(tn>tf){ n=vec3(0,0,1); tex=n; return 0.0; }
  vec3 on=-sign(rd)*step(t1.yzx,t1.xyz)*step(t1.zxy,t1.xyz);
  vec3 ax=spin(vec3(1,0,0),ang), ay=spin(vec3(0,1,0),ang), az=spin(vec3(0,0,1),ang);
  n=vec3(dot(on,ax),dot(on,ay),dot(on,az));
  tex=(floor((ro+rd*tn)*9.0-on*0.1)+0.5)/9.0; return 1.0;
}
void planet(inout vec3 col, vec2 d, float seed){
  float len=length(d); if(len>1.6) return;
  vec3 n,t; float cov=solid(d, u_time*0.18+seed*6.28, n, t);
  vec2 toSun=normalize(u_org.xy-(gl_FragCoord.xy*vec2(1,-1)+vec2(0,u_res.y))+vec2(0.001));
  vec3 L=normalize(vec3(toSun.x,-toSun.y,0.55));
  int type=int(seed*97.0)%4; float f=fbm(t*2.2+seed*31.0); vec3 c, air;
  if(type==0){ c=mix(vec3(0.02,0.13,0.36),vec3(0.03,0.3,0.55),f); c=mix(c,mix(vec3(0.1,0.33,0.1),vec3(0.5,0.4,0.22),fbm(t*6.0)),smoothstep(0.5,0.54,f));
    c=mix(c,vec3(0.92),smoothstep(0.52,0.75,fbm(t*3.5+u_time*0.03))); air=vec3(0.3,0.6,1.0); }
  else if(type==1){ c=mix(vec3(0.35,0.1,0.04),vec3(0.85,0.46,0.22),smoothstep(0.3,0.7,f)); c*=0.75+0.5*fbm(t*9.0); air=vec3(1.0,0.5,0.3); }
  else if(type==2){ float b=fbm(vec3(t.y*6.0+f*1.3,seed,0.0)); c=mix(vec3(0.45,0.27,0.16),vec3(0.96,0.84,0.62),smoothstep(0.3,0.68,b)); air=vec3(1.0,0.85,0.6); }
  else { c=mix(vec3(0.25,0.55,0.7),vec3(0.9,0.97,1.0),smoothstep(0.35,0.7,f)); air=vec3(0.5,0.95,1.0); }
  float dif=max(dot(n,L),0.0);
  vec3 lit=c*(0.16+1.15*dif)+air*pow(1.0-max(n.z,0.0),3.0)*(0.15+dif)*(u_cube==0?1.0:0.25);
  col+=air*exp(-max(len-1.0,0.0)*9.0)*0.35*(1.0-cov)*(0.4+0.6*max(dot(normalize(d+0.001),toSun),0.0));
  col=mix(col,lit,cov);
}
void sun(inout vec3 col, vec2 d){
  float len=length(d); if(len>4.0) return;
  vec3 n,t; float cov=solid(d,u_time*0.07,n,t);
  float f=fbm(t*4.0+vec3(0,u_time*0.12,0)), g=fbm(t*11.0-u_time*0.2);
  vec3 c=mix(vec3(0.95,0.3,0.02),vec3(1.0,0.88,0.4),smoothstep(0.3,0.75,f*0.65+g*0.35))*(0.7+0.5*n.z);
  float ray=fbm(vec3(normalize(d+0.001)*5.0, u_time*0.15));
  col+=vec3(1.0,0.48,0.12)*exp(-max(len-1.0,0.0)*(2.2+2.0*ray))*0.75*(1.0-cov);
  col=mix(col,c,cov);
}
void meteor(inout vec3 col, vec2 d, float seed){
  if(length(d)>2.0) return;
  float ang=atan(d.y,d.x)+u_time*0.4;
  float rr=length(d)*(0.75+0.6*fbm(vec3(cos(ang)*2.0,sin(ang)*2.0,seed*40.0)));
  float cov=1.0-smoothstep(0.92,1.0,rr);
  vec3 n=normalize(vec3(d.x,-d.y,sqrt(max(0.05,1.0-rr*rr))));
  vec2 to=normalize(u_org.xy-(gl_FragCoord.xy*vec2(1,-1)+vec2(0,u_res.y))+vec2(0.001));
  float dif=max(dot(n,normalize(vec3(to.x,-to.y,0.35))),0.0);
  vec3 c=vec3(0.2,0.17,0.16)*(0.4+1.3*fbm(vec3(d*5.0,seed*9.0)))*(0.2+2.4*dif*vec3(1.4,0.9,0.55));
  col+=vec3(1.0,0.45,0.15)*exp(-length(d)*3.0)*0.25; col=mix(col,c,cov);
}
void blackhole(inout vec3 col, vec2 d){
  float len = u_cube==1 ? max(abs(d.x),abs(d.y))*1.06 : length(d); if(length(d)>6.0) return;
  vec2 q=vec2(d.x,d.y/0.2); float rd=length(q), a=atan(q.y,q.x);
  float sw=a+u_time*0.9/max(rd,1.0)*2.0;
  float tex=fbm(vec3(cos(sw)*2.0,sin(sw)*2.0,rd*4.0));
  float disk=smoothstep(1.2,1.5,rd)*(1.0-smoothstep(2.2,4.6,rd))*(0.35+1.5*tex*tex*1.8);
  vec3 hot=mix(vec3(1.0,0.28,0.04),vec3(1.0,0.92,0.75),smoothstep(3.2,1.3,rd))*(1.25-clamp(d.x*0.3,-0.45,0.45));
  float halo=exp(-abs(length(d)-1.28)*6.0)*(d.y<0.0?1.0:0.5)*(0.5+fbm(vec3(normalize(d+0.001)*6.0,u_time*0.3)));
  col+=vec3(1.0,0.5,0.18)*exp(-length(d)*0.9)*0.22+hot*disk*(1.0-smoothstep(-0.06,0.06,d.y));
  col+=vec3(1.0,0.6,0.25)*halo;
  col*=smoothstep(0.98,1.04,len);
  col+=vec3(1.0,0.9,0.7)*exp(-abs(len-1.05)*38.0);
  col+=hot*disk*smoothstep(-0.06,0.06,d.y);
}
void main(){
  vec2 p=vec2(gl_FragCoord.x,u_res.y-gl_FragCoord.y);
  vec2 w=(p-u_org.xy)/u_org.z;
  vec3 col=vec3(0.004,0.006,0.014);
  vec2 sp=p;
  if(u_tab==2){ vec2 v=p-u_org.xy; float R=18.0*u_org.z; sp-=v*R*R*1.6/max(dot(v,v),R*R); }  // lensing
  for(int l=0;l<2;l++){ vec2 g=(sp-u_org.xy*(0.04+0.05*float(l)))/(l==0?9.0:23.0);
    vec2 id=floor(g); float r=h(vec3(id,float(l)));
    if(r>0.88){ vec2 c=vec2(h(vec3(id,5.0)),h(vec3(id,9.0)))*0.6+0.2;
      col+=vec3(0.75,0.83,1.0)*smoothstep(0.14+0.08*float(l),0.0,length(fract(g)-c))*(0.5+0.5*sin(u_time*1.5+r*90.0))*(r-0.86)*8.0; } }
  float neb=fbm(vec3(sp/u_res.y*2.2,3.0));
  col+=mix(vec3(0.01,0.03,0.09),vec3(0.06,0.015,0.08),fbm(vec3(sp/u_res.y*1.3,7.0)))*smoothstep(0.35,0.8,neb);
  if(u_tab==0){
    float er=length(vec2(w.x,w.y/0.4));
    for(int i=0;i<int(u_org.w);i++){ float d=abs(er-(22.0+float(i)*10.0));
      col+=vec3(0.25,0.4,0.6)*(1.0-smoothstep(0.0,fwidth(er)*1.3,d))*0.45; }
  }
  if(u_tab==1){
    vec2 g=vec2(w.x,w.y/0.5)/75.0; float r=length(g), a=atan(g.y,g.x);
    float arm=pow(0.5+0.5*cos(4.0*(a-r*5.0-u_time*0.03)),2.5);
    vec3 q=vec3(cos(a-r*3.0)*r,sin(a-r*3.0)*r,0.0);
    float dust=fbm(q*9.0), fall=exp(-r*r*2.2);
    col+=mix(vec3(0.16,0.3,0.85),vec3(0.75,0.3,0.8),dust)*arm*fall*(0.3+1.4*dust*dust);
    col+=vec3(1.0,0.82,0.62)*(exp(-r*9.0)*1.1+exp(-r*3.2)*0.2);
    col+=vec3(0.9,0.93,1.0)*step(0.985,h(vec3(floor(w*1.4),2.0)))*smoothstep(0.3,0.05,length(fract(w*1.4)-0.5))*2.0*arm*fall*1.5;
  }
  for(int i=0;i<u_n;i++){
    vec4 b=u_body[i]; vec2 d=(p-b.xy)/b.z; int k=int(floor(b.w)); float seed=fract(b.w);
    if(k==0) sun(col,d); else if(k==1) planet(col,d,seed); else if(k==2) meteor(col,d,seed);
    else if(k==4) blackhole(col,d);
    else { float len=length(d); if(len<6.0){ vec3 c=mix(vec3(0.5,0.8,1.0),vec3(1.0,0.8,0.5),seed);
      col+=c*(exp(-len*1.6)*0.7+exp(-abs(d.y)*9.0-abs(d.x)*0.7)*0.5+exp(-abs(d.x)*9.0-abs(d.y)*0.7)*0.5);
      float core=u_cube==1?max(abs(d.x),abs(d.y)):len; col=mix(col,vec3(1.0),1.0-smoothstep(0.55,0.7,core)); } }
  }
  col=col/(1.0+col*0.12)*1.08;
  vec2 v=p/u_res-0.5; col*=1.0-dot(v,v)*0.55;
  o=vec4(col*u_fade,1.0);
})";
}  // namespace gv
