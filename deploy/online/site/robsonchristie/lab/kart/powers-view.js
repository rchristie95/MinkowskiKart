// Minkowski Kart, light browser version. Copyright (C) 2026 Robson Christie.
// SPDX-License-Identifier: GPL-3.0-or-later. See LICENSE.txt and COPYING.
// How the power-ups look. Each thing is drawn where its light comes from, like the karts, so also several times or not yet.
// All shapes and pictures are made here.
import*as THREE from"three";
import*as S from"./shaders.js";
const V=THREE.Vector3,TAU=2*Math.PI,clamp=(x,a,b)=>x<a?a:x>b?b:x,soft=(x,a,b)=>{x=clamp((x-a)/(b-a),0,1);return x*x*(3-2*x);};
/** An angry cat on the left, a question mark on the right. */
export function catPicture(){const c=document.createElement("canvas");c.width=256;c.height=128;const g=c.getContext("2d");
 g.fillStyle="#2a1147";g.fillRect(0,0,128,128);g.fillStyle="#0d3340";g.fillRect(128,0,128,128);g.lineWidth=7;g.strokeStyle="#c78bff";g.strokeRect(4,4,120,120);g.strokeStyle="#5fe6ff";g.strokeRect(132,4,120,120);
 const p=(col,...a)=>{g.fillStyle=col;g.beginPath();for(let i=0;i<a.length;i+=2)g.lineTo(a[i],a[i+1]);g.fill();};
 p("#ff9d2e",26,60,22,18,52,38,76,38,106,18,102,60,96,92,64,108,32,92);p("#ffd9a0",30,44,29,28,42,38);p("#ffd9a0",98,44,99,28,86,38);p("#fff",32,56,58,68,50,76,36,72);p("#fff",96,56,70,68,78,76,92,72);p("#111",44,62,53,66,49,74,43,71);p("#111",84,62,75,66,79,74,85,71);p("#c2185b",58,80,70,80,64,87);
 g.strokeStyle="#5a2500";g.lineWidth=5;g.beginPath();g.moveTo(28,50);g.lineTo(58,64);g.moveTo(100,50);g.lineTo(70,64);g.moveTo(46,98);g.lineTo(55,92);g.lineTo(64,97);g.lineTo(73,92);g.lineTo(82,98);g.stroke();g.lineWidth=2.5;g.strokeStyle="#fff";g.beginPath();for(const s of[-1,1])for(const y of[80,87,94]){g.moveTo(64+s*20,84);g.lineTo(64+s*50,y);}g.stroke();
 g.fillStyle="#e8feff";g.font="bold 96px sans-serif";g.textAlign="center";g.fillText("?",192,99);const t=new THREE.CanvasTexture(c);t.colorSpace=THREE.NoColorSpace;t.anisotropy=4;return t;}
export class Powers{
 constructor(view){this.view=view;this.over=new THREE.Scene;this.list=[];this.cats=[];this.pools={};this.busy=[];this.lens=0;this.gate=null;this.frameNo=0;const gl=view.gl,low=view.low;
  this.shot=null;this.door=new THREE.WebGLRenderTarget(low?224:384,low?224:384,{colorSpace:THREE.LinearSRGBColorSpace});this.eye=new THREE.PerspectiveCamera(100,1,.3,5000);view.trash.push(this.door);
  const flat=view.geo(view.grid(1,1,(a,b)=>({p:[a*2-1,b*2-1,0],n:[0,0,1],uv:[a,b]})));this.flat=flat;
  {const g=new THREE.IcosahedronGeometry(1,3),p=g.attributes.position,v=new V;for(let i=0;i<p.count;i++){v.fromBufferAttribute(p,i);const q=1+.17*Math.sin(v.x*3.1+1)*Math.sin(v.y*3.7)+.12*Math.sin(v.z*5.3+v.x*4)+.06*Math.sin(v.y*11+v.z*7);p.setXYZ(i,v.x*q,v.y*q,v.z*q*.86);}g.computeVertexNormals();g.setAttribute("aUV",g.attributes.uv);this.rock=g;}
  {// a small raptor from the side, cut out
   const s=new THREE.Shape([[-1.5,.62],[-.75,.72],[-.2,.86],[.22,.86],[.5,1.22],[.62,1.5],[.98,1.48],[1.2,1.32],[1.18,1.24],[.88,1.24],[.8,1.1],[.68,.72],[.86,.5],[.8,.44],[.6,.58],[.42,.42],[.3,.36],[.36,.08],[.6,.02],[.6,-.04],[.2,-.04],[.12,.3],[-.02,.38],[-.16,.06],[.08,.02],[.08,-.04],[-.32,-.04],[-.3,.36],[-.42,.5],[-.8,.58]].map(q=>new THREE.Vector2(q[0],q[1]-.6)));
   const g=new THREE.ExtrudeGeometry(s,{depth:.22,bevelEnabled:true,bevelSize:.05,bevelThickness:.09,bevelSegments:1});g.translate(0,0,-.11);g.setAttribute("aUV",g.attributes.uv);this.raptor=g;}
  // a wave packet: two fields at right angles
  this.wave=view.geo(...[0,1].map(k=>view.grid(120,2,(a,b)=>({p:[k,b*2-1,a-.5],n:[0,1,0],uv:[a,b]}))));this.ball=new THREE.SphereGeometry(1,28,18);this.ring=view.geo(view.grid(64,1,(a,b)=>{const q=a*TAU,r=.72+.28*b;return{p:[Math.cos(q)*r,0,Math.sin(q)*r],n:[0,1,0],uv:[a,b]};}));
  this.face=catPicture();view.trash.push(flat,this.rock,this.raptor,this.wave,this.ball,this.ring,this.face);}
 /** A free mesh of this kind for this frame. */
 take(kind,make,parent=this.view.scene){const P=this.pools[kind]||=[];let m=P.find(q=>!q.busy);if(!m){const v=this.view,bin=v.bin;v.bin=v.trash;m=make(v,parent);v.bin=bin;P.push(m);}m.busy=true;m.visible=true;return m;}
 mesh(kind,geo,shader,own,o){return this.take(kind,(v,parent)=>v.add(geo,v.mat(shader,own(),o),parent));}
 lensAt(p,size,r,kind,k,tint){const m=this.take("lens",(v)=>v.add(this.flat,v.mat(S.lens,{uAt:{value:new V},uSize:{value:1},uR:{value:1},uKind:{value:0},uK1:{value:1},uTint:{value:new V},uShot:{value:null},uDoor:{value:this.door.texture},uRes:{value:new THREE.Vector2}},{transparent:true,depthWrite:false}),this.over)),u=m.material.uniforms;
  u.uAt.value.fromArray(p);u.uSize.value=size;u.uR.value=r;u.uKind.value=kind;u.uK1.value=k;u.uTint.value.fromArray(tint);this.lens++;return m;}
 sprite(p,size,a){const m=this.mesh("cat",this.flat,S.sprite,()=>({uAt:{value:new V},uSize:{value:1},uFace:{value:this.face},uA:{value:1}}),{transparent:true,depthWrite:false}),u=m.material.uniforms;u.uAt.value.fromArray(p);u.uSize.value=size;u.uA.value=a;m.renderOrder=8;}
 frame(race,dt,eye,c,follow){const v=this.view,{frame,ground}=race.track,T=v.u.uTime.value,L=this.list,rel=v.u.uRel.value>.5,calm=v.calm;for(const k in this.pools)for(const m of this.pools[k]){m.busy=false;m.visible=false;}this.lens=0;this.gate=null;
  const late=p=>rel?Math.hypot(p[0]-eye[0],p[1]-eye[1],p[2]-eye[2])/c:0;
  for(const o of race.things){let n;if(rel)n=race.images(o,eye,c,L,130);else{n=o.dead?0:1;if(n)Object.assign(L[0]||={},{U:o.U,v:o.v,h:o.h,psi:o.psi,speed:o.sp,steer:o.steer||0,flags:0,t:race.t});}
   for(let j=0;j<n;j++){const q=L[j],f=frame(q.U,q.v,q.h);if(o.kind==="anti"){v.drawImage(race,o,q);continue;}
    if(o.kind==="rock"){const m=this.mesh("rock",this.rock,S.solid,()=>({uCol:{value:new V(.42,.33,.27)},uHot:{value:1}}));m.position.fromArray(f.p);m.scale.setScalar(1.05);m.rotation.set(T*4.1+o.seed,o.seed*2,T*2.3);if(dt>0&&Math.random()<dt*50)v.spark(f.p.map(x=>x+(Math.random()-.5)*1.2),f.n.map(x=>x*(.5+Math.random())),[1,.45,.1],.13,.7);}
    if(o.kind==="hole"){const age=q.t-o.t0;this.lensAt(f.p,5.4,.95*soft(age,0,3/c)*(1-soft((o.path-220)/20,0,1)),0,1,[1,.55,.2]);}
    if(o.kind==="photon")this.photon(f,q.psi,0,6.5,1);}}
  for(const p of this.cats)this.sprite(p,.75,1);this.cats.length=0;
  for(const b of race.bands){b.age+=dt;const A=race.karts[b.a],B=race.karts[b.b],a=frame(A.U,A.v,A.h+.7).p.slice(),e=B?frame(B.U,B.v,B.h+.7).p.slice():b.p,k=1-soft(b.age,.6,1.1);if(k>0)this.band(a,e,k);}
  for(const w of race.worms)for(const[m,o,s,tint]of[[w.a,w.b,1,[.75,.4,1]],[w.b,w.a,-1,[.25,.95,.85]]]){const p=m.f.p.map((x,i)=>x+m.f.n[i]*.55),t=race.t-late(p),k=soft(t-w.t0,0,2.4/c+.15)*(1-soft(t-w.t1,-3/c,0));if(k<=.01)continue;const d=Math.hypot(...p.map((x,i)=>x-eye[i]));this.lensAt(p,6.4,2.7*k,1,1,tint);if(!this.gate||d<this.gate.d)this.gate={d,o,s};}
  for(const b of race.blasts){if(race.t-b.t0<late(b.p))continue;b.age+=dt;if(!b.seen){b.seen=true;this.burst(b,calm);}this.blast(b,T,calm);}
  race.karts.forEach(k=>{if(k.heat>0&&dt>0&&Math.random()<dt*26){const f=frame(k.U,k.v,k.h+.4+Math.random());v.spark(f.p.map((x,i)=>x+f.s[i]*(Math.random()-.5)*1.4),f.n.map((x,i)=>x*(1+Math.random()*3)+f.s[i]*(Math.random()-.5)*4+f.t[i]*k.speed*.8),[1,.35+.4*Math.random(),.08],.13,.5);}});
  this.super=(this.super||0)+((race.superT>race.t?1:0)-(this.super||0))*(1-Math.exp(-dt*8));v.u.uCat.value=this.super;}
 photon(f,yaw,h,len,a){const v=this.view,m=this.mesh("photon",this.wave,S.photon,()=>({uA:{value:1},uLen:{value:6}}),{transparent:true,blending:THREE.AdditiveBlending,depthWrite:false,side:THREE.DoubleSide});v.place(m,f,yaw,h);m.scale.set(1,1,1);m.material.uniforms.uLen.value=len;m.material.uniforms.uA.value=a;m.renderOrder=7;}
 band(a,b,k){const v=this.view,m=this.mesh("photon",this.wave,S.photon,()=>({uA:{value:1},uLen:{value:6}}),{transparent:true,blending:THREE.AdditiveBlending,depthWrite:false,side:THREE.DoubleSide}),z=new V().fromArray(b).sub(new V().fromArray(a)),l=z.length();m.position.fromArray(a).addScaledVector(z,.5);m.quaternion.setFromUnitVectors(new V(0,0,1),z.normalize());m.scale.set(1,1,1);m.material.uniforms.uLen.value=-Math.max(l,.1);m.material.uniforms.uA.value=k;m.renderOrder=7;}
 burst(b,calm){const v=this.view,N=b.kind==="pair"?10:calm?14:34,col={rock:[1,.5,.12],hole:[.7,.4,1],anti:[.6,.95,1],pair:[.9,.95,1]}[b.kind];for(let i=0;i<N;i++){const a=Math.random()*TAU,q=2+Math.random()*(b.kind==="pair"?3:8),s=[b.n[1]*b.t[2]-b.n[2]*b.t[1],b.n[2]*b.t[0]-b.n[0]*b.t[2],b.n[0]*b.t[1]-b.n[1]*b.t[0]];v.spark(b.p,b.n.map((x,k)=>x*(1+Math.random()*6)+b.t[k]*Math.cos(a)*q+s[k]*Math.sin(a)*q),col,.2,.5+Math.random()*.7);}}
 blast(b,T,calm){const life=b.kind==="rock"?2.3:b.kind==="pair"?.45:1,x=b.age/life;if(x>=1)return;const col={rock:[1,.55,.15],hole:[.6,.3,1],anti:[.55,.9,1],pair:[.85,.9,1]}[b.kind],big={rock:5.2,hole:2.6,anti:3,pair:1.6}[b.kind],e=1-Math.exp(-b.age*4.5);
  const m=this.mesh("ball",this.ball,S.boom,()=>({uA:{value:1},uTint:{value:new V}}),{transparent:true,blending:THREE.AdditiveBlending,depthWrite:false});m.position.set(...b.p.map((q,i)=>q+b.n[i]*(b.kind==="rock"?b.age*1.6:0)));m.scale.setScalar(Math.max(.05,big*(b.kind==="hole"?1-x:e)));m.material.uniforms.uA.value=(1-soft(b.age,life*.15,life*.7))*(calm?.55:1);m.material.uniforms.uTint.value.fromArray(col);m.renderOrder=7;
  if(b.kind!=="rock")return;
  const r=this.mesh("ring",this.ring,S.boom,()=>({uA:{value:1},uTint:{value:new V}}),{transparent:true,blending:THREE.AdditiveBlending,depthWrite:false,side:THREE.DoubleSide});r.position.set(...b.p.map((q,i)=>q-b.n[i]*.5));r.quaternion.setFromUnitVectors(new V(0,1,0),new V().fromArray(b.n));r.scale.setScalar(1+e*11);r.material.uniforms.uA.value=.8*(1-soft(x,.1,.6));r.material.uniforms.uTint.value.set(1,.75,.4);
  // two velociraptors, as in the full game
  const s=[b.t[1]*b.n[2]-b.t[2]*b.n[1],b.t[2]*b.n[0]-b.t[0]*b.n[2],b.t[0]*b.n[1]-b.t[1]*b.n[0]];for(const q of[-1,1]){const g=this.mesh("raptor",this.raptor,S.solid,()=>({uCol:{value:new V(.3,.5,.2)},uHot:{value:0}}),{side:THREE.DoubleSide}),h=.8+6.2*b.age-3.6*b.age*b.age;if(h<-.2){g.visible=false;continue;}g.position.set(...b.p.map((y,i)=>y+s[i]*q*(.8+2.6*b.age)+b.n[i]*h+b.t[i]*q*b.age));g.scale.setScalar(1.15*(1-soft(x,.8,1)));g.rotation.set(0,T*(calm?0:1.4)*q+b.p[0],b.age*(calm?1:4.5)*q);}}
 /** What is seen through the nearest mouth: the view out of the other one. Drawn before the picture itself. */
 through(race){const w=this.gate;this.frameNo++;if(!w||w.d>90||this.view.low&&this.frameNo%2)return;const v=this.view,u=v.u,C=this.eye,f=w.o.f,obs=u.uObs.value.clone(),p=new V(...f.p.map((x,i)=>x+f.n[i]*.2+f.t[i]*w.s*1.2));C.position.copy(p);C.up.set(...f.n);C.lookAt(...p.toArray().map((x,i)=>x+f.t[i]*w.s*10-f.n[i]*.5));C.updateMatrixWorld();
  u.uObs.value.copy(p);v.onFrame?.(p);const hid=[];for(const k in this.pools)for(const m of this.pools[k])if(m.visible&&m.parent!==this.over){m.visible=false;hid.push(m);}for(const s of v.karts)if(s.g.visible){s.g.visible=false;hid.push(s.g);}
  v.gl.setRenderTarget(this.door);v.gl.render(v.scene,C);v.gl.setRenderTarget(null);for(const m of hid)m.visible=true;u.uObs.value.copy(obs);}
 /** Lenses bend the picture behind them, so they come last and take a copy of it. */
 lenses(){if(!this.lens)return;const v=this.view,gl=v.gl,s=gl.getDrawingBufferSize(this._z||=new THREE.Vector2);if(!this.shot||this.shot.image.width!==s.x||this.shot.image.height!==s.y){this.shot?.dispose();this.shot=new THREE.FramebufferTexture(s.x,s.y);this.shot.minFilter=this.shot.magFilter=THREE.LinearFilter;}
  gl.copyFramebufferToTexture(this.shot);for(const m of this.pools.lens){m.material.uniforms.uShot.value=this.shot;m.material.uniforms.uRes.value.copy(s);}gl.autoClear=false;gl.render(this.over,v.cam);gl.autoClear=true;}
 dispose(){this.shot?.dispose();}
}
