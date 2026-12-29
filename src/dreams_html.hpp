#pragma once
// Dreams Menu 0.16 page, run inside a WebView by dreams.cpp.
static const char kDreamsHtml[] = R"DMENU(<!doctype html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1,user-scalable=no"><title>GebraVidra</title>
<meta name="claude:search" content="A space-style Minecraft Bedrock menu: worlds are planets around a sun, servers are constellations and Realms is a station. Drag to rotate, tap to fly there.">
<style>
*{box-sizing:border-box;margin:0;padding:0;user-select:none;-webkit-tap-highlight-color:transparent}html,body{height:100%;overflow:hidden;background:transparent;font:300 11px/1.45 Roboto,system-ui,sans-serif;color:#e8eef7}
canvas{position:fixed;inset:0;width:100%;height:100%;touch-action:none}.closed>*:not(#hit){display:none}#hit{display:none;position:fixed;inset:0}.closed #hit{display:block}
button,input{font:inherit;color:inherit;background:#ffffff0d;border:1px solid #ffffff2e;border-radius:3px;padding:6px 12px;letter-spacing:.08em}button.go{background:#e8eef7;color:#05070c;font-weight:500}input{width:100%;margin-top:6px;letter-spacing:0}
header{position:fixed;left:0;right:0;top:0;display:flex;align-items:center;gap:18px;padding:9px 16px;background:linear-gradient(#000c,#0000)}header b{font-weight:500;letter-spacing:.34em;margin-right:auto;text-transform:uppercase}
nav button{background:none;border:0;border-bottom:1px solid #0000;border-radius:0;text-transform:uppercase;opacity:.6}nav button.on{opacity:1;border-bottom-color:#4aa3ff}
#list{position:fixed;left:10px;top:46px;bottom:46px;width:152px;overflow-y:auto}#list div{padding:5px 8px;border-left:1px solid #ffffff26;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}#list div.on{border-left-color:#4aa3ff;background:#4aa3ff1f}#list h4{font-weight:500;opacity:.5;letter-spacing:.18em;padding:6px 8px;text-transform:uppercase}
#foot{position:fixed;left:10px;bottom:10px;display:flex;gap:6px}
#card{position:fixed;right:12px;top:46px;width:196px;padding:12px;background:#0a0f18d9;border:1px solid #ffffff1f;display:none}#card h2{font-weight:300;font-size:17px}#card p{opacity:.65;margin:3px 0}#card button{width:100%;margin-top:7px}
.tag{position:fixed;font-size:10px;letter-spacing:.1em;white-space:nowrap;padding:8px 6px 8px 16px;transform:translateY(-50%);text-shadow:0 1px 3px #000}.tag:before{content:"";position:absolute;left:3px;top:50%;width:7px;height:7px;margin-top:-4px;border:1px solid #ffffff8c;border-radius:50%}
#msg{position:fixed;left:0;right:0;bottom:14%;text-align:center;letter-spacing:.45em;text-transform:uppercase;pointer-events:none}#flash{position:fixed;inset:0;background:#fff;opacity:0;pointer-events:none;transition:opacity .45s}
.busy header,.busy #list,.busy #foot,.busy #card,.busy .tag{display:none!important}
#q{position:fixed;left:10px;top:40px;width:152px;margin:0;padding:4px 8px}#list{top:70px}
#card,#list,header,#foot{animation:in .45s cubic-bezier(.2,.8,.2,1)}@keyframes in{from{opacity:0;transform:translateY(8px)}}
#list div,button,.tag{transition:background .2s,opacity .25s}button:active{transform:scale(.96)}.busy #q{display:none}
#card img{width:100%;aspect-ratio:16/9;object-fit:cover;border-radius:3px;margin:8px 0 2px;display:block}#card{max-height:calc(100% - 56px);overflow-y:auto}
#ret{position:fixed;border:1px solid #9fd0ff99;border-radius:50%;pointer-events:none;display:none;animation:turn 9s linear infinite}#ret:before,#ret:after{content:"";position:absolute;left:50%;top:-7px;width:1px;height:12px;background:#9fd0ff}#ret:after{top:auto;bottom:-7px}@keyframes turn{to{transform:rotate(360deg)}}
canvas{animation:fade .25s ease-out}@keyframes fade{from{opacity:.3}}
.seg{display:flex;gap:3px}#card .seg button{margin:0;padding:4px 0;flex:1;letter-spacing:0;font-size:10px}pre{font:9px/1.35 monospace;white-space:pre-wrap;word-break:break-all;max-height:190px;overflow:auto;opacity:.85}
#card{top:40px;padding:10px;max-height:calc(100% - 46px)}#card h2{font-size:14px}#card p{margin:1px 0}#card input{padding:3px 8px;margin-top:4px}#card button{margin-top:4px;padding:4px 0}
.chips{display:flex;flex-wrap:wrap;gap:3px}#card .chips button{width:auto;padding:3px 6px;margin:0;font-size:9px;letter-spacing:0}
body{letter-spacing:.02em;font-weight:300}
header{background:linear-gradient(#000e,#0000);border-bottom:1px solid #ffffff14;padding:8px 14px}header b{font-size:13px;letter-spacing:.28em;border-left:3px solid #fc3d21;padding-left:9px;line-height:1.15}
nav button{font-size:10px;letter-spacing:.2em;padding:7px 10px;border-bottom-width:2px}nav button.on{border-bottom-color:#fc3d21}
button,input{border-radius:0;border-color:#ffffff33;background:#05080fb3}button{text-transform:uppercase;font-size:9.5px;letter-spacing:.14em}button.go{background:#0b3d91;border-color:#4a7fd6;color:#fff}
#list{background:linear-gradient(90deg,#000a,#0000)}#list div{font-size:10.5px}#list div.on{border-left:2px solid #fc3d21;background:#ffffff12}#list h4{font-size:8.5px;color:#8fb4ff;opacity:1}
#card{background:#04070ee6;border:0;border-top:2px solid #fc3d21;border-left:1px solid #ffffff1f}#card:before{content:attr(data-tag);font-size:8px;letter-spacing:.34em;color:#8fb4ff}#card h2{font-weight:200;text-transform:uppercase;letter-spacing:.08em}
dl{display:grid;grid-template-columns:auto 1fr;gap:2px 10px;margin:6px 0;border-block:1px solid #ffffff1f;padding:5px 0}dt{font-size:8px;letter-spacing:.2em;text-transform:uppercase;opacity:.55;align-self:center}dd{text-align:right;font-variant-numeric:tabular-nums}
.tag{text-transform:uppercase;font-size:9px;letter-spacing:.2em}.tag:before{border-radius:0;transform:rotate(45deg);width:5px;height:5px;margin-top:-3px}
#hud{position:fixed;right:14px;bottom:10px;text-align:right;font:8px/1.6 monospace;letter-spacing:.18em;color:#8fb4ffaa;pointer-events:none}.busy #hud{display:none}
#camera{position:fixed;right:12px;bottom:42px;display:flex;flex-direction:column;gap:4px;z-index:8}
#camera button{width:34px;height:32px;padding:0;background:#05080fdc;border:1px solid #ffffff3b;color:#e8eef7;font-size:15px;letter-spacing:0;touch-action:manipulation}
#camera button:active{background:#17345d}
#hint{position:fixed;left:50%;bottom:12px;transform:translateX(-50%);font:7px/1.2 monospace;letter-spacing:.12em;color:#8fb4ff88;white-space:nowrap;pointer-events:none}
@media(max-width:560px){#hint{bottom:32px;left:50%;font-size:6px}#camera{right:7px;bottom:54px}#camera button{width:31px;height:30px}}

#card,#list,header,#foot,canvas{animation:none!important}
</style></head><body><canvas id="c"></canvas><div id="tags"></div><header><b id="title">GebraVidra</b><nav id="tabs"><button class="on">Worlds</button><button>Servers</button><button>Realms</button></nav><button id="back">Close</button></header>
<input id="q" placeholder="Search"><div id="list"></div><div id="card"></div><div id="foot"><button id="new">+ New World</button><button id="open" style="display:none"></button><button id="shape"></button><button id="fx"></button></div><div id="camera"><button id="zoomIn" aria-label="Zoom in">+</button><button id="viewReset" aria-label="Reset view">◎</button><button id="zoomOut" aria-label="Zoom out">−</button></div><div id="ret"></div><div id="hud"></div><div id="hint">DRAG TO ROTATE · PINCH TO ZOOM · TWO FINGERS TO MOVE</div><div id="msg"></div><div id="flash"></div><div id="hit"></div>
<script>
let DATA={w:[],s:"",loaded:false},msgNo=0,menuActive=false,renderFailed=false,frameActive=false;
const demo=false;
const $=s=>document.querySelector(s),cv=$('#c');
const gl=cv.getContext('webgl',{alpha:false,antialias:false,powerPreference:'low-power'});
const send=s=>{document.title=s+'#'+(++msgNo)};
function showFallback(error){
 if(renderFailed)return;renderFailed=true;menuActive=false;cv.style.display='none';document.body.className='';
 const reason=String(error&&error.message||error||'WebGL unavailable').replace(/[^a-zA-Z0-9 _.:()-]/g,' ').slice(0,110);
 $('#msg').textContent='3D VIEW UNAVAILABLE';$('#msg').style.cssText='position:fixed;left:12px;right:12px;top:48%;bottom:auto;text-align:center;letter-spacing:.12em;font-size:12px;color:#e8eef7';
 $('#list').textContent='The 3D renderer could not start in this WebView.';
 window.setW=d=>{DATA=d||{w:[],s:''};DATA.loaded=true};
 window.openMenu=()=>{document.body.className='';$('#msg').textContent='3D VIEW UNAVAILABLE';};
 send('error:'+reason);setTimeout(()=>send('ready'),100);
}
cv.addEventListener('webglcontextlost',event=>{event.preventDefault();showFallback('WebGL context lost')},false);
function init3D(){
 if(!gl){showFallback('WebGL context unavailable');return;}
 try{
// each uniform is declared in one shader only: phone GPUs refuse shared uniforms with different precision
const VS=`attribute vec3 p,n;attribute vec2 u;uniform mat4 M,VP;uniform float PS;varying vec3 N,W;varying vec2 U;void main(){vec4 w=M*vec4(p,1.);W=w.xyz;N=mat3(M)*n;U=u;gl_Position=VP*w;gl_PointSize=PS;}`;
const FS=`precision mediump float;uniform sampler2D S;uniform int K;uniform vec4 C;uniform vec3 L,E;uniform float T;varying vec3 N,W;varying vec2 U;void main(){vec4 c=C;
if(K==0||K==1){c=texture2D(S,U)*C;if(c.a<.4)discard;vec3 n=normalize(N);
if(K==1){c.rgb*=1.05+.22*sin(T*2.+W.x*2.3+W.y*1.7)*sin(T*1.3+W.z*2.1);}else if(c.a>.9){float d=max(dot(n,normalize(L-W)),0.);c.rgb*=vec3(.16,.18,.28)+vec3(1.3,1.15,.92)*d;}c.a=1.;}
if(K==9){float q=U.y,f=sin(U.x*31.416+q*17.-T*1.6)*sin(U.x*12.566-q*29.+T);vec3 hot=mix(vec3(1.,.96,.85),vec3(1.,.45,.08),smoothstep(0.,.55,q));hot=mix(hot,vec3(.55,.12,.02),smoothstep(.55,1.,q));c=vec4(hot*(.95+.2*f),smoothstep(0.,.05,q)*pow(1.-q,1.6)*(.65+.15*f));}
if(K==10){vec2 p=(U-.5)*2.1;float d=length(p),up=.55+.45*smoothstep(-.3,.9,p.y/max(d,.001)),ring=exp(-pow((d-.56)*26.,2.)),halo=exp(-pow((d-.72)*8.,2.))*up;c=vec4(1.,.72,.38,clamp(ring+halo*.8,0.,1.)*step(.48,d));}
if(K==7){vec2 q=U-.5;float d=length(q)*2.,a=atan(q.y,q.x),ray=.5+.5*sin(a*11.+T*1.1)*sin(a*7.-T*.7+d*5.);c.a*=pow(max(0.,1.-d),1.7)*(.35+.65*ray);}
if(K==8){vec3 n=normalize(N);float f=1.-abs(dot(n,normalize(E-W))),d=max(dot(n,normalize(L-W)),0.);c.a*=pow(f,2.5)*(.12+d);}
if(K==6){c=texture2D(S,U)*C;}
if(K==3){float f=1.-abs(dot(normalize(N),normalize(E-W)));c.a*=pow(f,3.)*.9;}
if(K==4){float d=length(U-.5)*2.;c.a*=pow(max(0.,1.-d),2.2);}gl_FragColor=c;}`;
const pr=gl.createProgram();
if(!pr)throw new Error('WebGL program allocation failed');
[[35633,VS],[35632,FS]].forEach(([t,x])=>{const h=gl.createShader(t);if(!h)throw new Error('WebGL shader allocation failed');gl.shaderSource(h,x);gl.compileShader(h);if(!gl.getShaderParameter(h,gl.COMPILE_STATUS))throw new Error(gl.getShaderInfoLog(h)||'Shader compilation failed');gl.attachShader(pr,h)});
gl.linkProgram(pr);if(!gl.getProgramParameter(pr,gl.LINK_STATUS))throw new Error(gl.getProgramInfoLog(pr)||'Shader program link failed');gl.useProgram(pr);
const U={};'M VP PS S K C L E T'.split(' ').forEach(k=>U[k]=gl.getUniformLocation(pr,k));const AT=['p','n','u'].map(k=>gl.getAttribLocation(pr,k));AT.forEach(a=>gl.enableVertexAttribArray(a));gl.enable(gl.DEPTH_TEST);
const mesh=(a,mode=4)=>{const b=gl.createBuffer();gl.bindBuffer(34962,b);gl.bufferData(34962,new Float32Array(a),35044);return{b,n:a.length/8,mode}};
function draw(m,M,{k=2,c=[1,1,1,1],t,ps=1}={}){gl.bindBuffer(34962,m.b);[3,3,2].forEach((z,i)=>gl.vertexAttribPointer(AT[i],z,5126,false,32,[0,12,24][i]));if(t)gl.bindTexture(3553,t);gl.uniformMatrix4fv(U.M,false,M);gl.uniform1i(U.K,k);gl.uniform4fv(U.C,c);gl.uniform1f(U.PS,ps);gl.drawArrays(m.mode,0,m.n)}
// matrices (column major)
const mul=(a,b)=>{const o=new Float32Array(16);for(let c=0;c<4;c++)for(let r=0;r<4;r++)for(let k=0;k<4;k++)o[c*4+r]+=a[k*4+r]*b[c*4+k];return o};
const I=()=>new Float32Array([1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1]);
const T=(x,y,z,s=1)=>new Float32Array([s,0,0,0,0,s,0,0,0,0,s,0,x,y,z,1]);
const R=(ax,t)=>{const m=I(),c=Math.cos(t),s=Math.sin(t),[i,j]=[[1,2],[2,0],[0,1]][ax];m[i*5]=c;m[j*5]=c;m[i*4+j]=s;m[j*4+i]=-s;return m};
const chain=(...m)=>m.reduce(mul);
const sub=(a,b)=>a.map((v,i)=>v-b[i]),norm=a=>{const l=Math.hypot(...a)||1;return a.map(v=>v/l)},cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]],dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
function look(eye,at){const z=norm(sub(eye,at)),x=norm(cross([0,1,0],z)),y=cross(z,x);return{v:new Float32Array([x[0],y[0],z[0],0,x[1],y[1],z[1],0,x[2],y[2],z[2],0,-dot(x,eye),-dot(y,eye),-dot(z,eye),1]),x,y,z}}
const persp=(f,a)=>{const t=1/Math.tan(f/2),n=1,F=12000;return new Float32Array([t/a,0,0,0,0,t,0,0,0,0,(F+n)/(n-F),-1,0,0,2*F*n/(n-F),0])};
const rng=s=>()=>(s=(s*16807)%2147483647)/2147483647;
const PTS=(()=>{const r=rng(8107);return Array.from({length:90},()=>{let d=[r()-.5,r()-.5,r()-.5],l=Math.hypot(...d)||1;d=d.map(v=>v/l);return{x:r()-.5,y:r()-.5,r:r(),d}})})();
const sphere=mesh((o=>{const A=48,B=28,v=(i,j)=>{const a=i/A*6.2832,b=j/B*3.14159,x=Math.sin(b)*Math.cos(a),y=Math.cos(b),z=-Math.sin(b)*Math.sin(a);o.push(x,y,z,x,y,z,i/A,j/B)};for(let i=0;i<A;i++)for(let j=0;j<B;j++){v(i,j);v(i,j+1);v(i+1,j+1);v(i,j);v(i+1,j+1);v(i+1,j)}return o})([]));
const quadM=mesh([[-1,-1],[1,-1],[1,1],[-1,-1],[1,1],[-1,1]].flatMap(([x,y])=>[x,y,0,0,0,1,(x+1)/2,(y+1)/2]));
// procedural planet maps from 3D value noise, so there is no seam
function noise(seed){const r=rng(seed*131+7),T=Array.from({length:512},r),h=(x,y,z)=>T[(x*73+y*179+z*283)&511];
const n=(x,y,z)=>{const i=Math.floor(x),j=Math.floor(y),k=Math.floor(z),f=t=>t*t*(3-2*t),a=f(x-i),b=f(y-j),c=f(z-k),l=(p,q,t)=>p+(q-p)*t;return l(l(l(h(i,j,k),h(i+1,j,k),a),l(h(i,j+1,k),h(i+1,j+1,k),a),b),l(l(h(i,j,k+1),h(i+1,j,k+1),a),l(h(i,j+1,k+1),h(i+1,j+1,k+1),a),b),c)};
return(x,y,z)=>n(x,y,z)*.55+n(x*2.1,y*2.1,z*2.1)*.27+n(x*4.3,y*4.3,z*4.3)*.13+n(x*9,y*9,z*9)*.05}
const TEX={},makeTex=(src,near)=>{const t=gl.createTexture();gl.bindTexture(3553,t);gl.texImage2D(3553,0,6408,6408,5121,src);[10240,10241].forEach(k=>gl.texParameteri(3553,k,near?9728:9729));gl.texParameteri(3553,10242,near?33071:10497);gl.texParameteri(3553,10243,33071);return t};
const FACES=[[[0,0,1],[[-1,-1,1],[1,-1,1],[1,1,1],[-1,1,1]]],[[0,0,-1],[[1,-1,-1],[-1,-1,-1],[-1,1,-1],[1,1,-1]]],[[1,0,0],[[1,-1,1],[1,-1,-1],[1,1,-1],[1,1,1]]],[[-1,0,0],[[-1,-1,-1],[-1,-1,1],[-1,1,1],[-1,1,-1]]],[[0,1,0],[[-1,1,1],[1,1,1],[1,1,-1],[-1,1,-1]]],[[0,-1,0],[[-1,-1,-1],[1,-1,-1],[1,-1,1],[-1,-1,1]]]];
// grass dirt stone sand water snow ice netherrack lava endstone obsidian leaves glowstone prismarine terracotta cloud
const ATLAS=(()=>{const c=document.createElement('canvas');c.width=c.height=64;const g=c.getContext('2d'),r=rng(321);
['5d9c3a','86603e','7f7f82','dbcf8e','2f62c9','f2f6fb','9cc4f5','722f31','f0781e','dcdc9c','191027','36702a','f5cd6a','5fa592','a65732','ffffff'].forEach((hex,t)=>{const rgb=[0,2,4].map(i=>parseInt(hex.substr(i,2),16));
for(let y=0;y<16;y++)for(let x=0;x<16;x++){let v=.82+r()*.34;if((t==4||t==8)&&(y+(x>>2))%5==0)v+=.25;if((t==2||t==7)&&r()<.06)v*=.55;if(t==15)v=.94+r()*.06;
g.fillStyle=`rgba(${rgb.map(q=>Math.min(255,q*v)|0)},${t==8||t==12?.8:1})`;g.fillRect((t%4)*16+x,(t>>2)*16+y,1,1)}});return makeTex(c,true)})();
function cubeInto(o,x,y,z,h,tile,faces=FACES){const u=(tile%4)*.25,v=(tile>>2)*.25,uv=[[u+.004,v+.246],[u+.246,v+.246],[u+.246,v+.004],[u+.004,v+.004]];
for(const[n,q]of faces)for(const k of[0,1,2,0,2,3])o.push(x+q[k][0]*h,y+q[k][1]*h,z+q[k][2]*h,...n,...uv[k])}
// blocks per type: low ground, high ground, shore, peaks
const BIOME=[[4,0,3,11],[3,14,1,2],[14,1,3,2],[5,6,4,2],[2,10,2,5],[13,4,6,0],[8,12,8,12],[7,10,8,7],[9,10,9,9]],ATM=[[.35,.65,1],[1,.75,.4],[1,.5,.3],[.65,.85,1],[.65,.65,.75],[.3,1,.85],[1,.6,.2],[1,.3,.15],[.7,.45,1],[1,.75,.5],[1,.9,.65],[.55,.8,1]],TYPES=[0,1,2,3,4,5,7,8];
let CUBIC=0,FX=1;const CFG={planetShape:'sphere',effects:1,showLabels:true,orbitSpacing:1,sunSize:1,motionSpeed:1,replaceVanillaScreens:true};
function applyCfg(o){Object.assign(CFG,o);const n=(v,a,b,d)=>isFinite(+v)?Math.min(b,Math.max(a,+v)):d;CFG.effects=n(CFG.effects,0,2,1)|0;CFG.orbitSpacing=n(CFG.orbitSpacing,.6,3,1);CFG.sunSize=n(CFG.sunSize,.5,2,1);CFG.motionSpeed=n(CFG.motionSpeed,0,4,1);CUBIC=CFG.planetShape=='cube'?1:0;FX=CFG.effects}
function cubePlanet(seed,type,cloud,flat){const o=[],G=8,H=.8,nz=noise(seed*13+type+(cloud?500:0)),r=rng(seed*31+7);
for(const[n,q]of FACES){const a=q[0],u=[0,1,2].map(i=>(q[1][i]-a[i])/G),v=[0,1,2].map(i=>(q[3][i]-a[i])/G);
for(let i=0;i<G;i++)for(let j=0;j<G;j++){const P=(x,y,lift)=>[0,1,2].map(k=>(a[k]+u[k]*x+v[k]*y+n[k]*lift)*H),c=P(i+.5,j+.5,0),w=nz(c[0]*2.1+9,c[1]*2.1+9,c[2]*2.1+9);
if(cloud&&w<=.57)continue;let t=cloud?15:BANDS[type]?band(type,c[1]/H+(w-.5)*.3):BIOME[type][w<.47?0:w<.52?2:w<.64?1:3];if(!cloud&&(type==0||type==5)&&Math.abs(c[1])>.6)t=5;if(!cloud&&type<3&&t!=4&&r()<.03)t=12;
const up=cloud?.3:flat||BANDS[type]||w<.47?0:w<.64?.07:.14,tu=(t%4)*.25,tv=(t>>2)*.25,uv=[[tu+.004,tv+.246],[tu+.246,tv+.246],[tu+.246,tv+.004],[tu+.004,tv+.004]],
face=(pts,nn)=>{for(const k of[0,1,2,0,2,3])o.push(...pts[k],...nn,...uv[k])};
face([P(i,j,up),P(i+1,j,up),P(i+1,j+1,up),P(i,j+1,up)],n);
if(up&&!cloud)for(const[x,y,z,y2,d]of[[i,j,i+1,j,v.map(q=>-q*G/2)],[i+1,j,i+1,j+1,u.map(q=>q*G/2)],[i+1,j+1,i,j+1,v.map(q=>q*G/2)],[i,j+1,i,j,u.map(q=>-q*G/2)]])face([P(x,y,0),P(z,y2,0),P(z,y2,up),P(x,y,up)],d)}}return mesh(o)}
const BANDS={9:[14,3,15,1,3,14],10:[3,9,3,14,3,9],11:[6,13,6,4,6,13]},band=(type,y)=>BANDS[type][Math.floor((y+1.2)*5)%6];
const VOX={},planetKey=(seed,type,N,cloud)=>CUBIC?'c'+[seed,type,cloud]:[seed,type,N,cloud];function planet(seed,type,N=11,cloud){const key=planetKey(seed,type,N,cloud);if(VOX[key])return VOX[key];if(CUBIC)return VOX[key]=cubePlanet(seed,type,cloud,type==6);const o=[],nz=noise(seed*13+type+(cloud?500:0)),r=rng(seed*31+7),m=(N-1)/2,cell=2/N,
inside=(x,y,z)=>Math.hypot(x-m,y-m,z-m)<=m+.3;
for(let x=0;x<N;x++)for(let y=0;y<N;y++)for(let z=0;z<N;z++){if(!inside(x,y,z))continue;const open=FACES.filter(([n])=>!inside(x+n[0],y+n[1],z+n[2]));if(!open.length)continue;
const p=[(x-m)*cell,(y-m)*cell,(z-m)*cell],v=nz(p[0]*2.3+9,p[1]*2.3+9,p[2]*2.3+9);
if(cloud){if(v>.57)cubeInto(o,p[0]*1.17,p[1]*1.17,p[2]*1.17,cell/2,15);continue}
let t=BANDS[type]?band(type,p[1]+(v-.5)*.25):BIOME[type][v<.47?0:v<.52?2:v<.64?1:3];if((type==0||type==5)&&Math.abs(p[1])>.78)t=5;if(type<3&&t!=4&&r()<.035)t=12;cubeInto(o,...p,cell/2,t,open)}return VOX[key]=mesh(o)}
const CUBE=mesh((o=>(cubeInto(o,0,0,0,1,15),o))([]));
const ringOf=(n,lanes,seed)=>mesh((o=>{const r=rng(seed);for(const[a0,a1,tile]of lanes)for(let i=0;i<n;i++){const a=i/n*6.283+r()*.04,R=a0+r()*(a1-a0);cubeInto(o,Math.cos(a)*R,(r()-.5)*.02,Math.sin(a)*R,.028+r()*.025,tile)}return o})([]));
const blockRing=ringOf(260,[[1.4,1.55,1],[1.58,1.78,3],[1.82,1.96,9],[2.08,2.2,3],[2.24,2.34,2]],8);
// block black hole: disk lanes that turn at their own speed, plus a ring of blocks that faces the camera
const LANES=[[1.3,1.6,12,[1,1,.9],.9],[1.65,2.05,12,[1,.82,.45],.65],[2.1,2.6,8,[1,.75,.55],.48],[2.65,3.2,8,[.85,.45,.3],.34],[3.25,3.8,7,[.8,.35,.3],.24]].map(([a,b,t,c,v],i)=>({m:ringOf(Math.round(b*150),[[a,b,t]],i+31),c,v}));
const photon=ringOf(130,[[1.06,1.14,15]],51),halo=ringOf(190,[[1.24,1.42,12],[1.44,1.56,8]],52);
// solar wind: particles on a shell that is scaled outwards
const WIND=mesh((o=>{const r=rng(61);for(let k=0;k<420;k++){const a=r()*6.283,y=(r()-.5)*.5,R=.82+r()*.36,q=Math.sqrt(1-y*y);o.push(Math.cos(a)*q*R,y*R,Math.sin(a)*q*R,0,1,0,0,0)}return o})([]),0);
const NEB=[[-150,45,-170,70,[.25,.35,.9,.16]],[-110,20,-190,55,[.55,.25,.8,.12]],[160,-30,-140,75,[.1,.55,.65,.12]],[40,90,-190,60,[.9,.4,.3,.09]],[20,-70,180,80,[.3,.3,.8,.12]]];
const SKY=(()=>{const c=document.createElement('canvas');c.width=c.height=2;const g=c.getContext('2d');g.fillStyle='#030611';g.fillRect(0,0,2,2);return makeTex(c)})();
let skyBuildStarted=false;
function buildSkyAsync(){
 if(skyBuildStarted)return;skyBuildStarted=true;
 const w=320,h=160,c=document.createElement('canvas');c.width=w;c.height=h;
 const g=c.getContext('2d'),im=g.createImageData(w,h),N=noise(41),D=noise(87);let y=0;
 const chunk=()=>{if(!menuActive){skyBuildStarted=false;return}const end=Math.min(h,y+4);for(;y<end;y++){const b=y/(h-1)*3.14159,Y=Math.cos(b);for(let x=0;x<w;x++){const a=x/w*6.2832,X=Math.sin(b)*Math.cos(a),Z=Math.sin(b)*Math.sin(a),v=N(X*3+7,Y*3+7,Z*3+7),dust=D(X*7+3,Y*7+3,Z*7+3),band=Math.exp(-Math.pow((Y-X*.42)*3.6,2)),m=band*Math.max(0,v-.32)*1.9*(1.25-dust),n=Math.max(0,v-.56)*.8,o=(y*w+x)*4;im.data[o]=2+m*120+n*70;im.data[o+1]=3+m*105+n*40;im.data[o+2]=8+m*135+n*170;im.data[o+3]=255}}
 if(y<h){requestAnimationFrame(chunk);return}g.putImageData(im,0,0);gl.bindTexture(3553,SKY);gl.texImage2D(3553,0,6408,6408,5121,c);gl.texParameteri(3553,10240,9729);gl.texParameteri(3553,10241,9729);gl.texParameteri(3553,10242,10497);gl.texParameteri(3553,10243,33071);
 };requestAnimationFrame(chunk);
}
let stars=[],starBuildStarted=false;
function buildStarsAsync(){
 if(starBuildStarted||stars.length)return;starBuildStarted=true;
 const specs=[[1700,1,[.75,.8,.9,1],0],[260,1.8,[1,1,1,1],0],[45,3,[.8,.9,1,1],0],[1050,1,[.45,.5,.68,1],1]];let i=0;
 const next=()=>{if(!menuActive){starBuildStarted=false;return}if(i>=specs.length){starBuildStarted=false;return}
 const[n,ps,c,band]=specs[i],o=[],r=rng(11+i*7);for(let k=0;k<n;k++){let d=[r()-.5,r()-.5,r()-.5];if(band)d[1]=d[0]*.45+(r()-.5)*(r()-.5)*.35;const l=Math.hypot(...d)||1,R=260;o.push(d[0]/l*R,d[1]/l*R,d[2]/l*R,0,1,0,0,0)}
 stars.push({ps,c,m:mesh(o,0)});i++;setTimeout(next,35)};
 setTimeout(next,40);
}
const belt=mesh((o=>{const r=rng(77);for(let k=0;k<520;k++){const a=r()*6.283,R=30+(r()-.5)*2.4;o.push(Math.cos(a)*R,(r()-.5)*.7,Math.sin(a)*R,0,1,0,0,0)}return o})([]),0);
const kuiperBelt=mesh((o=>{const r=rng(778);for(let k=0;k<360;k++){const a=r()*6.283,R=1.0+r()*.18;o.push(Math.cos(a)*R,(r()-.5)*.025,Math.sin(a)*R,0,1,0,0,0)}return o})([]),0);
const circle=mesh((o=>{for(let i=0;i<=128;i++){const a=i/128*6.2832;o.push(Math.cos(a),0,Math.sin(a),0,1,0,0,0)}return o})([]),3);
const flatRing=mesh((o=>{for(let i=0;i<96;i++){const a=i/96*6.2832,b=(i+1)/96*6.2832;for(const[t,R]of[[a,1.45],[a,2.1],[b,2.1],[a,1.45],[b,2.1],[b,1.45]])o.push(Math.cos(t)*R,0,Math.sin(t)*R,0,1,0,0,0)}return o})([]));
const FEATURED=[['The Hive','geo.hivebedrock.network'],['CubeCraft','mco.cubecraft.net'],['Lifeboat','play.lbsg.net'],['Mineville','play.inpvp.net'],['Galaxite','play.galaxite.net'],['Enchanted','play.enchanted.gg']];
const HUES=[[.55,.7,1],[1,.75,.5],[.75,.55,1],[.5,1,.9],[1,.6,.7],[1,.95,.7]],GAL={};
function galaxyMesh(k){const key=k%10;if(GAL[key])return GAL[key];const r=rng(key*17+5),o=[],type=key%5,arms=2+key%3;
for(let i=0;i<1300;i++){let x,y=(r()-.5),z,d=Math.pow(r(),.68),a=r()*6.283;
if(type<2){a=d*(type?3:5)+(i%arms)*6.283/arms+(r()-.5)*(1.1-d*.6);x=Math.cos(a)*d;z=Math.sin(a)*d;if(type==1&&i%4==0){x=(r()-.5)*.9;z=(r()-.5)*.12}y*=.12*(1-d)}
else if(type==2){x=Math.cos(a)*d;z=Math.sin(a)*d*.62;y*=.5*(1-d)}
else if(type==3){const c=(i%4)*1.7;x=Math.cos(c)*.45+(r()-.5)*.9*d;z=Math.sin(c*1.3)*.4+(r()-.5)*.7;y*=.25}
else{const R=i%3?.8+(r()-.5)*.2:d*.25;x=Math.cos(a)*R;z=Math.sin(a)*R;y*=.08}
o.push(x,y,z,0,1,0,0,0)}return GAL[key]=mesh(o,0)}
const SPOTS=[[-90,20,-40],[330,-90,60],[-430,110,120],[140,160,-330],[-210,-150,300],[470,120,-220],[90,-60,380],[-500,-40,-280],[260,200,260],[-60,230,-520]];
var snap=1;let G=0,sys=[],sel=null,lines=[],planetQueue=[],galaxyQueue=[],yaw=.5,pitch=.55,cam=[0,60,90],aim=[0,0,0],state='idle',t0=0,now=0,zoom=1,last=0,panX=0,panY=0,dragPointers=new Map(),gesture=null,planetJob=false,galaxyJob=false;
const hash=s=>[...s].reduce((a,c)=>(a*31+c.charCodeAt(0))%9973,7);
const match=n=>n.toLowerCase().includes($('#q').value.trim().toLowerCase());
const worlds=()=>[...DATA.w].filter(w=>match(w.n)).sort((a,b)=>b.t-a.t).map(w=>({kind:'world',name:w.n,id:w.id,icon:w.i,info:(['Survival','Creative','Adventure'][w.m]||'Spectator')+' mode',when:w.t}));
const saved=()=>{const seen=new Set(),out=[];for(const line of String(DATA.s||'').split(/\r?\n/)){const p=line.trim().split(':');if(p.length<4)continue;const id=p.shift(),name=p.shift();let port='',stamp='';if(p.length>=3&&/^(0|\d{9,13})$/.test(p[p.length-1])&&/^\d{1,5}$/.test(p[p.length-2]))stamp=p.pop();port=p.pop();const address=p.join(':').trim(),portNumber=Number(port);if(!name||!address||!/^\d{1,5}$/.test(port)||portNumber<1||portNumber>65535)continue;const key=(address+':'+portNumber).toLowerCase();if(seen.has(key))continue;seen.add(key);out.push({kind:'server',name,id:address+':'+portNumber,info:address+':'+portNumber,serverId:id,when:Number(stamp)||0})}return out};
function row(box,label,fn,on){const d=document.createElement('div');d.textContent=label;if(on)d.className='on';d.onclick=fn;box.append(d);return d}
function head4(box,t){const h=document.createElement('h4');h.textContent=t;box.append(h)}
const maxR=()=>Math.max(0,...sys.map(s=>s.r||0));
function schedulePlanetWork(){if(planetJob||!menuActive||!planetQueue.length)return;planetJob=true;setTimeout(()=>{planetJob=false;if(!menuActive)return;try{for(let n=0;n<3&&planetQueue.length;n++){const s=planetQueue.shift();if(!s)continue;if(!s.vox)s.vox=planet(s.meshSeed,s.meshType,s.meshN);if(s.cloudSeed!=null&&!s.clouds)s.clouds=planet(s.cloudSeed,0,s.cloudN,true)}}catch(error){showFallback(error);return}schedulePlanetWork()},72)}
function scheduleGalaxyWork(){if(galaxyJob||!menuActive||!galaxyQueue.length)return;galaxyJob=true;setTimeout(()=>{galaxyJob=false;if(!menuActive)return;try{for(let n=0;n<4&&galaxyQueue.length;n++){const s=galaxyQueue.shift();if(s&&!s.mesh)s.mesh=galaxyMesh(s.meshIndex)}}catch(error){showFallback(error);return}scheduleGalaxyWork()},64)}
function build(){$('#tags').innerHTML='';const list=$('#list');list.innerHTML='';lines=[];sys=[];planetQueue=[];galaxyQueue=[];
if(G==0){const all=worlds(),sunR=42*CFG.sunSize,gap=CFG.orbitSpacing;
const KINDS=[['Mercury-like rocky',2.1,4],['Venus-like volcanic',3.2,1],['Earth-like ocean',3.6,0],['Mars-like red desert',2.6,2],['Jupiter-like gas giant',13.5,9],['Saturn-like ringed giant',11.5,10],['Uranus-like ice giant',8.2,11],['Neptune-like ice giant',8,11],['Pluto-like dwarf',1.7,3],['Ocean moon',3,5],['Frozen dwarf',2.8,3],['Lush terrestrial',4.3,0],['Super-Earth',6,5],['Ringed desert',4.8,1],['Hot Jupiter',10,9],['Ice dwarf',2.4,3]];
const moonCounts=[0,0,1,2,4,4,3,3,1,1,1,1,2,2,3,1];let edge=sunR*2.15;sys=[{kind:'create',name:'Create New World',info:'The star at the heart of your system',r:0,size:sunR,vox:null,meshSeed:3,meshType:6,meshN:17,cloudSeed:null,cloudN:0,sun:1},...all.map((it,i)=>{const k=hash(it.id),[label,base,type]=KINDS[i<KINDS.length?i:(k+i)%KINDS.length],size=Math.min(sunR*.4,base*(i<KINDS.length?1:.82+k%5*.08)),rings=type==10||label.toLowerCase().includes('ringed'),ext=size*(rings?2.35:1.18);
const r=edge+ext+(30+i*4+(i>=4?16:0)+(i>=8?22:0))*gap;edge=r+ext+(22+i*.55)*gap;return{...it,label,r,size,rings,a:i*2.4+1,sp:90/Math.pow(r,1.5),vox:null,meshSeed:type*19+7,meshType:type,meshN:11,cloudSeed:[9,10,11].includes(type)?100+type:null,cloudN:9,moonCount:moonCounts[i]??(k%3==0?1:0),atm:ATM[type],clouds:null,axialTilt:.08+(k%8)*.045}})];
planetQueue=sys.filter(s=>s.kind=='world'||s.sun);
head4(list,DATA.loaded?all.length+' WORLDS':'Loading worlds…');all.forEach(w=>row(list,w.name,()=>select(sys.find(s=>s.id==w.id)),sel&&sel.id==w.id))}
if(G==1){let n=0;const allSaved=saved();send('servercount:'+allSaved.length);const sections=[['Featured',FEATURED.filter(f=>match(f[0])).map(([name,h])=>({kind:'server',name,id:h+':19132',info:'Featured server'}))],['Saved',allSaved.filter(x=>match(x.name))]];for(const[title,items]of sections){head4(list,title+' · '+items.length);if(!items.length)row(list,title=='Saved'?'No saved servers detected':'No featured servers match',()=>{});
items.forEach(it=>{const k=hash(it.id),m=n++,p=SPOTS[m]||[((k*37+m*211)%1100)-550,((k*13+m*97)%400)-200,((k*53+m*149)%1100)-550];const g={...it,star:1,galaxy:1,size:[95,60,130,75,110,55,85,65,100,70][m%10],pos:p,mesh:null,meshIndex:m,tilt:((k+m*5)%9-4)*.2,hue:k%6};sys.push(g);galaxyQueue.push(g);row(list,it.name,()=>select(g))})}}
if(G==2){sys=[{kind:'realms',name:'Minecraft Realms',info:'Join with an invite code',r:0,size:6,vox:null,meshSeed:21,meshType:5,meshN:11,cloudSeed:null,cloudN:0,rings:1,moon:1,atm:[.6,.5,1]}];planetQueue=[sys[0]];head4(list,'REALMS');row(list,'Join by invite code',()=>select(sys[0]))}
sys.forEach(s=>{s.tag=document.createElement('div');s.tag.className='tag';s.tag.textContent=s.name;s.tag.onclick=()=>select(s);$('#tags').append(s.tag)});schedulePlanetWork();scheduleGalaxyWork()}
function el(tag,text,parent){const e=document.createElement(tag);e.textContent=text;parent.append(e);return e}
function input(c,ph,v=''){const i=document.createElement('input');i.placeholder=ph;i.value=v;i.maxLength=80;c.append(i);return i}
function panel(title,info,tag){const c=$('#card');c.innerHTML='';c.style.display='block';c.dataset.tag=tag||'CONSOLE';el('h2',title,c);el('p',info,c);return c}
function action(c,label,fn,main){const b=el('button',label,c);if(main)b.className='go';b.onclick=fn}
function select(s){if(!s)return;sel=s;const c=panel(s.name,s.info||'',{world:'PLANET',create:'STAR',server:'GALAXY',realms:'BLACK HOLE'}[s.kind]);
if(s.kind=='world'&&s.icon){const im=el('img','',c);im.src='data:image/jpeg;base64,'+s.icon}
if(s.kind=='world'){const t=el('dl','',c);for(const[a,b]of[['Class',s.label],['Diameter',(s.size*2874|0).toLocaleString('en-US')+' km'],['Orbit',(s.r/134).toFixed(2)+' AU'],['Period',Math.round(365*Math.pow(s.r/134,1.5)).toLocaleString('en-US')+' d']]){el('dt',a,t);el('dd',b,t)}}
if(s.kind=='server'){el('p',s.info=='Featured server'?'Details and joining are handled by the game\u2019s Servers tab.':'A server from your saved list.',c);el('p',s.id,c);const m=el('p','Asking the server…',c);m.id='motd';send('ping:'+s.id);if(demo)m.textContent='Live message and player count appear inside the game.'}if(s.when)el('p','Last played '+new Date(s.when*1000).toLocaleDateString('en-US'),c);
if(s.kind=='realms'){const code=input(c,'Invite code');action(c,'Join Realm',()=>{const v=code.value.replace(/[^\w-]/g,'');if(v)go('realm:'+v);else code.focus()},1);}
else if(s.kind=='create'){c.children[1].textContent='Opens the game\u2019s own world creator.';action(c,'Create New World',()=>go('tap:create'),1)}
else action(c,s.kind=='world'?'Play':'Join',()=>go(s.kind=='world'?'play:'+s.id+'|'+[...DATA.w].sort((a,b)=>b.t-a.t).findIndex(w=>w.id==s.id):'server:'+s.id),1);
action(c,'Close',unselect);build();sel=sys.find(x=>x.id==s.id&&x.kind==s.kind)||sel}
function addServer(){unselect();const c=panel('Add Server','Saved to your Minecraft server list');const n=input(c,'Name'),a=input(c,'Address'),p=input(c,'Port','19132');
action(c,'Save',()=>{const nm=n.value.replace(/[#|:]/g,'').trim(),ad=a.value.replace(/[^\w.-]/g,''),pt=p.value.replace(/\D/g,'')||'19132';if(!nm||!ad)return(nm?a:n).focus();send('add:'+nm+'|'+ad+':'+pt);if(demo){DATA.s+='9:'+nm+':'+ad+':'+pt+':0\n';unselect()}else away()},1);action(c,'Close',unselect)}
function unselect(){sel=null;$('#card').style.display='none';build()}
let cmd='';function go(x){cmd=x;const s=sel;$('#card').style.display='none';if(/^(play|server):/.test(x)){send(x);away()}else{send(x);if(demo){$('#msg').textContent='Opens in Minecraft';setTimeout(home,1200)}else away()}}
function away(){menuActive=false;sel=null;$('#card').style.display='none';$('#msg').textContent='';document.body.className='closed'}
function arrive(){state='warp';t0=now;$('#msg').textContent='Entering '+sel.name}
function home(){state='idle';sel=null;$('#card').style.display='none';document.body.classList.remove('busy');$('#msg').textContent='';$('#flash').style.opacity=0;build()}
function close_(){away();send('close')}
const labels=()=>{$('#shape').textContent=CUBIC?'Planets: Cube':'Planets: Sphere';$('#fx').textContent='Effects: '+['Off','Calm','Full'][FX]};
const prefs=()=>{CFG.planetShape=CUBIC?'cube':'sphere';CFG.effects=FX;labels();build();send('config:'+JSON.stringify(CFG))};
$('#shape').onclick=()=>{CUBIC=1-CUBIC;sel=null;$('#card').style.display='none';prefs()};$('#fx').onclick=()=>{FX=(FX+1)%3;prefs()};labels();
window.setInfo=(addr,t)=>{const m=$('#motd');if(!m||!sel||sel.id!=addr)return;const f=t.split(';'),clean=x=>(x||'').replace(/\u00a7./g,'');m.textContent=f.length>5?clean(f[1])+(f[7]?' \u2014 '+clean(f[7]):'')+' \u00b7 '+f[4]+'/'+f[5]+' players \u00b7 '+f[3]:'The server did not answer.'};
window.setW=d=>{DATA=d||{w:[],s:''};DATA.loaded=true;if(DATA.cf){try{applyCfg(JSON.parse(DATA.cf));labels()}catch(e){send('log:config.json is not valid JSON')}}if(menuActive)build();};
window.openMenu=g=>{document.body.className='';menuActive=true;snap=1;G=g||0;page=0;tabs();home();cam=[0,60,90];yaw=.5;pitch=.55;zoom=1;panX=panY=0;buildStarsAsync();buildSkyAsync();if(!frameActive){frameActive=true;requestAnimationFrame(frame)}};
function tabs(){$('#open').style.display=G?'':'none';$('#open').textContent=G==1?'Open Servers':'Open Realms';[...$('#tabs').children].forEach((b,i)=>b.classList.toggle('on',i==G));$('#title').textContent=['GebraVidra','Servers','Realms'][G];$('#new').textContent=['+ New World','+ Add Server','Join by Code'][G]}
[...$('#tabs').children].forEach((b,i)=>b.onclick=()=>{if(i==G)return;G=i;page=0;sel=null;zoom=1;panX=panY=0;$('#card').style.display='none';tabs();build();cam=[cam[0]+40,cam[1]+20,cam[2]+40]});
$('#q').oninput=()=>{page=0;sel=null;$('#card').style.display='none';build()};
$('#new').onclick=()=>G==1?addServer():G==0?go('tap:create'):select(sys[0]);$('#back').onclick=close_;$('#open').onclick=()=>{send(G==1?'tap:servers':'tap:realms');away()};
const clamp=(v,a,b)=>Math.max(a,Math.min(b,v));
const viewDistance=()=>{if(sel)return Math.max(12,sel.size*(sel.galaxy?2.8:sel.sun?4.5:6))*zoom;return (G==0?Math.max(220,maxR()*2.55+80):G==1?720:80)*zoom};
const worldPerPixel=()=>viewDistance()/Math.max(1,innerWidth)*1.35;
const setZoom=v=>{zoom=clamp(v,.22,4.2)};
function resetView(){zoom=1;panX=panY=0;yaw=.5;pitch=.55;snap=0}
$('#zoomIn').onclick=()=>setZoom(zoom*.78);$('#zoomOut').onclick=()=>setZoom(zoom/ .78);$('#viewReset').onclick=resetView;
cv.addEventListener('contextmenu',e=>e.preventDefault());
cv.addEventListener('wheel',e=>{e.preventDefault();setZoom(zoom*Math.exp(e.deltaY*.00115))},{passive:false});
cv.addEventListener('pointerdown',e=>{if(!menuActive)return;if(e.pointerType==='mouse'&&e.button!==0&&e.button!==2)return;e.preventDefault();try{cv.setPointerCapture(e.pointerId)}catch(_){}dragPointers.set(e.pointerId,{x:e.clientX,y:e.clientY});if(dragPointers.size===1)gesture={mode:e.pointerType==='mouse'&&e.button===2?'pan':'rotate',x:e.clientX,y:e.clientY};else if(dragPointers.size>=2){const q=[...dragPointers.values()],dx=q[1].x-q[0].x,dy=q[1].y-q[0].y;gesture={mode:'pinch',distance:Math.max(1,Math.hypot(dx,dy)),midX:(q[0].x+q[1].x)/2,midY:(q[0].y+q[1].y)/2}}});
cv.addEventListener('pointermove',e=>{if(!dragPointers.has(e.pointerId))return;const old=dragPointers.get(e.pointerId),dx=e.clientX-old.x,dy=e.clientY-old.y;dragPointers.set(e.pointerId,{x:e.clientX,y:e.clientY});if(dragPointers.size>=2){const q=[...dragPointers.values()],x=q[1].x-q[0].x,y=q[1].y-q[0].y,dist=Math.max(1,Math.hypot(x,y)),mx=(q[0].x+q[1].x)/2,my=(q[0].y+q[1].y)/2;if(gesture&&gesture.mode==='pinch'){setZoom(zoom*gesture.distance/dist);const scale=worldPerPixel();panX-=(mx-gesture.midX)*scale;panY+=(my-gesture.midY)*scale}gesture={mode:'pinch',distance:dist,midX:mx,midY:my};return}if(!gesture)return;if(gesture.mode==='pan'){const scale=worldPerPixel();panX-=dx*scale;panY+=dy*scale}else{yaw-=dx*.0065;pitch=clamp(pitch+dy*.0055,-1.25,1.25)}gesture.x=e.clientX;gesture.y=e.clientY});
const endPointer=e=>{dragPointers.delete(e.pointerId);if(dragPointers.size===1){const q=[...dragPointers.values()][0];gesture={mode:'rotate',x:q.x,y:q.y}}else if(!dragPointers.size)gesture=null;else{const q=[...dragPointers.values()],dx=q[1].x-q[0].x,dy=q[1].y-q[0].y;gesture={mode:'pinch',distance:Math.max(1,Math.hypot(dx,dy)),midX:(q[0].x+q[1].x)/2,midY:(q[0].y+q[1].y)/2}}};
cv.addEventListener('pointerup',endPointer);cv.addEventListener('pointercancel',endPointer);cv.addEventListener('lostpointercapture',e=>{dragPointers.delete(e.pointerId);if(!dragPointers.size)gesture=null});
function frame(ms){if(renderFailed||!menuActive){frameActive=false;return}requestAnimationFrame(frame);try{now=ms/1000;const dt=Math.min(.05,now-last);last=now;
const W=Math.max(1,innerWidth),H=Math.max(1,innerHeight),d=Math.min(devicePixelRatio||1,1.4),pw=Math.max(1,W*d|0),ph=Math.max(1,H*d|0);if(cv.width!=pw||cv.height!=ph){cv.width=pw;cv.height=ph}gl.viewport(0,0,cv.width,cv.height);
gl.clearColor(.006,.008,.016,1);gl.clear(16640);const P=persp(.8,W/H),k=now-t0;
sys.forEach(s=>{if(s.star)return;if(s.r){if(state=='idle'&&s!==sel)s.a+=s.sp*dt*CFG.motionSpeed;s.pos=[Math.cos(s.a)*s.r,0,Math.sin(s.a)*s.r]}else s.pos=[0,0,0]});
const space=state=='warp'||state=='ready'||state=='spawn',Z=[Math.max(220,maxR()*2.55+80),720,52][G]*zoom;
let want=G==1?[Math.sin(yaw-.5)*Z*.6,Z*.55+(pitch-.55)*40,Math.cos(yaw-.5)*Z]:[Math.sin(yaw)*Math.cos(pitch)*Z,Math.sin(pitch)*Z,Math.cos(yaw)*Math.cos(pitch)*Z],at=[0,0,0];
if(sel){const s=sel,a=s.r?s.a:yaw,dir=s.star?[0,0,1]:s.r?[-Math.sin(a)*.85+Math.cos(a)*-.3,.35,Math.cos(a)*.85+Math.sin(a)*-.3]:[Math.sin(a),.35,Math.cos(a)],dist=((state=='fly'&&k>.8?2.1:s.galaxy?2.4:s.sun?4:5)*s.size+4)*zoom;want=s.pos.map((v,i)=>v+dir[i]*dist);at=s.pos}
const right=[Math.cos(yaw),0,-Math.sin(yaw)],up=[-Math.sin(yaw)*Math.sin(pitch),Math.cos(pitch),-Math.cos(yaw)*Math.sin(pitch)],shift=[right[0]*panX+up[0]*panY,right[1]*panX+up[1]*panY,right[2]*panX+up[2]*panY];want=want.map((v,i)=>v+shift[i]);at=at.map((v,i)=>v+shift[i]);const e=snap?1:1-Math.exp(-dt*(state=='fly'?2.4:8));snap=0;cam=cam.map((v,i)=>v+(want[i]-v)*e);aim=aim.map((v,i)=>v+(at[i]-v)*e);
const eye=space?[0,0,30]:cam,V=look(eye,space?[0,0,0]:aim),VP=mul(P,V.v);gl.uniformMatrix4fv(U.VP,false,VP);gl.uniform3fv(U.L,space?[20,30,40]:G==0?[0,0,0]:[30,20,30]);gl.uniform3fv(U.E,eye);gl.uniform1f(U.T,now%628.3);
const at3=(x,y,z)=>eye.map((v,i)=>v+V.x[i]*x+V.y[i]*y-V.z[i]*z),face=new Float32Array([...V.x,0,...V.y,0,...V.z,0,0,0,0,1]);
const glow=(p,size,c)=>{gl.enable(3042);gl.blendFunc(770,1);gl.depthMask(false);draw(quadM,chain(T(...p),face,T(0,0,0,size)),{k:4,c});gl.depthMask(true);gl.disable(3042)};
gl.depthMask(false);draw(sphere,chain(T(...eye),R(1,now*.003),T(0,0,0,300)),{k:6,t:SKY});gl.depthMask(true);
const add=()=>{gl.enable(3042);gl.blendFunc(770,1);gl.depthMask(false)},done=()=>{gl.depthMask(true);gl.disable(3042)};
const drawGalaxy=s=>{const c=HUES[s.hue];glow(s.pos,s.size*.72,[...c,.11]);add();const M=chain(T(...s.pos,s.size),R(0,s.tilt),R(2,s.tilt*.7),R(1,-now*.07));if(s.mesh){draw(s.mesh,M,{c:[...c,.68],ps:d*1.25});draw(s.mesh,chain(M,R(1,.5),T(0,0,0,.38)),{c:[1,.92,.82,.34],ps:d*.9})}else draw(sphere,T(...s.pos,s.size*.12),{c:[...c,.7]});done();glow(s.pos,s.size*.12,[1,.94,.84,.72])};
const drawHole=s=>{const z=s.size,tilt=chain(T(...s.pos,z),R(0,.14),R(2,-.08));glow(s.pos,z*6,[1,.55,.2,.1]);
draw(s.vox||sphere,T(...s.pos,z),{c:[0,0,0,1]});const up=chain(T(...s.pos),face,R(0,1.5708));
draw(halo,chain(up,R(1,now*.25),T(0,0,0,z)),{k:1,t:ATLAS,c:[1,.75,.4,1]});draw(photon,chain(up,R(1,-now*.5),T(0,0,0,z)),{k:1,t:ATLAS,c:[1,.95,.8,1]});
for(const l of LANES)draw(l.m,chain(tilt,R(1,-now*l.v)),{k:1,t:ATLAS,c:[...l.c,1]});glow(s.pos,z*3.2,[1,.7,.35,.14])};
const skyM=chain(T(...eye),R(1,now*.003));gl.depthMask(false);for(const s of stars)draw(s.m,skyM,{c:s.c,ps:s.ps*d/2});gl.depthMask(true);
if(!space){for(const[x,y,z,r,c]of NEB)glow([eye[0]+x,eye[1]+y,eye[2]+z],r,c);
const m=now%7;if(m<.9){const n=Math.floor(now/7),r=rng(n*13+5),sx=(r()-.5)*40,sy=6+r()*8;for(let i=0;i<14;i++){const q=m*26-i*.45;glow(at3(sx+q,sy-q*.35,45),.45-i*.025,[.8,.9,1,(1-m/.9)*(1-i/14)])}}
gl.enable(3042);gl.blendFunc(770,771);
if(G==0){for(const s of sys)if(s.r)draw(circle,T(0,0,0,s.r),{c:[...(s.atm||[.55,.7,1]),s===sel?.8:.27]});draw(belt,chain(T(0,0,0,(sys[4]?sys[4].r+25:190)/30),R(1,now*.02)),{c:[.68,.62,.52,.7],ps:d*.9});draw(kuiperBelt,chain(T(0,0,0,Math.max(260,maxR()+55)),R(1,-now*.006)),{c:[.35,.48,.72,.2],ps:d*.7})}
for(const l of lines)draw(l,I(),{c:[.55,.75,1,.45]});gl.disable(3042);
for(const s of sys){if(s.star&&!s.galaxy){const tw=1+Math.sin(now*2+hash(s.id))*.12;glow(s.pos,1.7*tw,[.5,.7,1,.85]);draw(sphere,T(...s.pos,.26),{c:[1,1,1,1]});continue}
if(s.galaxy){drawGalaxy(s);continue}if(s.kind=='realms'){drawHole(s);continue}
const M=chain(T(...s.pos,s.size),R(2,s.axialTilt||.08),R(1,now*(s.r?.25:.06)));draw(s.vox||sphere,M,{k:s.vox?(s.sun?1:0):2,t:s.vox?ATLAS:undefined,c:s.vox?[1,1,1,1]:s.sun?[1,.38,.08,1]:(s.atm||[.55,.68,.9]).concat(1)});
gl.enable(3042);gl.blendFunc(770,771);if(s.clouds)draw(s.clouds,chain(T(...s.pos,s.size),R(2,.3),R(1,now*.4)),{k:0,t:ATLAS,c:[1,1,1,.95]});
gl.blendFunc(770,1);gl.depthMask(false);if(s.atm&&!s.sun&&!CUBIC)draw(sphere,chain(T(...s.pos,s.size*1.22)),{k:8,c:[...s.atm,1]});gl.depthMask(true);gl.disable(3042);
if(s.rings)draw(blockRing,chain(T(...s.pos,s.size),R(0,.35),R(1,now*.15)),{k:0,t:ATLAS});
if(s.moonCount){for(let j=0;j<Math.min(3,s.moonCount);j++){const a=now*(.45+j*.14)+s.size*9+j*2.4,rad=s.size*(2.0+j*.42),ms=s.size*(.13-j*.024);if(j===0&&s.moonCount>1)draw(circle,chain(T(...s.pos),R(2,s.axialTilt||.08),T(0,0,0,rad)),{c:[.45,.58,.78,.16]});draw(sphere,T(s.pos[0]+Math.cos(a)*rad,s.pos[1]+Math.sin(a*.7)*s.size*.13,s.pos[2]+Math.sin(a)*rad,ms),{c:j?[.52,.58,.68,1]:[.7,.73,.76,1]})}}
if(s.sun){const z=s.size;
// three prominences arching out of the surface
for(let j=0;j<3;j++){const a=j*2.1+now*.1,lift=(.18+.12*Math.sin(now*.8+j*2))*FX;if(!FX)continue;for(let q=0;q<=14;q++){const f=q/14,g=Math.sin(f*3.1416),ang=a+f*.8,h=z*((CUBIC?1.05:.96)+g*lift);draw(CUBE,T(Math.cos(ang)*h,g*z*.35*(j-1),Math.sin(ang)*h,z*(.04+.03*g)),{c:[1,.45+.3*g,.08,1]})}}
gl.enable(3042);gl.blendFunc(770,1);gl.depthMask(false);
glow(s.pos,z*1.6,[1,.72,.25,.5]);gl.enable(3042);gl.depthMask(false);draw(quadM,chain(T(...s.pos),face,T(0,0,0,z*2.7)),{k:7,c:[1,.6,.18,[0,.4,.7][FX]]});if(!sel&&FX)glow(s.pos,z*3.4,[1,.42,.12,.05*FX]);
gl.enable(3042);gl.depthMask(false);const far=Math.min(520,maxR()+10);
// solar wind streaming outwards
for(let j=0;j<[0,3,5][FX];j++){const f=(now*.035*FX+j/[1,3,5][FX])%1;draw(WIND,chain(T(0,0,0,z*1.1+f*far),R(1,j*1.7)),{c:[1,.78,.4,(1-f)*.22*FX],ps:d*1.3})}
// radiation waves and coronal bubbles
for(let j=0;j<[0,2,3][FX];j++){const f=(now*.04*FX+j/[1,2,3][FX])%1;draw(circle,T(0,0,0,z+f*far),{c:[1,.55,.2,(1-f)*.18*FX]});draw(circle,T(0,0,0,z*.96+f*far),{c:[1,.8,.4,(1-f)*.07*FX]});if(!sel&&FX>1)draw(sphere,T(0,0,0,z+f*14),{k:3,c:[1,.5,.15,(1-f)*.5]})}
gl.depthMask(true);gl.disable(3042)}}
if(state=='fly'){$('#flash').style.opacity=k>.85?1:0;if(k>1.15)arrive()}}
else if(state!='spawn'){$('#flash').style.opacity=0;
for(const q of PTS){const z=((q.r*80-now*30)%80+80)%80+1;draw(sphere,chain(T(...at3(q.x*40,q.y*24,z)),face,new Float32Array([.025,0,0,0,0,.025,0,0,0,0,.8,0,0,0,0,1])),{c:[.75,.85,1,1]})}
if(state=='warp'&&k>(demo?2:4)){state='ready';$('#msg').textContent='Tap to spawn'}}
else{const m=Math.min(1,k/1.6),sm=m*m*(3-2*m),dive=Math.max(0,(k-2.4)/1.1);
if(m<1)for(const q of PTS){const r=(1-sm)*(6+q.r*9),a=k*4*(1-sm);draw(sphere,T(...at3(q.d[0]*r*Math.cos(a)-q.d[2]*r*Math.sin(a)+q.x*1.4,q.d[1]*r+q.y*2.6,12+q.d[2]*r*.4),.06*(1-sm*.7)),{c:[.85,.92,1,1]})}
$('#msg').textContent=k<2.4?'Spawning':'';$('#flash').style.opacity=k>3.25||Math.abs(k-1.2)<.15?1:0;if(k>3.9){if(demo)home();else close_()}}
const used=[];$('#hud').textContent=(G==0?sys.length-1+' PLANETS':G==1?sys.length+' GALAXIES':'1 SINGULARITY')+' \u00b7 ZOOM '+(1/zoom).toFixed(1)+'x';
{const r=$('#ret'),on=sel&&sel.sc&&state=='idle';r.style.display=on?'block':'none';if(on){const z=Math.max(24,sel.sc[2]*1.45);r.style.width=r.style.height=z*2+'px';r.style.left=sel.sc[0]-z+'px';r.style.top=sel.sc[1]-z+'px'}}
for(const s of sys){const p=s.pos,v=[0,1,2,3].map(i=>VP[i]*p[0]+VP[4+i]*p[1]+VP[8+i]*p[2]+VP[12+i]),ok=v[3]>0&&!space;s.sc=ok?[(v[0]/v[3]+1)*W/2,(1-v[1]/v[3])*H/2,(s.galaxy?s.size*.3:s.star?.6:s.size)/v[3]*P[5]*H/2]:null;
const show=CFG.showLabels&&ok&&state=='idle'&&(!sel||s===sel)&&s.sc[0]>160;const lx=show?s.sc[0]+s.sc[2]*.75:0,free=show&&(s===sel||!used.some(([x,y,w])=>lx<x+w&&x<lx+s.tag.offsetWidth&&Math.abs(y-s.sc[1])<16));if(free)used.push([lx,s.sc[1],s.tag.offsetWidth]);s.tag.style.display=show?'':'none';s.tag.style.opacity=free?1:0;s.tag.style.pointerEvents=free?'':'none';if(show){s.tag.style.left=s.sc[0]+s.sc[2]*.75+'px';s.tag.style.top=s.sc[1]+'px'}}
// Planet and galaxy buffers are created by low-frequency background tasks, never inside this frame.
}catch(error){showFallback(error)}}
document.body.className='closed';send('ready');
 }catch(error){showFallback(error)}
}
init3D();
</script></body></html>
)DMENU";
