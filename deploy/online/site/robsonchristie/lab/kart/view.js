// Minkowski Kart, light browser version. Copyright (C) 2026 Robson Christie.
// SPDX-License-Identifier: GPL-3.0-or-later. See LICENSE.txt and COPYING.
import*as THREE from"three";
import*as S from"./shaders.js";
import{R,HALF,TAU,LAP,START,RAMP,PADS,frame,ground,skyPlace,MOBIUS}from"./track.js";
import{DRIVERS,DRIFT1,DRIFT2}from"./sim.js";
import{Powers}from"./powers-view.js";
const V=THREE.Vector3,SCALE=1.45,clamp=(x,a,b)=>x<a?a:x>b?b:x;
export const COLORS=["#ff5b5b","#ffd166","#7cf29a","#c9a6ff"];

const col=h=>{const n=parseInt(h.slice(1),16);return new V((n>>16)/255,(n>>8&255)/255,(n&255)/255);};
// Looking back near c, all behind you is magnified so much that the road stands like a wall. Above this part of c the view back stays as it is there.
const BACK=.6;
export class View{
 constructor(canvas,{calm=false,low=false,track=MOBIUS}={}){
  this.calm=calm;this.low=low;this.gl=new THREE.WebGLRenderer({canvas,antialias:(globalThis.devicePixelRatio||1)<2,powerPreference:"high-performance"});
  this.gl.setClearColor(0);this.gl.info.autoReset=true;this.gl.outputColorSpace=THREE.LinearSRGBColorSpace;   // the shaders already work in display colours
  this.scene=new THREE.Scene();this.cam=new THREE.PerspectiveCamera(62,1,.12,5000);this.cam.matrixAutoUpdate=true;this.trash=[];this.bin=this.trash;this.quality=1;this.camS={U:null};this.mode=0;this.back=false;this.beta=new V;
  this.u={uBeta:{value:new V},uObs:{value:new V},uC:{value:18},uRel:{value:0},uBack:{value:0},uDop:{value:0},uCalm:{value:0},uTime:{value:0},uCat:{value:0},uFace:{value:null},uPix:{value:1},uSun:{value:new THREE.Vector4},uWave:{value:[0,1,2].map(()=>new THREE.Vector4)},uWaveK:{value:[1,1,1]}};
  this.dop=0;this.beta=new V;this.build();this.pow=new Powers(this);this.u.uFace.value=this.pow.face;this.setTrack(track);}
 mat(s,own={},o={}){const m=new THREE.ShaderMaterial({vertexShader:s.vs,fragmentShader:s.fs,uniforms:{...this.u,...own},...o});this.bin.push(m);return m;}
 add(g,m,parent=this.scene){const x=new THREE.Mesh(g,m);x.frustumCulled=false;this.bin.push(g);parent.add(x);return x;}
 // grid of (a, b) -> {p, n, uv}
 grid(na,nb,f){const P=[],N=[],T=[],I=[];for(let i=0;i<=na;i++)for(let j=0;j<=nb;j++){const q=f(i/na,j/nb,i,j);P.push(...q.p);N.push(...q.n);T.push(...q.uv);}
  for(let i=0;i<na;i++)for(let j=0;j<nb;j++){const a=i*(nb+1)+j,b=a+nb+1;I.push(a,b,b+1,a,b+1,a+1);}return{P,N,T,I};}
 geo(...parts){const P=[],N=[],T=[],I=[];let n=0;for(const q of parts){for(const x of q.P)P.push(x);for(const x of q.N)N.push(x);for(const x of q.T)T.push(x);for(const i of q.I)I.push(i+n);n+=q.P.length/3;}
  const g=new THREE.BufferGeometry();g.setAttribute("position",new THREE.Float32BufferAttribute(P,3));g.setAttribute("normal",new THREE.Float32BufferAttribute(N,3));g.setAttribute("aUV",new THREE.Float32BufferAttribute(T,2));g.setIndex(I);return g;}
 build(){const D=THREE.DoubleSide;this.space=new THREE.Group;this.scene.add(this.space);
  // the sky comes after all solid things, so that only the part of it that can be seen is drawn; then the stars
  const sk=this.add(new THREE.SphereGeometry(1,24,16),this.mat(S.sky,{uHaze:{value:this.haze()}},{side:THREE.BackSide,depthWrite:false}),this.space);sk.renderOrder=10;
  {const n=3200,p=new Float32Array(n*3),c=new Float32Array(n*3),z=new Float32Array(n);let s=5;const r=()=>(s=s*16807%2147483647)/2147483647,ax=new V(.35,.86,-.36).normalize(),v=new V;
   for(let i=0;i<n;i++){do{v.set(r()*2-1,r()*2-1,r()*2-1);}while(v.lengthSq()>1||v.lengthSq()<.01);v.normalize();if(i%2){v.addScaledVector(ax,-v.dot(ax)*(.65+.3*r())).normalize();}v.toArray(p,i*3);const b=.28+.9*r()**4,t=r();c[i*3]=b*(.75+.35*t);c[i*3+1]=b*(.82+.12*(1-t));c[i*3+2]=b*(1.08-.38*t);z[i]=1.7+3.2*r()**7;}
   const g=new THREE.BufferGeometry();g.setAttribute("position",new THREE.BufferAttribute(p,3));g.setAttribute("aCol",new THREE.BufferAttribute(c,3));g.setAttribute("aSize",new THREE.BufferAttribute(z,1));const m=new THREE.Points(g,this.mat(S.stars,{},{transparent:true,blending:THREE.AdditiveBlending,depthWrite:false}));m.frustumCulled=false;m.renderOrder=-9;this.trash.push(g);this.space.add(m);}
  // sparks
  this.nDust=140;{const g=new THREE.BufferGeometry(),p=new Float32Array(this.nDust*3);this.dc=new Float32Array(this.nDust*4);this.dz=new Float32Array(this.nDust);this.dv=new Float32Array(this.nDust*5);this.dn=0;g.setAttribute("position",new THREE.BufferAttribute(p,3));g.setAttribute("aCol",new THREE.BufferAttribute(this.dc,4));g.setAttribute("aSize",new THREE.BufferAttribute(this.dz,1));this.dust=new THREE.Points(g,this.mat(S.dust,{},{transparent:true,blending:THREE.AdditiveBlending,depthWrite:false}));this.dust.frustumCulled=false;this.dust.renderOrder=6;this.trash.push(g);this.scene.add(this.dust);}
  this.bubble=this.add(new THREE.SphereGeometry(1.75,28,18),this.mat(S.shell,{uA:{value:0}},{transparent:true,blending:THREE.AdditiveBlending,depthWrite:false,side:D}));this.bubble.renderOrder=7;
  this.karts=[];const shadow=this.geo(this.grid(2,2,(a,b)=>({p:[(b-.5)*2,0,(a-.5)*2.5],n:[0,1,0],uv:[a,b]}))),fire=this.geo(...[-.24,.24].map(x=>this.grid(4,8,(a,b)=>{const q=b*TAU,r=.095*(1-a)*(1+a*1.2);return{p:[x+Math.cos(q)*r,.3+Math.sin(q)*r,-.66-a*.7],n:[0,0,1],uv:[b,a]};})));
  this.trash.push(shadow,fire);
  // one for each kart, and more for further images of the same kart and for anti-karts
  this.imgs=[];for(let i=0;i<11;i++){const g=new THREE.Group;this.scene.add(g);const vel={value:new V},part={value:1},mineU={value:0},own={uVel:vel,uPart:part,uMine:mineU,uTint:{value:col(COLORS[i]||"#ffffff")},uGlow:{value:0},uHeat:{value:0},uAnti:{value:0},uUp:{value:new V(0,1,0)},uSteer:{value:0},uCheer:{value:0},uRoll:{value:[0,0,0,0]},uPivot:{value:[0,1,2,3].map(()=>new V)},uK:{value:new V(1,1,1)},uMap:{value:null}};
   const s=this.add(shadow,this.mat(S.shade,{uVel:vel,uPart:part,uMine:mineU,uA:{value:1}},{transparent:true,depthWrite:false,polygonOffset:true,polygonOffsetFactor:-2,polygonOffsetUnits:-2}));s.renderOrder=1;
   const f=this.add(fire,this.mat(S.flame,{uVel:vel,uPart:part,uMine:mineU,uTint:{value:new V(1,.5,.15)},uA:{value:0}},{transparent:true,blending:THREE.AdditiveBlending,depthWrite:false,side:D}),g);f.renderOrder=5;f.visible=false;const bub=this.add(this.bubble.geometry,this.mat(S.shell,{uA:{value:1}},{transparent:true,blending:THREE.AdditiveBlending,depthWrite:false,side:D}));bub.renderOrder=7;bub.visible=false;
   this.karts.push({g,own,bub,torn:0,shadow:s,fire:f,body:null,roll:0,seen:{},steer:0,flame:0});}
 }
 /** The haze of the sky, drawn once into the six sides of a cube. */
 haze(){const x=this.gl.extensions,t=new THREE.WebGLCubeRenderTarget(512,{type:x.has("EXT_color_buffer_float")||x.has("EXT_color_buffer_half_float")?THREE.HalfFloatType:THREE.UnsignedByteType,generateMipmaps:false,depthBuffer:false});this.trash.push(t);
  const side=new THREE.Matrix3,g=new THREE.BufferGeometry().setAttribute("position",new THREE.BufferAttribute(new Float32Array([-1,-1,0,3,-1,0,-1,3,0]),3)),m=new THREE.ShaderMaterial({vertexShader:S.haze.vs,fragmentShader:S.haze.fs,uniforms:{uSide:{value:side}},depthTest:false,depthWrite:false}),q=new THREE.Mesh(g,m),s=new THREE.Scene;q.frustumCulled=false;s.add(q);
  // rows: x, y, z of the direction, from the place (s, t) on the side, as WebGL lays out a cube
  [[0,0,1,0,-1,0,-1,0,0],[0,0,-1,0,-1,0,1,0,0],[1,0,0,0,0,1,0,1,0],[1,0,0,0,0,-1,0,-1,0],[1,0,0,0,-1,0,0,0,1],[-1,0,0,0,-1,0,0,0,-1]].forEach((r,i)=>{side.set(...r);this.gl.setRenderTarget(t,i);this.gl.render(s,this.cam);});this.gl.setRenderTarget(null);g.dispose();m.dispose();return t.texture;}
 /** Takes away the scenery of the last track and builds the next one. A track may bring its own: scene(view) adds meshes to view.world with
  * view.grid, geo, mat and add (all of it is released with the track). Without one it is the strip in space. */
 setTrack(T){if(this.track===T)return;this.track=T;if(this.world){this.scene.remove(this.world);this.world.clear();for(const t of this.worldBin)t.dispose?.();}
  this.world=new THREE.Group;this.scene.add(this.world);this.camS.U=null;this.camS.fov=undefined;const W=this.world;this.bin=this.worldBin=[];this.space.visible=!T.scene;this.onFrame=null;const sun=T.look?.sun;this.u.uSun.value.set(...(sun||[0,0,0]),sun?1:0);
  if(T.scene)T.scene(this);else this.strip(W);
  // things to pick up
  const cube=new THREE.BoxGeometry(1.5,1.5,1.5);cube.setAttribute("aUV",cube.attributes.uv);const inst=(g,n,color,box=0)=>{const c=new Float32Array(n*3);for(let i=0;i<n;i++)color(i).toArray(c,i*3);g.setAttribute("aCol",new THREE.InstancedBufferAttribute(c,3));const m=new THREE.InstancedMesh(g,this.mat(S.thing,{uBox:{value:box}}),n);m.frustumCulled=false;this.bin.push(g,m);W.add(m);return m;};
  this.boxes=inst(cube,T.BOXES.length,()=>new V(1,.72,.2),1);const can=new THREE.OctahedronGeometry(.72,1);can.setAttribute("aUV",can.attributes.uv);this.cans=inst(can,T.NITRO.length,i=>T.NITRO[i].big?new V(1,.35,.85):new V(.3,.9,1));
  this.bin=this.trash;
  // the middle and the size of the track, for the camera of the menu
  const lo=[1e9,1e9,1e9],hi=[-1e9,-1e9,-1e9];for(let i=0;i<64;i++)T.frame(T.START+T.LAP*i/64,0,0).p.forEach((x,k)=>{lo[k]=Math.min(lo[k],x);hi[k]=Math.max(hi[k],x);});this.mid=lo.map((x,k)=>(x+hi[k])/2);this.span=Math.max(hi[0]-lo[0],hi[2]-lo[2])/2;}
 strip(W){const D=THREE.DoubleSide,at=(U,v,h=0)=>{const f=frame(U,v,h);return{p:[...f.p],n:[...f.n],s:[...f.s],t:[...f.t]};};
  // the strip: one surface with one side, drawn once and seen from both
  this.add(this.geo(this.grid(900,20,(a,b)=>{const v=HALF*(b*2-1),f=at(a*TAU,v);return{...f,uv:[a*TAU,v]};})),this.mat(S.road,{},{side:D}),W);
  const both=(half,g)=>[0,1].map(k=>g(k*TAU));
  this.add(this.geo(...both(0,o=>this.grid(44,22,(a,b)=>{const U=RAMP.from+RAMP.span*a,v=RAMP.half*(b*2-1),f=at(U+o,v,ground(U,v)+.02);return{...f,uv:[a,b*2-1]};})),
   ...both(0,o=>this.grid(1,8,(a,b)=>{const U=RAMP.from+RAMP.span,v=RAMP.half*(b*2-1),f=at(U+o,v,a*ground(U-1e-6,v));return{p:f.p,n:f.t,uv:[.3,0]};}))),this.mat(S.ramp,{},{side:D}),W);
  this.add(this.geo(...PADS.map(p=>this.grid(6,4,(a,b)=>{const U=p.U+(a-.5)*p.len/R,v=p.v+(b-.5)*p.wide,f=at(U,v,ground(U,v)+.09);return{...f,uv:[a,b*2-1]};}))),this.mat(S.pad,{},{side:D}),W);
  // rails and see-through walls: four edges, as U runs over both sides
  const N=720,tube=[[.94,.18],[.94,.52],[.5,.52],[.5,.18]];
  this.add(this.geo(...[1,-1].map(e=>this.grid(N,4,(a,b,i,j)=>{const U=a*LAP,f=at(U,e*HALF),q=tube[j%4],n=[(j%4<2?1:-1),(j%4===1||j%4===2)?1:-1];return{p:f.p.map((x,k)=>x+f.n[k]*q[0]*1.05+f.s[k]*e*(q[1]+.0)),n:f.n.map((x,k)=>(x*n[0]+f.s[k]*e*n[1])*.7),uv:[U,b]};}))),this.mat(S.rail,{},{side:D}),W);
  const wall=this.add(this.geo(...[1,-1].map(e=>this.grid(N,2,(a,b,i,j)=>{const U=a*LAP,f=at(U,e*HALF),q=[[.28,.58,0],[2.1,.84,.78],[2.4,.5,1]][j];return{p:f.p.map((x,k)=>x+f.n[k]*q[0]+f.s[k]*e*q[1]),n:f.s.map(x=>-x*e),uv:[U,q[2]]};}))),this.mat(S.wall,{},{side:D,transparent:true,depthWrite:false}),W);wall.renderOrder=3;
  // start gate: a ring round the strip, for both sides
  {const c=at(START,0),dir=a=>c.s.map((x,k)=>x*Math.cos(a)+c.n[k]*Math.sin(a)),parts=[this.grid(72,8,(a,b)=>{const r=dir(a*TAU),n=r.map((x,k)=>x*Math.cos(b*TAU)+c.t[k]*Math.sin(b*TAU));return{p:c.p.map((x,k)=>x+r[k]*9.6+n[k]*.5),n,uv:[a,b]};})];
   this.add(this.geo(...parts),this.mat(S.gate,{},{side:D}),W);}
  // sun in the middle of the ring
  this.add(new THREE.SphereGeometry(16.5,48,32),this.mat(S.sun),W);const cor=this.add(new THREE.PlaneGeometry(2,2),this.mat(S.corona,{uAt:{value:new V},uSize:{value:58}},{transparent:true,blending:THREE.AdditiveBlending,depthWrite:false}),W);cor.renderOrder=1;
  // planets and the black hole where the full game has them
  const ball=new THREE.SphereGeometry(1,40,26),P=[["mercury",2,13,0,"#6d655e","#b7aa9b"],["venus",2.8,14,1,"#c8923f","#f3dba0"],["earth",3,15,3,"#1b50a8","#ffffff"],["mars",2.5,14,2,"#9d3d1c","#e08a4e"],["jupiter",9,21,4,"#b5794b","#f0dcb8"],["saturn",6,22,5,"#c9a263","#f1dda6"],["uranus",6,18,6,"#78c9d1","#b6eef0"],["neptune",6,19,7,"#2446b8","#6aa0ff"]];
  this.bin.push(ball);
  P.forEach(([id,r,lift,k,a,b],i)=>{const m=new THREE.Mesh(ball,this.mat(S.planet,{uKind:{value:k},uA1:{value:col(a)},uB1:{value:col(b)}}));m.frustumCulled=false;m.position.fromArray(skyPlace(i,lift));m.scale.setScalar(id==="saturn"?r*.5:r);m.rotation.set(.2+i*.13,0,.25);W.add(m);
   if(id==="saturn"){const g=this.add(this.geo(this.grid(72,3,(a,b)=>{const q=a*TAU,s=3.7+b*3.4;return{p:[Math.cos(q)*s,0,Math.sin(q)*s],n:[0,1,0],uv:[a,b]};})),this.mat(S.rings,{},{side:D,transparent:true,depthWrite:false}),W);g.position.copy(m.position);g.rotation.set(.45,0,.3);g.renderOrder=2;}});
  {const at=new V().fromArray(skyPlace(8,19)),g=this.add(this.geo(this.grid(96,5,(a,b)=>{const q=a*TAU,s=5.5+b*6.5;return{p:[Math.cos(q)*s,0,Math.sin(q)*s],n:[0,1,0],uv:[a,b]};})),this.mat(S.disc,{},{side:D,transparent:true,depthWrite:false}),W);g.position.copy(at);g.renderOrder=2;
   for(const core of[1,0]){const h=this.add(new THREE.PlaneGeometry(2,2),this.mat(S.hole,{uAt:{value:at},uSize:{value:4*3.2},uCore:{value:core}},core?{}:{transparent:true,depthWrite:false}),W);h.renderOrder=core?0:2.5;}}}
 /** Kart models of the full game, made small by a script. If one cannot be loaded a plain box takes its place. */
 async load(signal,tick=()=>{}){this.models=await Promise.all(DRIVERS.map(async d=>{let g=null,h,tex;try{
   const [b,t]=await Promise.all([fetch(new URL(`./assets/${d.id}.bin`,import.meta.url),{signal}).then(r=>{if(!r.ok)throw Error(r.status);return r.arrayBuffer();}),fetch(new URL(`./assets/${d.id}.webp`,import.meta.url),{signal}).then(r=>{if(!r.ok)throw Error(r.status);return r.blob();}).then(b=>createImageBitmap(b))]);
   const L=new DataView(b).getUint32(0,true);h=JSON.parse(new TextDecoder().decode(new Uint8Array(b,4,L)));let o=4+L;const n=h.n,take=(T,k,m,norm)=>{const a=new T(b,o,n*k);o+=a.byteLength;return new THREE.BufferAttribute(a,k,norm);};
   g=new THREE.BufferGeometry();const raw=take(Int16Array,4,0,false);// xyz normalised, w is the wheel number
   const p=new Float32Array(n*4);for(let i=0;i<n;i++){for(let k=0;k<3;k++)p[i*4+k]=raw.array[i*4+k]/32767;p[i*4+3]=raw.array[i*4+3];}
   g.setAttribute("aPos",new THREE.BufferAttribute(p,4));g.setAttribute("aNor",take(Int8Array,4,0,true));g.setAttribute("aUV",take(Uint16Array,2,0,true));g.setAttribute("aL",take(Int8Array,4,0,true));g.setAttribute("aR",take(Int8Array,4,0,true));g.setAttribute("aWin",take(Int16Array,4,0,true));g.setIndex(new THREE.BufferAttribute(new Uint16Array(b,o,h.i),1));
   tex=new THREE.Texture(t);tex.flipY=false;tex.anisotropy=4;tex.needsUpdate=true;
  }catch(e){if(signal?.aborted)throw e;console.warn("kart model",d.id,"not loaded, using a plain one",e);const q=new THREE.BoxGeometry(.8,.45,1.4).translate(0,.35,0);g=new THREE.BufferGeometry();const n=q.attributes.position.count,a=new Float32Array(n*4);for(let i=0;i<n;i++)a.set([q.attributes.position.getX(i),q.attributes.position.getY(i),q.attributes.position.getZ(i),0],i*4);g.setAttribute("aPos",new THREE.BufferAttribute(a,4));g.setAttribute("aNor",q.attributes.normal);g.setAttribute("aUV",q.attributes.uv);for(const k of["aL","aR","aWin"])g.setAttribute(k,new THREE.BufferAttribute(new Float32Array(n*3),3));g.setIndex(q.index);
   tex=new THREE.DataTexture(new Uint8Array([200,60,50,255]),1,1);tex.needsUpdate=true;h={ps:1,ss:1,cs:1,pivots:[[0,0,0],[0,0,0],[0,0,0],[0,0,0]],radii:[.2,.2,.2,.2]};}
   g.setAttribute("position",g.attributes.aPos);this.trash.push(g,tex);tick();return{g,h,tex};}));}
 setDrivers(race){this.setTrack(race.track);this.race=race;race.karts.forEach((k,i)=>this.dress(this.karts[i],k.d,k.i));this.camS.U=null;this.dc.fill(0);this.wheel=[0,0,0,0];}
 /** Puts driver d with the colour of kart i into one of the places for karts. */
 dress(s,d,i){const m=this.models?.[d];if(!m||s.d===d&&s.i===i&&s.body)return;s.d=d;s.i=i;if(!s.body)s.body=this.add(m.g,this.mat(S.kart,s.own),s.g);s.body.geometry=m.g;s.own.uMap.value=m.tex;s.own.uK.value.set(m.h.ps,m.h.ss,m.h.cs);m.h.pivots.forEach((p,j)=>s.own.uPivot.value[j].fromArray(p));s.radii=m.h.radii;s.own.uTint.value.copy(col(COLORS[i]));s.roll=0;}
 /** One image of a kart, or of an anti-kart, exactly where its light comes from. */
 drawImage(race,k,o){const s=this.karts.find((s,i)=>i>=4&&!s.used);if(!s)return;this.dress(s,k.d,k.by??k.i);this.draw(race,s,k,o,true);}
 resize(w,h){this.size=[w,h];const d=Math.min(globalThis.devicePixelRatio||1,1.75)*this.quality;this.gl.setPixelRatio(d);this.gl.setSize(w,h,false);this.u.uPix.value=d;this.cam.aspect=w/Math.max(h,1);this.cam.updateProjectionMatrix();}
 spark(p,vel,color,size,life){const i=this.dn++%this.nDust,a=this.dust.geometry.attributes.position.array;a[i*3]=p[0];a[i*3+1]=p[1];a[i*3+2]=p[2];this.dv.set([vel[0],vel[1],vel[2],life,life],i*5);this.dc.set([...color,1],i*4);this.dz[i]=size;}
 place(g,f,yaw,h,tilt=0){const m=this._m||=new THREE.Matrix4,c=Math.cos(yaw),s=Math.sin(yaw),z=f.t.map((x,i)=>x*c+f.s[i]*s),x=f.s.map((q,i)=>q*c-f.t[i]*s),y=f.n;if(tilt){const a=Math.cos(tilt),b=Math.sin(tilt);for(let i=0;i<3;i++){const p=z[i],q=y[i];z[i]=p*a+q*b;}}
  m.set(x[0]*SCALE,y[0]*SCALE,z[0]*SCALE,f.p[0]+f.n[0]*h,x[1]*SCALE,y[1]*SCALE,z[1]*SCALE,f.p[1]+f.n[1]*h,x[2]*SCALE,y[2]*SCALE,z[2]*SCALE,f.p[2]+f.n[2]*h,0,0,0,1);m.decompose(g.position,g.quaternion,g.scale);return z;}
 /** dt: seconds of the viewer. mode: "menu" (camera round the strip), "race" or "done". */
 render(race,dt,{mode="race",relativity=true,doppler=false}={}){
  const u=this.u,me=race.me,T=u.uTime.value=(u.uTime.value+dt)%3600,follow=mode!=="menu",{frame,ground}=this.track,F=frame(me.U,me.v,me.h),c=race.cOf(me);
  this.dop+=((doppler&&relativity&&mode==="race"?1:0)-this.dop)*(1-Math.exp(-dt*5));u.uDop.value=this.dop;u.uRel.value=follow&&relativity?1:0;const back=this.back&&mode==="race";u.uBack.value=back?1:0;u.uC.value=c;u.uCalm.value=this.calm?1:0;
  const obs=u.uObs.value.set(...F.p.map((x,i)=>x+F.n[i]*.75));
  {const a=me.psi,d=F.t.map((x,i)=>(x*Math.cos(a)+F.s[i]*Math.sin(a))*(mode==="race"?me.beta||0:0)),b=this.beta,q=1-Math.exp(-dt*9);b.x+=(d[0]-b.x)*q;b.y+=(d[1]-b.y)*q;b.z+=(d[2]-b.z)*q;if(b.length()>.997)b.setLength(.997);u.uBeta.value.copy(b);if(back&&b.length()>BACK)u.uBeta.value.setLength(BACK);}
  // karts
  const eye=this.eye=obs.toArray();this.fr={dt,T,follow,back,c,me};for(const s of this.karts)s.used=false;
  race.karts.forEach((k,i)=>{const s=this.karts[i],mine=k===me&&follow;let f,yaw,h;
   if(!mine&&u.uRel.value){const L=this.imgs,n=race.images(k,eye,c,L);if(n>1||race.exact){if(!n)s.used=false;for(let j=0;j<n;j++){if(j)this.drawImage(race,k,L[j]);else this.draw(race,s,k,L[0],true);}return;}}
   [f,yaw,h]=this.draw(race,s,k,null,false,mine);
   if(k.drift&&!k.air&&dt>0&&(i===0||!follow)){const stage=k.charge>=DRIFT2?2:k.charge>=DRIFT1?1:0,col=[[.5,.53,.56],[.2,.65,1],[1,.55,.08]][stage];const cy=Math.cos(yaw),sy=Math.sin(yaw);for(const e of[-1,1])if(Math.random()<dt*34)this.spark(f.p.map((x,j)=>x+(f.t[j]*cy+f.s[j]*sy)*-.95+(f.s[j]*cy-f.t[j]*sy)*e*.62+f.n[j]*(h+.12)),f.n.map((x,j)=>x*(1.5+Math.random()*2.5)+f.s[j]*((Math.random()-.5)*3+k.w*.88*Math.sin(k.psi))+f.t[j]*k.w*.88*Math.cos(k.psi)),col,[.075,.115,.15][stage],.45);}});
  this.pow.frame(race,dt,eye,c,follow);
  this.karts.forEach(s=>{s.g.visible=s.shadow.visible=s.used;if(!s.used){s.bub.visible=false;s.flame=0;}});
  // sparks move in the time of the viewer
  {const a=this.dust.geometry.attributes,p=a.position.array,d=this.dv,C=this.dc;for(let i=0;i<this.nDust;i++){if(C[i*4+3]<=0)continue;d[i*5+3]-=dt;const l=d[i*5+3]/d[i*5+4];C[i*4+3]=Math.max(0,l);for(let k=0;k<3;k++)p[i*3+k]+=d[i*5+k]*dt;}a.position.needsUpdate=a.aCol.needsUpdate=a.aSize.needsUpdate=true;}
  // boxes and cans
  const m=this._i||=new THREE.Matrix4,q=this._q||=new THREE.Quaternion,qa=this._qa||=new THREE.Quaternion,pos=this._p||=new V,sc=this._s||=new V,up=this._u||=new V,Y=new V(0,1,0);
  const put=(M,L)=>{L.forEach((b,i)=>{const f=frame(b.U,b.v,1.15+.12*Math.sin(T*2+i));up.fromArray(f.n);q.setFromUnitVectors(Y,up);qa.setFromAxisAngle(up,T*1.1+i);q.premultiply(qa);b.s=(b.s??1)+((b.back>0?0:1)-(b.s??1))*(1-Math.exp(-dt*8));sc.setScalar(Math.max(.001,b.s)*(b.big?1.35:1));m.compose(pos.fromArray(f.p),q,sc);M.setMatrixAt(i,m);});M.instanceMatrix.needsUpdate=true;};put(this.boxes,race.boxes);put(this.cans,race.nitro);
  // a wave is seen where its way out plus the way of the light to the driver, at the speed that light has for the driver, adds up to t - t0, see the road shader
  u.uWave.value.forEach((w,i)=>{const v=race.waves[race.waves.length-1-i];if(v){w.set(...v.p,Math.max(.1,v.c*(race.t-v.t0)));u.uWaveK.value[i]=v.c/c;}else w.w=0;});
  const bu=this.bubble.material.uniforms.uA;bu.value+=((me.bubble?1:0)-bu.value)*(1-Math.exp(-dt*5));this.bubble.visible=bu.value>.02;this.bubble.position.copy(obs);
  this.camera(race,dt,mode,F);if(follow)this.pow.through(race);this.onFrame?.(follow?obs:this.cam.position);this.gl.render(this.scene,this.cam);this.pow.lenses();}
 /** Draws kart k in place s. o: an image of it (from race.images), or null for the usual single one. */
 draw(race,s,k,o,exact,mine=false){const{dt,T,follow,back,c,me}=this.fr,u=this.u,eye=this.eye,{frame,ground}=this.track,own=s.own,vel=own.uVel.value;let f,yaw,h,U,v,look;s.used=true;own.uMine.value=mine?1:0;
   if(!exact&&(mine||!u.uRel.value)){f=frame(U=k.U,v=k.v,0);h=k.h+k.lift;yaw=k.psi+k.slip+k.spin;vel.set(0,0,0);s.at=f.p;look={steer:k.steer-k.drift*.5,boost:k.fire,cheer:k.done&&k.place<=3?1:0,slowed:k.cf<.97?1:0,vh:k.air?k.vh:0,flags:(k.heat>0?2:0)|(k.cat>0?4:0)|(k.stun>0&&k.torn?16:0)|(k.bubble&&!mine?1:0)};}
   else{// (the view back: all by the same rule, as at BACK times c) far away with the whole delay of its light, right beside you where it is now, so that a touch looks like one
    let part=1;const slow=!exact||Math.abs(o.speed)<c*.97&&race.exact&&k.kind!=="anti";
    if(!exact){const n=frame(k.U,k.v,k.h).p,far=clamp((Math.hypot(...n.map((x,j)=>x-eye[j]))-4)/26,0,1);part=back?Math.min(1,BACK/Math.max(me.beta||0,.01)):Math.max(.001,far*far*(3-2*far));race.seen(k,eye,c/part,o=s.seen);}
    own.uPart.value=slow?back?1:part:.001;look=o;f=frame(U=o.U,v=o.v,0);h=o.h;yaw=o.psi;s.at=f.p.slice();
    const sp=clamp(o.speed,-c*.985,c*.985)*(k.kind==="anti"?-1:1),a=o.psi;vel.set(...f.t.map((x,j)=>(x*Math.cos(a)+f.s[j]*Math.sin(a))*sp));
    if(slow){const late=race.t-o.t;f.p=f.p.map((x,j)=>x+vel.getComponent(j)*late);if(back)vel.multiplyScalar(part);}}
   const z=this.place(s.g,f,yaw,h+.01,clamp(look.vh*.035,-.16,.2));own.uUp.value.fromArray(f.n);const fl=look.flags|0;
   const gr=s.shadow;this.place(gr,f,yaw,ground(U,v)+.05);gr.material.uniforms.uA.value=clamp(1-(h-ground(U,v))*.4,.15,1);
   s.torn+=((fl&16?1:0)-s.torn)*(1-Math.exp(-dt*5));if(s.torn>.01){s.g.scale.x*=1-.75*s.torn;s.g.scale.y*=1-.35*s.torn;s.g.scale.z*=1+1.9*s.torn;}   // pulled long by a black hole
   s.steer+=(look.steer-s.steer)*(1-Math.exp(-dt*10));own.uSteer.value=clamp(s.steer,-1,1);
   const spin=(k===me||race.phase==="count"?(k.w??k.sp)*dt:(k.speed??Math.abs(k.sp))*dt*(me.gamma||1))/SCALE;if(s.radii)s.radii.forEach((r,j)=>own.uRoll.value[j]=(own.uRoll.value[j]+Math.min(spin/r,2.4))%TAU);
   own.uCheer.value+=((look.cheer?.75+.25*Math.sin(T*3.2+s.i):0)-own.uCheer.value)*(1-Math.exp(-dt*4));own.uGlow.value+=((look.slowed?1.2:0)-own.uGlow.value)*(1-Math.exp(-dt*6));own.uAnti.value=k.kind==="anti"?1:0;own.uHeat.value+=((fl&2?.75+.25*Math.sin(T*9):0)-own.uHeat.value)*(1-Math.exp(-dt*6));
   s.flame+=((look.boost?1:0)-s.flame)*(1-Math.exp(-dt*9));s.fire.visible=s.flame>.03;s.fire.material.uniforms.uA.value=s.flame*(mine?.75:.6);s.fire.scale.z=.4+.6*s.flame;const hot=s.fire.material.uniforms.uTint.value;if(look.boost)look.boost>1?hot.set(1,.32,.75):hot.set(.25,.65,1);
   s.bub.visible=!!(fl&1);if(s.bub.visible)s.bub.position.set(...s.at.map((x,i)=>x+f.n[i]*(h+.7)));
   if(fl&4)this.pow.cats.push(s.at.map((x,i)=>x+f.n[i]*(h+2.3)));
   return[f,yaw,h];}
 camera(race,dt,mode,F){const C=this.cam,s=this.camS,me=race.me,{frame,mPerU:M}=this.track,T=this.u.uTime.value,wide=C.aspect>1;let fov=62;
  if(mode==="menu"){const a=T*(this.calm?.02:.06)+.6,r=wide?158:205;if(this.track===MOBIUS){C.position.set(Math.cos(a)*r,62+18*Math.sin(a*.7),Math.sin(a)*r);C.up.set(0,1,0);C.lookAt(0,-4,0);}
   else if(this.track.tour)this.track.tour(C,T,this.calm,wide,race);else{const m=this.mid,q=r/82*this.span;C.position.set(m[0]+Math.cos(a)*q,m[1]+.8*q,m[2]+Math.sin(a)*q);C.up.set(0,1,0);C.lookAt(...m);}
   fov=wide?48:62;s.U=null;}
  if(mode!=="race"&&this.size?.[0]>900){const[w,h]=this.size,x=Math.round(-w*.2);if(!C.view?.enabled||C.view.offsetX!==x||C.view.fullWidth!==w||C.view.fullHeight!==h)C.setViewOffset(w,h,x,0,w,h);}else if(C.view?.enabled)C.clearViewOffset();
  if(mode!=="menu"){
   const fresh=s.U===null||Math.abs(s.U-me.U)*M>40;if(fresh){Object.assign(s,{U:me.U,v:me.v,h:me.h,yaw:0,roll:0,back:5.4,spin:0});}
   const k=r=>1-Math.exp(-dt*r);s.U=me.U;s.v+=(me.v-s.v)*k(9);s.h+=(me.h-s.h)*k(me.air?3.5:7);s.yaw+=((me.psi*.55+me.slip*.35)-s.yaw)*k(this.calm?3:5);
   const boost=me.fire&&!this.calm?1:0;s.back+=((this.mode===1?8.6:this.mode===2?.15:5.3)+boost*.9-s.back)*k(3);s.roll+=((this.calm?0:-me.steer*.035)-s.roll)*k(4);
   const f=frame(s.U,s.v,s.h);if(mode==="done")s.spin+=dt*(this.calm?.12:.4);else s.spin+=(0-s.spin)*k(6);
   const a=s.yaw+s.spin,c=Math.cos(a),q=Math.sin(a),dir=f.t.map((x,i)=>x*c+f.s[i]*q),hi=this.mode===1?3.3:this.mode===2?1.55:2.25,look=mode==="done"?0:this.mode===2?14:7.5;
   // the strip bends: take "up" and the height from the place of the camera
   const g=frame(s.U-s.back*Math.cos(a)/M*.6,s.v,0);C.position.set(...f.p.map((x,i)=>x-dir[i]*s.back+g.n[i]*hi));C.up.set(...f.n.map((x,i)=>x*Math.cos(s.roll)+f.s[i]*Math.sin(s.roll)));C.lookAt(...f.p.map((x,i)=>x+dir[i]*look+f.n[i]*(mode==="done"?.7:1.35)));
   // karts of the driver's own size are not hidden behind the camera in the bonnet view
   this.karts[0].g.visible=this.karts[0].used&&!((this.mode===2||this.back)&&mode==="race");this.karts[0].shadow.visible=this.karts[0].g.visible;fov=(wide?60:76)+(this.calm?0:boost*5);}
  // a demo that is watched from beside the road (race.side: how far the view is turned towards the karts that come)
  if(race.side!==undefined&&mode==="race"){const a=race.side-(C.aspect<1?.1:0),c=Math.cos(a),q=Math.sin(a),e=this.u.uObs.value.toArray();C.position.set(...e.map((x,i)=>x+F.n[i]*1.1+F.s[i]*(C.aspect<1?3:0)));C.up.set(...F.n);C.lookAt(...C.position.toArray().map((x,i)=>x-(F.s[i]*c+F.t[i]*q)*10-F.n[i]*1.1));this.karts[0].g.visible=this.karts[0].shadow.visible=false;s.fov=fov=clamp(2*Math.atan(1.3/C.aspect)*180/Math.PI,48,104);}
  // looking back: from the driver's eye, straight back along the kart, so that all of the aberration can be shown
  if(this.back&&mode==="race"){const y=me.psi+me.slip,c=Math.cos(y),q=Math.sin(y),e=this.u.uObs.value.toArray();C.position.set(...e.map((x,i)=>x+F.n[i]*.45));C.up.set(...F.n);C.lookAt(...e.map((x,i)=>x-(F.t[i]*c+F.s[i]*q)*14+F.n[i]*1.7));}
  if(mode==="menu"){this.karts[0].g.visible=this.karts[0].shadow.visible=true;}
  s.fov=(s.fov??fov)+(fov-(s.fov??fov))*(1-Math.exp(-dt*4));if(Math.abs(C.fov-s.fov)>.02){C.fov=s.fov;C.updateProjectionMatrix();}
  if(this.turn&&mode==="race"&&(this.turn.yaw||this.turn.pitch)){C.rotateOnWorldAxis((this._up||=new V).copy(C.up).normalize(),-this.turn.yaw);C.rotateX(this.turn.pitch);}   // the head is turned (demos)
  C.updateMatrixWorld();}
 dispose(){this.pow.dispose();for(const t of[...this.trash,...this.worldBin])t.dispose?.();this.trash=[];this.scene.clear();this.gl.renderLists.dispose();this.gl.dispose();this.gl.forceContextLoss();}
}
