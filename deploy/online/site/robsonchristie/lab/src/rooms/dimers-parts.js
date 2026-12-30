// Things to look at in the protein room: the two barrels, the arch of 100 lamps, the threads that show J, and the glow.
import {THREE,GREEN,AMBER,PALE,basic} from "../engine.js";
const FIRE=0xf4ff5a,UP=new THREE.Vector3(0,1,0),V3=p=>new THREE.Vector3(...p);
function soft(c){const k=document.createElement("canvas");k.width=k.height=128;const g=k.getContext("2d"),r=g.createRadialGradient(64,64,0,64,64,64);for(const[a,b]of[[0,1],[.2,.6],[.5,.18],[1,0]])r.addColorStop(a,`rgba(255,255,255,${b})`);g.fillStyle=r;g.fillRect(0,0,128,128);const t=new THREE.CanvasTexture(k);c.textures.push(t);return t;}
// Backbone ribbons, chromophore atoms and bonds, and absorption arrows, from data/venus.json. group.userData gets arrow and glow(p, kick).
export function pair(c,D,SC,A,B,L){const inst=[];
 const tube=(pts,o,col,g,r,extra)=>{const mat=new THREE.MeshLambertMaterial({color:col,emissive:new THREE.Color(col).multiplyScalar(.18),...extra});g.add(new THREE.Mesh(new THREE.TubeGeometry(new THREE.CatmullRomCurve3(pts.map(p=>V3(p).sub(o).multiplyScalar(SC))),pts.length*4,r,7),mat));return mat;};
 L.userData.mat=tube(D.link,D.oA.clone().add(D.oB).multiplyScalar(.5),AMBER,L,.035,{transparent:true});
 for(const[g,pts,at,o,col]of[[A,D.A,D.cA,D.oA,GREEN],[B,D.B,D.cB,D.oB,0x6fc8ff]]){const mat=tube(pts,o,col,g,.055),dark=mat.emissive.clone(),fire=new THREE.Color(FIRE),p=at.map(q=>V3(q).sub(o).multiplyScalar(SC)),m=new THREE.Matrix4(),q=new THREE.Quaternion(),one=new THREE.Vector3(1,1,1);
  const balls=new THREE.InstancedMesh(new THREE.SphereGeometry(.075,12,9),basic(0xffffff),p.length),rods=new THREE.InstancedMesh(new THREE.CylinderGeometry(.03,.03,1,6),basic(0xbfe8cd),D.bonds.length);
  p.forEach((v,i)=>{balls.setMatrixAt(i,m.makeTranslation(v.x,v.y,v.z));balls.setColorAt(i,new THREE.Color({C:0xd9ffe7,N:0x6f8bff,O:0xff6b5e}[D.atoms[i][0]]));});
  D.bonds.forEach(([i,j],k)=>{const u=p[j].clone().sub(p[i]),l=u.length();rods.setMatrixAt(k,m.compose(p[i].clone().addScaledVector(u,.5),q.setFromUnitVectors(UP,u.normalize()),one.set(1,l,1)));});g.add(balls,rods);inst.push(balls,rods);
  const ar=new THREE.Group(),am=basic(PALE),rod=new THREE.Mesh(new THREE.CylinderGeometry(.035,.035,1.7,10),am),tip=new THREE.Mesh(new THREE.ConeGeometry(.12,.32,14),am);tip.position.y=1;ar.add(rod,tip);g.add(ar);
  g.userData={arrow:ar,glow(w,kick){const f=w*(.42+.25*kick);mat.emissive.setRGB(dark.r+(fire.r-dark.r)*f,dark.g+(fire.g-dark.g)*f,dark.b+(fire.b-dark.b)*f);}};}
 const quit=c.quit;c.quit=()=>{quit?.();for(const i of inst)i.dispose();};}
// An arch of n lamps standing at depth z. Crossed flashes fill it from the left, the others from the right. A gold tick marks the goal.
export function lamps(c,n,goal,z){const RX=7.1,RY=7.35,pts=[],N=2000;let len=0;const cum=[0],P=u=>[-RX*Math.cos(Math.PI*u),.45+RY*Math.sin(Math.PI*u)];for(let i=1;i<=N;i++){const a=P((i-1)/N),b=P(i/N);cum.push(len+=Math.hypot(a[0]-b[0],a[1]-b[1]));}
 for(let i=0,k=0;i<n;i++){const want=len*(i+.5)/n;while(cum[k]<want)k++;pts.push(P(k/N));}
 const m=new THREE.InstancedMesh(new THREE.SphereGeometry(.1,12,8),basic(0xffffff,{fog:false}),n),M=new THREE.Matrix4(),off=new THREE.Color(0x174a29),on=[new THREE.Color(0x4aa8ff),new THREE.Color(AMBER)],col=new THREE.Color();m.frustumCulled=false;pts.forEach(([x,y],i)=>m.setMatrixAt(i,M.makeTranslation(x,y,z)));c.add(m);
 const[ax,ay]=pts[goal-1],[bx,by]=pts[goal],x=(ax+bx)/2,y=(ay+by)/2,tick=c.add(new THREE.BoxGeometry(.6,.05,.05),basic(PALE),x,y,z);tick.rotation.z=Math.atan2(by-ay,bx-ax)+Math.PI/2;c.text(.9,.4,[[String(goal),44,"#eafff2"]],x-.7,y+.05,z,0,{clear:true,center:true});
 const all=()=>{for(let i=0;i<n;i++)m.setColorAt(i,off);m.instanceColor.needsUpdate=true;};all();const quit=c.quit;c.quit=()=>{quit?.();m.dispose();};
 return{clear:all,set(i,k){m.setColorAt(i,on[k]);m.instanceColor.needsUpdate=true;},
  // one slow band of light running round the arch every 2.5 s; t < 0 restores the plain result
  wave(t,yes){for(let i=0;i<n;i++){col.copy(on[i<yes?1:0]);if(t>=0){const d=i/n-(t/2.5)%1;col.lerp(tint,Math.exp(-d*d*180));}m.setColorAt(i,col);}m.instanceColor.needsUpdate=true;}};}
const tint=new THREE.Color(0xeafff2);
// Threads joining the two light-absorbing groups: one for every 2 cm^-1 of J, the last one dimmed for the remainder. Illustration of the live value of J.
export function threads(c,n){const S=40,E=5,pos=[],sd=[],ix=[];for(let i=0;i<n;i++){const o=pos.length/3;for(let a=0;a<=S;a++)for(let e=0;e<E;e++){pos.push(a/S,Math.cos(e/E*2*Math.PI),Math.sin(e/E*2*Math.PI));sd.push(i,i*2.39996);if(a){const k=o+a*E+e,l=o+a*E+(e+1)%E;ix.push(k-E,l-E,k,k,l-E,l);}}}
 const g=new THREE.BufferGeometry();g.setAttribute("position",new THREE.Float32BufferAttribute(pos,3));g.setAttribute("seed",new THREE.Float32BufferAttribute(sd,2));g.setIndex(ix);
 const u={a:{value:0},b:{value:0},k:{value:0},t:{value:0},col:{value:new THREE.Color()}},m=c.add(g,new THREE.ShaderMaterial({uniforms:u,transparent:true,depthWrite:false,blending:THREE.AdditiveBlending,
  vertexShader:`attribute vec2 seed;uniform float a,b,k,t;varying float v;varying float s;void main(){s=position.x;v=clamp(k-seed.x,0.,1.);float bow=sin(3.14159*s),r=.12+.62*sqrt((seed.x+.5)/${n}.);vec2 d=vec2(cos(seed.y),sin(seed.y))*r*bow;d+=.07*bow*vec2(sin(s*9.-t*1.3+seed.x*1.7),cos(s*8.-t*1.1+seed.x*2.3));
   vec3 q=vec3(mix(a,b,s),d+position.yz*.02*step(.001,v));gl_Position=projectionMatrix*modelViewMatrix*vec4(q,1.);}`,
  fragmentShader:`uniform vec3 col;uniform float t;varying float v;varying float s;void main(){gl_FragColor=vec4(col*v*(.75+.25*sin(s*14.+t*1.5)),1.);}`})),pos0=new THREE.Color(0x66ffb0),neg=new THREE.Color(0xb98cff);m.frustumCulled=false;
 return{show(a,b,C,J,t){m.position.y=C[1];m.position.z=C[2];u.a.value=a;u.b.value=b;u.k.value=Math.abs(J)/2;u.t.value=t;u.col.value.copy(J<0?neg:pos0);}};}
// Soft light around each protein, on the floor below it, and the beam that arrives with a new flash.
export function halo(c){const t=soft(c),o={map:t,transparent:true,depthWrite:false,blending:THREE.AdditiveBlending,opacity:0,fog:false},sp=[0,1].map(()=>{const s=new THREE.Sprite(new THREE.SpriteMaterial({...o,color:FIRE}));s.scale.set(5.2,6,1);c.add(s);return s;}),fl=[0,1].map(()=>{const m=c.add(new THREE.PlaneGeometry(7,7),basic(FIRE,o));m.rotation.x=-Math.PI/2;return m;});
 const beam=c.add(new THREE.CylinderGeometry(.5,3.4,8,32,1,true),basic(0xf6ffd0,{transparent:true,opacity:0,depthWrite:false,blending:THREE.AdditiveBlending,side:THREE.DoubleSide}),0,4,-6.5);
 return{show(a,b,C,p,kick){[a,b].forEach((x,i)=>{const w=i?1-p:p;sp[i].position.set(x,C[1],C[2]);sp[i].material.opacity=.05+w*(.6+.3*kick);fl[i].position.set(x,.03,C[2]);fl[i].material.opacity=.03+.5*w;});beam.material.opacity=.13*kick;beam.visible=kick>.02;}};}
