// The things that move in the Cosmic Lockdown room: bridges, bars, travelling universes, sound.
import {THREE,GREEN,AMBER,PALE,basic,calm,clamp} from "../engine.js";
import {V,PHI_TRUE,PHI_FALSE} from "../sim/lockdown.js";
export const LEN=36,RAMP=6,zOf=N=>-(N+2)/3*LEN,nOf=z=>clamp(-2-z*3/LEN,-2,1);
const ease=t=>{t=clamp(t,0,1);return t*t*(3-2*t);};
// Height of the floor. The potential deepens as e^{3N}; the room shows e^{1.5N} so that it fits.
export const ground=(phi,N)=>Math.min(0,V(phi)*3.6*Math.exp(1.5*(N-1)));
export const floorAt=(x,z)=>z>0?0:z>=-LEN?ground(x,nOf(z)):ground(x,1)*(1-ease((-z-LEN)/RAMP));
// Strength of the link between the valleys, 0 to 1: size of the off-diagonal blocks of the simulated
// density matrix, relative to the largest they could be for the same diagonal blocks.
export function linkOf(map){let l=0,r=0,o=0;for(let i=0;i<64;i++)for(let j=0;j<64;j++){const v=map[i*64+j]**2;if(i<32!==j<32)o+=v;else if(i<32)l+=v;else r+=v;}return l*r>0?Math.min(1,o/2/Math.sqrt(l*r))**.5:0;}

const ARCH=14,STR=5,SEG=36,SIDE=3;
export function bridges(c){const nv=ARCH*STR*(SEG+1)*SIDE,p=new Float32Array(nv*3),a=new Float32Array(nv*3),ix=[];let v=0;
  for(let k=0;k<ARCH;k++){const N=-1.6+k*.2,z=zOf(N),l=ground(PHI_TRUE,N),r=ground(PHI_FALSE,N);
    for(let s=0;s<STR;s++){const oz=(s-2)*.11,oy=.09*Math.sin(k*2.4+s*2.1),rnd=(Math.sin(k*12.9+s*78.2)*43758.5)%1;
      for(let i=0;i<=SEG;i++){const u=i/SEG,b=Math.sin(Math.PI*u)**.75,x=PHI_TRUE+(PHI_FALSE-PHI_TRUE)*u,y=(l+(r-l)*u)*(1-b)+(3+oy)*b;
        for(let q=0;q<SIDE;q++){const g=q/SIDE*Math.PI*2,R=.024;p.set([x+R*Math.cos(g)*.7,y+R*Math.cos(g),z+oz+R*Math.sin(g)],v*3);a.set([u,k,Math.abs(rnd)],v*3);
          if(i<SEG){const n=v-q+(q+1)%SIDE;ix.push(v,n,v+SIDE,n,n+SIDE,v+SIDE);}v++;}}}}
  const geo=new THREE.BufferGeometry();geo.setAttribute("position",new THREE.BufferAttribute(p,3));geo.setAttribute("a",new THREE.BufferAttribute(a,3));geo.setIndex(ix);
  const L=new Float32Array(ARCH).fill(-1),mat=new THREE.ShaderMaterial({side:THREE.DoubleSide,uniforms:{L:{value:L},t:{value:0}},
   vertexShader:`attribute vec3 a;uniform float L[${ARCH}];varying float l,s,cut,dist;void main(){l=L[int(a.y+.5)];s=a.x;float g=1.-clamp(l,0.,1.),mid=1.-abs(2.*s-1.);cut=mid-(1.-g*(.75+.25*a.z));vec3 q=position;q.y-=g*g*mid*1.8*(.6+.8*a.z);
    vec4 m=modelViewMatrix*vec4(q,1.);dist=-m.z;gl_Position=projectionMatrix*m;}`,
   fragmentShader:`uniform float t;varying float l,s,cut,dist;void main(){if(l<0.||cut>0.)discard;float w=fract(s*1.5-t),b=.42+.58*exp(-14.*(w-.5)*(w-.5));vec3 c=mix(vec3(.42,.3,.62),vec3(.93,.85,1.),l*b)*(.35+.65*l);
    c+=vec3(1.,.7,.25)*smoothstep(-.09,0.,cut)*step(.02,1.-l)*.7;gl_FragColor=vec4(mix(c,vec3(0.,.012,0.),smoothstep(20.,58.,dist)),1.);}`});
  const m=new THREE.Mesh(geo,mat);m.frustumCulled=false;c.scene.add(m);
  return{clear(){L.fill(-1);},set(k,x){L[k]=x;},tick(t){if(!calm)mat.uniforms.t.value=t*.25%1;}};}

// Bars along the ridge. They rise from the lockdown moment onwards, as time reaches them.
export function bars(c){const n=100,m=new THREE.InstancedMesh(new THREE.BoxGeometry(.045,2.7,.045).translate(0,1.35,0),basic(0xc9d6e0),n),h=new Float32Array(n),o=new THREE.Object3D();m.frustumCulled=false;c.scene.add(m);
  const rail=c.add(new THREE.BoxGeometry(.05,.05,1),basic(0xc9a6ff),0,1.2,0);rail.visible=false;let first=true;
  return{end:-LEN-4,tick(dt,lock,front){let ch=first;first=false;for(let i=0;i<n;i++){const z=-i*.404,to=lock===null||z>lock?0:z>=front-.2?1:.2,d=to-h[i];if(Math.abs(d)>.002){h[i]+=calm?d:d*(1-Math.exp(-(to===1?9:4)*dt));ch=true;}}
    if(!ch)return;let up=0;for(let i=0;i<n;i++){const z=-i*.404;o.position.set(0,floorAt(0,z)-.02,z);o.scale.set(1,Math.max(h[i],.0001),1);o.updateMatrix();m.setMatrixAt(i,o.matrix);if(h[i]>.6)up=z;}
    m.instanceMatrix.needsUpdate=true;rail.visible=lock!==null&&up<lock-.1;if(rail.visible){rail.scale.z=lock-up;rail.position.z=(lock+up)/2;}}};}

// Universes: each light follows the average field value of one simulated random history.
const MAX=150,P=61,FLY=7,ROLL=1.6;
export function universes(c,ends,onLand){const im=new THREE.InstancedMesh(new THREE.SphereGeometry(.2,12,8),basic(0xffffff),MAX),o=new THREE.Object3D(),q=new THREE.Color(),cg=new THREE.Color(GREEN),ca=new THREE.Color(AMBER),cp=new THREE.Color(PALE);
  im.frustumCulled=false;im.count=0;for(let i=0;i<MAX;i++)im.setColorAt(i,cp);c.scene.add(im);
  const pos=new Float32Array(MAX*P*6),ti=new Float32Array(MAX*P*4),ix=[];for(let u=0;u<MAX;u++)for(let i=0;i<P-1;i++){const b=(u*P+i)*2;ix.push(b,b+1,b+2,b+2,b+1,b+3);}
  const geo=new THREE.BufferGeometry(),A=new THREE.BufferAttribute(pos,3),B=new THREE.BufferAttribute(ti,2);geo.setAttribute("position",A);geo.setAttribute("a",B);geo.setIndex(ix);geo.setDrawRange(0,0);
  const mat=new THREE.ShaderMaterial({transparent:true,depthWrite:false,side:THREE.DoubleSide,blending:THREE.AdditiveBlending,uniforms:{now:{value:0}},
   vertexShader:`attribute vec2 a;varying vec2 v;varying float x;void main(){v=a;x=position.x;gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);}`,
   fragmentShader:`uniform float now;varying vec2 v;varying float x;void main(){float d=(now-v.y)/${FLY.toFixed(1)}-v.x;if(d<0.)discard;vec3 c=mix(mix(vec3(.75,.95,.85),vec3(.2,1.,.5),smoothstep(-.7,-2.6,x)),vec3(1.,.72,.2),smoothstep(-.3,1.6,x));gl_FragColor=vec4(c,(.16+.6*exp(-9.*d))*mix(.22,1.,smoothstep(.3,.44,v.x)));}`});
  const tr=new THREE.Mesh(geo,mat);tr.frustumCulled=false;c.scene.add(tr);let list=[],now=0,wait=0;
  const lift=k=>.3+(k%6)*.05,place=(u,i)=>{o.position.set(u.x,u.y,u.z);o.scale.setScalar(u.big?1.5:1);o.updateMatrix();im.setMatrixAt(i,o.matrix);};
  return{get n(){return list.length;},room:k=>list.length+k<=MAX,
   clear(){list=[];wait=0;im.count=0;geo.setDrawRange(0,0);for(const e of ends)e.n=0;},
   add(path,outcome,big){const k=list.length;if(k>=MAX)return;const born=calm?now-100:Math.max(now,wait);wait=born+.16;
    for(let i=0;i<P;i++){const x=path[i],N=-2+3*i/(P-1),z=zOf(N),y=Math.max(ground(x-.05,N),ground(x+.05,N))+lift(k)-.1,j=(k*P+i);pos.set([x-.045,y,z,x+.045,y,z],j*6);ti.set([i/(P-1),born,i/(P-1),born],j*4);}
    A.needsUpdate=B.needsUpdate=true;geo.setDrawRange(0,(k+1)*(P-1)*6);
    const side=outcome>.05&&outcome<.95?2:outcome>.5?1:0;list.push({path,born,side,big,k,done:false,x:path[0],y:.3,z:0,slot:null});im.count=list.length;},
   tick(dt){now+=dt;mat.uniforms.now.value=now;let ch=false;for(let i=0;i<list.length;i++){const u=list[i];if(u.done)continue;ch=true;const s=(now-u.born)/FLY;
     if(s<1){const f=clamp(s,0,1)*(P-1),a=Math.min(P-2,Math.floor(f)),w=f-a;u.x=u.path[a]+(u.path[a+1]-u.path[a])*w;const N=-2+3*f/(P-1);u.z=zOf(N);u.y=ground(u.x,N)+lift(u.k);q.copy(cp).lerp(u.x<-.7?cg:ca,ease(u.x<-.7?(-.7-u.x)/1.9:(u.x+.3)/1.9));}
     else{if(!u.slot){u.from=[u.path[P-1],0];if(u.side===2)u.slot=[u.path[P-1],.3,-LEN-RAMP-1.2];else{const e=ends[u.side],n=e.n++;u.slot=[e.x-1.35+(n%7)*.45,.22+Math.floor(n/7)%12*.42,-45.6+Math.floor(n/84)*.45];}}
      const w=clamp((s-1)*FLY/ROLL,0,1),e=ease(w);u.x=u.from[0]+(u.slot[0]-u.from[0])*e;u.z=-LEN+(u.slot[2]+LEN)*e;u.y=Math.max(floorAt(u.x,u.z)+.3,u.slot[1]*e);if(w>=1){u.done=true;u.y=u.slot[1];onLand(u.side);}q.copy(u.side===2?cp:u.side?ca:cg);}
     im.setColorAt(i,q);place(u,i);}
    if(ch){im.instanceMatrix.needsUpdate=true;im.instanceColor.needsUpdate=true;}}};}

// Optional sound: a chord whose upper notes follow the link, and a low thud at lockdown.
export function sound(){let ac=null,out,hi;const on=()=>ac&&ac.state==="running"&&out.gain.value>0;
  return{toggle(v){if(v&&!ac){const C=window.AudioContext||window.webkitAudioContext;if(!C)return;ac=new C();out=ac.createGain();out.gain.value=.0001;out.connect(ac.destination);hi=ac.createGain();hi.gain.value=0;hi.connect(out);
     for(const[f,g,to]of[[65.4,.2,out],[98,.1,out],[196,.07,hi],[261.6,.06,hi],[329.6,.05,hi]]){const o=ac.createOscillator(),k=ac.createGain();o.frequency.value=f;k.gain.value=g;o.connect(k).connect(to);o.start();}}
    if(ac){ac.resume();out.gain.setTargetAtTime(v?.5:0,ac.currentTime,.15);}},
   link(x){if(on())hi.gain.setTargetAtTime(x,ac.currentTime,.2);},
   thud(){if(!on())return;const t=ac.currentTime,o=ac.createOscillator(),g=ac.createGain();o.frequency.setValueAtTime(110,t);o.frequency.exponentialRampToValueAtTime(32,t+.5);g.gain.setValueAtTime(.0001,t);g.gain.exponentialRampToValueAtTime(1,t+.02);g.gain.exponentialRampToValueAtTime(.001,t+1.1);o.connect(g).connect(out);o.start(t);o.stop(t+1.2);},
   stop(){ac?.close();ac=null;}};}
