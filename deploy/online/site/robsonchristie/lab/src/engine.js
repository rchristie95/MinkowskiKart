// Shared parts of every room: renderer, walking, wall boards, screens, pop-up spots, controls, doors.
import * as THREE from "three";
import {drunk,stagger,sway,paint} from "./drunk.js";
export {THREE};
export const $=i=>document.getElementById(i);
export const GREEN=0x39ff88,AMBER=0xffc857,PALE=0xeafff2,VIOLET=0xc9a6ff,BLUE=0x6fc8ff;
export const css={g:"#39ff88",a:"#ffc857",w:"#d9ffe7",d:"#8ac79d",v:"#c9a6ff",b:"#6fc8ff"};
export const FONT='"Cascadia Mono","IBM Plex Mono",Consolas,monospace';
export const calm=matchMedia("(prefers-reduced-motion: reduce)").matches;
export const clamp=(v,a,b)=>Math.min(b,Math.max(a,v));
export const basic=(color,o={})=>new THREE.MeshBasicMaterial({color,...o});
export const glass=(color,opacity)=>basic(color,{transparent:true,opacity,depthWrite:false,side:THREE.DoubleSide});

const view=$("view"),gl=new THREE.WebGLRenderer({canvas:view,antialias:true});
const cam=new THREE.PerspectiveCamera(70,1,.05,140);cam.rotation.order="YXZ";
export const me={x:0,z:5,yaw:0,pitch:-.06};
const keys=new Set(),ptr=new Map(),ray=new THREE.Raycaster();
let room=null,ctx=null,go=()=>{},stick={x:0,y:0},moved=false,auto=false,near=null,sharp=1,slow=0,t0=0;
export const onDoor=f=>go=f;

// ---- a room's toolkit ---------------------------------------------------------
class Room{
 constructor(def){this.def=def;this.scene=new THREE.Scene();this.scene.background=new THREE.Color(0x000400);this.scene.fog=new THREE.Fog(0x000400,18,62);
  this.scene.add(new THREE.HemisphereLight(0xd6ffe4,0x02210c,1.3));const s=new THREE.DirectionalLight(0xffffff,.9);s.position.set(3,8,6);this.scene.add(s);
  this.clicks=[];this.spots=[];this.doors=[];this.workers=new Set();this.timers=new Set();this.textures=[];this.solids=[];this.bounds={x:8.4,z0:-40,z1:7.8};}
 add(geo,mat,x=0,y=0,z=0){const m=geo instanceof THREE.Object3D?geo:new THREE.Mesh(geo,mat);m.position.set(x,y,z);this.scene.add(m);return m;}
 // Plain hall: half-width w, from z1 (behind the start) to z0 (far end), height h.
 hall({w=9,z0=-40,z1=8,h=8,rib=6,floor=true}={}){const L=z1-z0,m=(z0+z1)/2,dark=new THREE.MeshLambertMaterial({color:0x06180c}),beam=new THREE.MeshLambertMaterial({color:0x0f3a1f});
  this.bounds={x:w-.6,z0:z0+.7,z1:z1-.6};
  for(const s of[-1,1]){this.add(new THREE.BoxGeometry(.3,h,L),dark,s*(w+.2),h/2,m);for(const y of[.05,h-.12])this.add(new THREE.BoxGeometry(.07,.05,L),basic(GREEN),s*w,y,m);}
  for(const z of[z0,z1])this.add(new THREE.BoxGeometry(2*w+.6,h,.3),dark,0,h/2,z+(z===z0?-.15:.15));
  this.add(new THREE.BoxGeometry(2*w+.6,.2,L),new THREE.MeshLambertMaterial({color:0x030c06}),0,h+.1,m);
  for(let z=z1-rib;z>z0+1;z-=rib){for(const s of[-1,1])this.add(new THREE.BoxGeometry(.22,h,.18),beam,s*(w-.05),h/2,z);this.add(new THREE.BoxGeometry(2*w,.12,.18),beam,0,h-.06,z);}
  if(floor){const c=document.createElement("canvas");c.width=c.height=128;const g=c.getContext("2d");g.fillStyle="#010a04";g.fillRect(0,0,128,128);g.strokeStyle="#14622f";g.lineWidth=2;g.strokeRect(0,0,128,128);
   const t=new THREE.CanvasTexture(c);t.colorSpace=THREE.SRGBColorSpace;t.wrapS=t.wrapT=THREE.RepeatWrapping;t.repeat.set(w,L/2);t.anisotropy=8;this.add(new THREE.PlaneGeometry(2*w,L),basic(0xffffff,{map:t}),0,0,m).rotation.x=-Math.PI/2;}}
 text(w,h,lines,x,y,z,ry=0,o={}){const k=128,c=document.createElement("canvas");c.width=w*k;c.height=h*k;const g=c.getContext("2d");
  const lay=(f,draw)=>{let yy=o.clear?0:34;for(const[t,size0,col]of lines){const size=size0*f;g.font=`${size0>44?700:400} ${size}px ${FONT}`;g.fillStyle=col||css.w;g.textBaseline="top";g.textAlign=o.center?"center":"left";
   let line="";const max=c.width-(o.clear?0:72),X=o.center?c.width/2:36*!o.clear,put=()=>{if(draw)g.fillText(line.trimEnd(),X,yy);yy+=size*1.3;};for(const word of t.split(" ")){if(g.measureText(line+word).width>max&&line){put();line="";}line+=word+" ";}put();yy+=(o.gap??16)*f;}return yy-(o.gap??16)*f;};
  let f=1;while(f>.5&&lay(f,false)>c.height-(o.clear?0:26))f*=.96;
  if(!o.clear){g.fillStyle="#000a03";g.fillRect(0,0,c.width,c.height);g.strokeStyle=o.edge||css.g;g.lineWidth=4;g.strokeRect(8,8,c.width-16,c.height-16);}
  lay(f,true);
  const tx=new THREE.CanvasTexture(c);tx.colorSpace=THREE.SRGBColorSpace;tx.anisotropy=8;const m=this.add(new THREE.PlaneGeometry(w,h),basic(0xffffff,{map:tx,fog:false,transparent:!!o.clear,side:o.both?THREE.DoubleSide:THREE.FrontSide}),x,y,z);m.rotation.y=ry;return m;}
 // Wall board on the left (side -1) or right (+1) wall. Clicking it opens the paper panel.
 board(side,z,title,body,note,o={}){const W=this.bounds.x+.6,m=this.text(o.w||5.4,o.h||3.5,[[title,o.size||54,css.g],[body,36],...(note?[[note,34,css.d]]:[])],side*(W-.32),o.y||3,z,-side*Math.PI/2);this.click(m,o.open||(()=>openInfo()));return m;}
 click(m,f){m.userData.f=f;this.clicks.push(m);}
 // A live canvas on a wall. draw(g,w,h) is called by the room when data changes.
 screen(w,h,x,y,z,ry=0,k=110){const c=document.createElement("canvas");c.width=w*k;c.height=h*k;const g=c.getContext("2d"),t=new THREE.CanvasTexture(c);t.colorSpace=THREE.SRGBColorSpace;t.anisotropy=8;
  const m=this.add(new THREE.PlaneGeometry(w,h),basic(0xffffff,{map:t,fog:false}),x,y,z);m.rotation.y=ry;return{m,g,w:c.width,h:c.height,paint(f){g.fillStyle="#000802";g.fillRect(0,0,c.width,c.height);g.strokeStyle="rgba(57,255,136,.5)";g.lineWidth=3;g.strokeRect(2,2,c.width-4,c.height-4);f(g,c.width,c.height);t.needsUpdate=true;}};}
 // A marker you can walk up to or click. It opens a short pop-up about one thing in the room.
 spot(x,z,title,html,y=1.15){const g=new THREE.Group(),r=new THREE.Mesh(new THREE.TorusGeometry(.2,.028,8,28),basic(AMBER)),b=new THREE.Mesh(new THREE.SphereGeometry(.34,8,6),basic(0,{visible:false}));
  const q=this.text(.4,.4,[["?",36,css.a]],0,0,0,0,{clear:true,center:true,both:true});g.add(r,b,q);const p=new THREE.Mesh(new THREE.CylinderGeometry(.018,.018,y-.2,6),basic(0x7a5f22));p.position.y=-(y+.2)/2+0;g.add(p);
  this.add(g,null,x,y,z);const s={x,z,g,title,open:()=>openNote(title,html)};this.spots.push(s);b.userData.f=s.open;this.clicks.push(b);return s;}
 // A doorway. to: room id. Walking into it changes room.
 door(x,z,ry,name,to,o={}){const g=new THREE.Group(),col=o.color||GREEN,W=2.3,Hh=3.1;for(const[w,h,a,b]of[[.12,Hh,-W/2,Hh/2],[.12,Hh,W/2,Hh/2],[W+.12,.12,0,Hh]]){const m=new THREE.Mesh(new THREE.BoxGeometry(w,h,.14),basic(col));m.position.set(a,b,0);g.add(m);}
  const s=new THREE.Mesh(new THREE.PlaneGeometry(W,Hh),basic(col,{transparent:true,opacity:.16}));s.position.set(0,Hh/2,.02);g.add(s);g.rotation.y=ry;this.add(g,null,x,0,z);
  const f=()=>go(to);this.click(s,f);const n=new THREE.Vector3(Math.sin(ry),0,Math.cos(ry));const t=this.text(o.tw||3.4,o.th||.62,[[name,o.size||40,css.w],...(o.sub?[[o.sub,30,css.d]]:[])],x+n.x*.1,o.ty||Hh+.55,z+n.z*.1,ry,{clear:true,center:true,gap:4});this.click(t,f);this.doors.push({x,z,n,to,W,glow:s});return g;}
 // A glowing surface over a w-by-w patch whose height follows n-by-n values. Positive values take col, negative ones violet.
 surface(n,w,x,y,z,col,h){const v=new Float32Array(n*n),t=new THREE.DataTexture(v,n,n,THREE.RedFormat,THREE.FloatType),g=new THREE.PlaneGeometry(w,w,n-1,n-1),uv=g.attributes.uv,q=new THREE.Color(col);for(let r=0;r<n;r++)for(let c=0;c<n;c++)uv.setXY(r*n+c,(c+.5)/n,(r+.5)/n);g.rotateX(-Math.PI/2);
  const m=this.add(g,new THREE.ShaderMaterial({side:THREE.DoubleSide,uniforms:{t:{value:t},h:{value:h},k:{value:[q.r,q.g,q.b]},n:{value:n}},vertexShader:`uniform sampler2D t;uniform float h;varying float d;varying vec2 u;void main(){d=texture2D(t,uv).r;u=uv;gl_Position=projectionMatrix*modelViewMatrix*vec4(position.x,position.y+h*d,position.z,1.);}`,
   fragmentShader:`uniform vec3 k;uniform float n;varying float d;varying vec2 u;float ln(float v){float f=abs(fract(v-.5)-.5)/fwidth(v);return 1.-min(f/1.1,1.);}void main(){float g=max(ln(u.x*n/4.),ln(u.y*n/4.));float a=clamp(abs(d)*4.5,0.,1.);vec3 c=d>=0.?k:vec3(.72,.5,1.);gl_FragColor=vec4(vec3(0.,.03,.012)+c*(a*.8+g*(.1+.35*a)),1.);}`}),x,y,z);m.frustumCulled=false;this.textures.push(t);t.needsUpdate=true;return{m,v,show(){t.needsUpdate=true;}};}
 line(n,color,o={}){const p=new Float32Array(n*3),g=new THREE.BufferGeometry();g.setAttribute("position",new THREE.BufferAttribute(p,3));const l=new THREE.Line(g,new THREE.LineBasicMaterial({color,...o}));l.frustumCulled=false;this.scene.add(l);return{l,p,draw(k){g.attributes.position.needsUpdate=true;if(k!==undefined)g.setDrawRange(0,k);}};}
 worker(url,on){const w=new Worker(url,{type:"module"});this.workers.add(w);w.onmessage=e=>{if(ctx===this)on(e.data,w);};w.onerror=()=>this.state("The simulation could not start in this browser.");w.stop=()=>{w.terminate();this.workers.delete(w);};return w;}
 later(f,ms){const t=setTimeout(()=>{this.timers.delete(t);f();},ms);this.timers.add(t);return()=>{clearTimeout(t);this.timers.delete(t);};}
 state(t){if(ctx===this)$("state").textContent=t;}
 say(t){$("say").textContent=t;}
 // Controls. slider returns a function giving the current value; readouts are set by name.
 slider(id,label,lo,hi,{min=0,max=100,step=1,value=50,show=v=>v,on=()=>{}}={}){const d=document.createElement("div"),keep=saved?.[id];d.innerHTML=`<label for="c-${id}">${label} <output id="o-${id}"></output></label><input id="c-${id}" type="range" min="${min}" max="${max}" step="${step}"><div class="ends"><span>${lo}</span><span>${hi}</span></div>`;
  $("sliders").append(d);const i=d.querySelector("input"),o=d.querySelector("output");i.value=keep??value;const f=()=>{const t=String(show(+i.value));o.textContent=t;i.setAttribute("aria-valuetext",t);};f();let undo;i.addEventListener("input",()=>{f();undo?.();undo=this.later(on,180);});return Object.assign(()=>+i.value,{set(v){i.value=v;f();}});}
 button(label,f,o={}){const b=document.createElement("button");b.textContent=label;b.onclick=()=>f(b);if(o.pressed!==undefined)b.setAttribute("aria-pressed",o.pressed);$("acts").append(b);return b;}
 choose(items,f,start=0){const bs=items.map((t,i)=>this.button(t,()=>{bs.forEach((b,j)=>b.setAttribute("aria-pressed",j===i));f(i);},{pressed:i===start}));return bs;}
 read(id,label,cls=""){const s=document.createElement("span");s.className=cls;s.innerHTML=`${label} <b>–</b>`;$("say").before(s);const b=s.lastChild;return v=>{if(b.textContent!==v)b.textContent=v;};}
 figure(html){$("link").innerHTML=html;$("link").hidden=false;return $("link");}
 dispose(){for(const w of this.workers)w.terminate();for(const t of this.timers)clearTimeout(t);this.gone=true;for(const t of this.textures)t.dispose();this.quit?.();this.scene.traverse(o=>{o.geometry?.dispose();for(const m of[o.material].flat())if(m){m.map?.dispose();m.dispose();}});}
}

// ---- pop-ups -----------------------------------------------------------------------
const info=$("info"),body=$("ibody");let saved=null;
const show=h=>{body.innerHTML=h;info.scrollTop=0;keys.clear();if(!info.open)info.showModal();};
export const openInfo=()=>{if(room)show(room.info);};
export const openNote=(t,h)=>show(`<h2 id="ih" tabindex="-1" autofocus>${t}</h2>${h}`);
$("shut").onclick=()=>info.close();info.addEventListener("click",e=>{if(e.target===info)info.close();});
$("about").onclick=openInfo;$("water").onclick=()=>{drunk.water();$("say").textContent="A big glass of water. Better.";};

// ---- entering a room -----------------------------------------------------------------
export function enter(def,data){room?.leave?.();ctx?.dispose();saved=data?.controls||null;info.close();
 for(const i of["sliders","acts"])$(i).textContent="";for(const s of[...$("read").children])if(s.id!=="say")s.remove();$("say").textContent="";$("link").hidden=true;$("near").hidden=true;near=null;auto=false;
 room={...def};ctx=new Room(def);$("title").textContent=def.name;document.title=((def.name==="Entrance hall"?"The lab":def.name)+$("title").dataset.site).replace("The lab // The lab","The lab");$("state").textContent=def.label;$("hint").textContent=def.hint;$("hint").style.opacity=1;moved=false;
 Object.assign(me,{x:0,z:5.2,yaw:0,pitch:-.06},def.start,data?.me);room.update=def.build(ctx)||(()=>{});room.leave=def.leave;
 if(def.tour!==false){const b=ctx.button("Walk for me",()=>setAuto(!auto,b),{pressed:false});b.id="play";$("acts").prepend(b);}
 $("dock").hidden=!$("sliders").children.length&&!$("acts").children.length;$("sliders").hidden=!$("sliders").children.length;$("dock").classList.toggle("many",$("acts").children.length>5||!$("sliders").children.length);$("read").hidden=$("read").children.length<2;
 $("hall").hidden=def.name==="Entrance hall";size();gl.compile(ctx.scene,cam);t0=performance.now();}
// Close the current room and leave the page to something else (the kart game). enter() starts the lab again.
export function rest(name){room?.leave?.();ctx?.dispose();ctx=room=null;info.close();keys.clear();ptr.clear();stick={x:0,y:0};$("stick").style.display="none";near=null;auto=false;$("dock").hidden=$("near").hidden=$("link").hidden=$("water").hidden=true;$("hint").style.opacity=0;$("say").textContent="";document.title=name+$("title").dataset.site;}
function setAuto(v){auto=v;const b=$("play");if(b){b.setAttribute("aria-pressed",v);b.textContent=v?"Stop walking":"Walk for me";}if(v){me.yaw=0;me.pitch=-.06;if(me.z<ctx.bounds.z0+3){me.z=room.start?.z??5.2;me.x=room.start?.x??0;}did();}}
export const snapshot=()=>({controls:Object.fromEntries([...document.querySelectorAll("#sliders input")].map(i=>[i.id.slice(2),+i.value])),me:{...me}});

// ---- walking ------------------------------------------------------------------------
const did=()=>{if(!moved){moved=true;setTimeout(()=>$("hint").style.opacity=0,1500);}};
const WALK=["KeyW","KeyA","KeyS","KeyD","ArrowUp","ArrowDown","ArrowLeft","ArrowRight","KeyQ","KeyE"];
addEventListener("keydown",e=>{if(info.open||ctx?.still||e.target.tagName==="INPUT"||e.ctrlKey||e.metaKey||e.altKey)return;if(e.code==="KeyF"&&near){near.open();e.preventDefault();return;}if(!WALK.includes(e.code))return;keys.add(e.code);e.preventDefault();setAuto(false);did();});
addEventListener("keyup",e=>keys.delete(e.code));addEventListener("blur",()=>keys.clear());
$("near").onclick=()=>near?.open();
view.addEventListener("pointerdown",e=>{view.setPointerCapture(e.pointerId);view.focus({preventScroll:true});const walk=e.pointerType==="touch"&&e.clientX<innerWidth*.45&&![...ptr.values()].some(p=>p.walk);
 ptr.set(e.pointerId,{x:e.clientX,y:e.clientY,sx:e.clientX,sy:e.clientY,walk});if(walk)$("stick").style.cssText=`display:block;left:${e.clientX-52}px;top:${e.clientY-52}px`;});
view.addEventListener("pointermove",e=>{const p=ptr.get(e.pointerId);if(!p)return;
 if(p.walk){let dx=(e.clientX-p.sx)/46,dy=(e.clientY-p.sy)/46;const r=Math.max(1,Math.hypot(dx,dy));if(Math.hypot(dx,dy)>.15){stick={x:dx/r,y:dy/r};setAuto(false);did();}$("stick").firstElementChild.style.transform=`translate(${dx/r*36}px,${dy/r*36}px)`;}
 else{me.yaw+=(e.clientX-p.x)*.0042;me.pitch=clamp(me.pitch+(e.clientY-p.y)*.0042,-1.35,1.1);}p.x=e.clientX;p.y=e.clientY;});
const lift=e=>{const p=ptr.get(e.pointerId);if(!p)return;ptr.delete(e.pointerId);if(p.walk){stick={x:0,y:0};$("stick").style.display="none";$("stick").firstElementChild.style.transform="";}
 if(e.type==="pointerup"&&Math.hypot(e.clientX-p.sx,e.clientY-p.sy)<7){ray.setFromCamera(new THREE.Vector2(e.clientX/innerWidth*2-1,1-e.clientY/innerHeight*2),cam);const h=ray.intersectObjects(ctx.clicks,false)[0];h?.object.userData.f(h);}};
view.addEventListener("pointerup",lift);view.addEventListener("pointercancel",lift);

function size(){const w=innerWidth,h=innerHeight;gl.setPixelRatio(Math.min(devicePixelRatio,1.75)*sharp);gl.setSize(w,h,false);cam.aspect=w/h;
 cam.fov=clamp(2*Math.atan(Math.tan(.6)/cam.aspect)*180/Math.PI,62,88);const d=!$("talk").hidden?h*.46:$("dock").hidden?0:$("dock").offsetHeight;cam.setViewOffset(w,h,0,Math.round(d*.42),w,h);cam.updateProjectionMatrix();document.body.style.setProperty("--dock",d+"px");}
addEventListener("resize",size);new ResizeObserver(size).observe($("dock"));
// the view makes the same room for the conversation whatever its height, so it does not jump from line to line
{let was=true;new ResizeObserver(()=>{if(was!==$("talk").hidden){was=!was;size();}}).observe($("talk"));}
let then=performance.now();
function tick(now){requestAnimationFrame(tick);if(!ctx)return;const dt=Math.min(.05,(now-then)/1000);slow=now-then>30&&now-then<200?slow+1:Math.max(0,slow-2);if(slow>40&&sharp>.5){sharp*=.8;slow=0;size();}then=now;
 const k=c=>keys.has(c)?1:0,B=ctx.bounds;me.yaw+=(k("KeyQ")+k("ArrowLeft")-k("KeyE")-k("ArrowRight"))*1.7*dt;
 if(ctx.still)keys.clear();let f=k("KeyW")+k("ArrowUp")-k("KeyS")-k("ArrowDown")-stick.y,s=k("KeyD")-k("KeyA")+stick.x;const r=Math.max(1,Math.hypot(f,s));f*=4.6*dt/r;s*=4.6*dt/r;if(ctx.still)f=s=0;[f,s]=stagger(f,s);
 if(auto){const a=room.walk?room.walk(me,dt):null;if(a){me.x=a.x;me.z=a.z;if(a.yaw!==undefined)me.yaw=a.yaw;if(a.end)setAuto(false);}else{me.z-=2.2*dt;if(me.z<B.z0+(room.stop??6))setAuto(false);}}
 let nx=me.x+s*Math.cos(me.yaw)-f*Math.sin(me.yaw),nz=me.z-f*Math.cos(me.yaw)-s*Math.sin(me.yaw);
 for(const o of ctx.solids){const dx=nx-o.x,dz=nz-o.z,d=Math.hypot(dx,dz);if(d<o.r&&d>1e-6){nx=o.x+dx/d*o.r;nz=o.z+dz/d*o.r;}}
 me.x=clamp(nx,-B.x,B.x);me.z=clamp(nz,B.z0,B.z1);
 cam.position.set(me.x,1.7+(!calm&&(f||s||auto)?Math.sin(now*.009)*.025:0),me.z);cam.rotation.set(me.pitch,me.yaw,0);sway(cam,dt,room.name==="Entrance hall");$("water").hidden=drunk.n<.2;const zoom=ctx.zoom||1;if(Math.abs(cam.zoom-zoom)>1e-4){cam.zoom=zoom;cam.updateProjectionMatrix();}
 // doors: step through; ignore them for the first moment so a new room never bounces you back
 if(now-t0>900&&(f||s))for(const d of ctx.doors){const dx=me.x-d.x,dz=me.z-d.z,a=dx*d.n.x+dz*d.n.z,b=Math.abs(dx*d.n.z-dz*d.n.x);if(a<.85&&a>-.6&&b<d.W/2-.1){go(d.to);return;}}
 let best=null,bd=2.4;for(const q of ctx.spots){const d=Math.hypot(me.x-q.x,me.z-q.z);if(!calm)q.g.rotation.y=Math.atan2(me.x-q.x,me.z-q.z);if(d<bd){bd=d;best=q;}}
 if(best!==near){near=best;$("near").hidden=!near||!!ctx.still;if(near)$("nearname").textContent=near.title;}
 room.update(dt,now/1000,me);paint(gl,ctx.scene,cam);}
requestAnimationFrame(tick);
export const debug={get ctx(){return ctx},get room(){return room},me,gl,cam};

// ---- chart helper for the wall screens -------------------------------------------------
export function axes(g,W,H,{x:[x0,x1],y:[y0,y1],title,xl,yl,xt=[],yt=[],pad=[84,58,30,74],fx=v=>v,fy=v=>v}){const[l,t,r,b]=pad,X=v=>l+(v-x0)/(x1-x0)*(W-l-r),Y=v=>H-b-(v-y0)/(y1-y0)*(H-t-b);
 g.textBaseline="alphabetic";g.fillStyle=css.w;g.font=`700 30px ${FONT}`;g.textAlign="left";if(title)g.fillText(title,l-50,38);g.font=`24px ${FONT}`;g.fillStyle=css.d;g.strokeStyle="rgba(138,199,157,.22)";g.lineWidth=1.5;
 g.textAlign="center";for(const v of xt){g.beginPath();g.moveTo(X(v),t);g.lineTo(X(v),H-b);g.stroke();g.fillText(fx(v),X(v),H-b+28);}g.textAlign="right";for(const v of yt){g.beginPath();g.moveTo(l,Y(v));g.lineTo(W-r,Y(v));g.stroke();g.fillText(fy(v),l-10,Y(v)+8);}
 g.textAlign="center";if(xl)g.fillText(xl,(l+W-r)/2,H-12);if(yl){g.textAlign="right";g.fillText(yl,W-r,38);}g.textAlign="left";
 const plot=(xs,ys,col,w=3,dash=[])=>{g.save();g.beginPath();g.rect(l,t,W-l-r,H-t-b);g.clip();g.beginPath();g.strokeStyle=col;g.lineWidth=w;g.setLineDash(dash);let on=false;for(let i=0;i<xs.length;i++){if(!isFinite(ys[i])){on=false;continue;}on?g.lineTo(X(xs[i]),Y(ys[i])):g.moveTo(X(xs[i]),Y(ys[i]));on=true;}g.stroke();g.restore();};
 const key=(items,x=l+16,y=t+26)=>{g.textAlign="left";g.font=`24px ${FONT}`;for(const[n,c]of items){g.fillStyle=c;g.fillRect(x,y-14,26,6);g.fillStyle=css.w;g.fillText(n,x+38,y-3);y+=31;}};
 return{X,Y,plot,key};}
