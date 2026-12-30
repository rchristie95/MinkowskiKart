// Minkowski Kart, light browser version. Copyright (C) 2026 Robson Christie.
// SPDX-License-Identifier: GPL-3.0-or-later. See LICENSE.txt and COPYING.
// How the Nürburgring looks: a bright day with the sun, sky and fog colours of the full game (stk-assets/tracks/nurburgring_gp/
// scene.xml). Loaded only when this track is chosen. The bending of the picture and the colour shift are those of shaders.js.
import*as THREE from"three";
import{REL,COL,NOISE}from"./shaders.js";
import{loadNurburgring,LOOK}from"./nurburgring.js";
const v3=a=>`vec3(${a.map(x=>x.toFixed(4)).join(",")})`;
// daylight and fog. Colours are display colours, as everywhere in this game. ir is how bright a thing is in the near infrared: with Colour
// shift that light becomes visible ahead of you. Leaves and grass are bright there, asphalt, water and the blue sky are dark.
const DAY=`const vec3 SUN=${v3(LOOK.sun)},SKYC=${v3(LOOK.sky)},FOGC=${v3(LOOK.fog.color)};
vec3 daylit(vec3 c,vec3 n){float l=max(dot(n,SUN),0.);return c*(${v3(LOOK.ambient)}*(.8+.35*n.y)+vec3(.17,.16,.11)*(1.-.5*n.y)+mix(vec3(.93),${v3(LOOK.sunColor)},.55)*l);}
float haze(float d){return ${LOOK.fog.max.toFixed(2)}*clamp((d-${LOOK.fog.from.toFixed(1)})/${(LOOK.fog.to-LOOK.fog.from).toFixed(1)},0.,1.);}`;
const KIND={road:0,curbs:1,grass:2,terrain:2,pads:3,rail:4,tyres:5,line:6,gate:6,buildings:7,parking:8,water:9};
const land={vs:`${REL}attribute vec2 aUV;attribute vec4 aCol;varying vec2 vUV;varying vec3 vW,vN,vC;varying float vK;
void main(){vUV=aUV;vC=aCol.rgb;vK=floor(aCol.a*255./20.+.5);vW=position;vN=normal;gl_Position=project(seen(position));}`,
fs:`${COL}${NOISE}${DAY}varying vec2 vUV;varying vec3 vW,vN,vC;varying float vK;uniform float uTime;uniform vec4 uWave[3];uniform float uWaveK[3];
float line(float x,float w){float f=fwidth(x)+1e-4;return smoothstep(w+f,w-f,abs(x));}
void main(){vec3 n=normalize(vN),c=vC;float far=distance(vW,uObs),ir=.5,k=vK,glow=0.;vec2 fw=fwidth(vUV);
 if(k<.5){float v=vUV.x,m=vUV.y,g=ns(vec3(v*2.,m*.7,1.)),patchy=ns(vec3(v*.25,m*.05,4.));c=vC*(.86+.2*mix(.5,g,smoothstep(1.4,.4,fw.y))+.16*patchy);
  // darker seams across the road every 6 m, and rubber where the karts drive: they show the speed
  float seam=mix(smoothstep(.16+fw.y,.04,abs(fract(m/6.)*6.-3.)),.03,smoothstep(1.,3.,fw.y));c*=1.-.28*seam*smoothstep(3.,9.,far);c*=1.-.13*exp(-pow((abs(v)-1.1)*1.6,2.));
  float dash=mix(step(.45,fract(m/9.)),.55,smoothstep(2.,5.,fw.y)),w=max(line(abs(v)-5.72,.11),line(v,.08)*dash);c=mix(c,vec3(.93),w*.9);ir=.2+.6*w;}
 else if(k<1.5){float q=fract(vUV.y*.5),f=fw.y*.5+.005,r=mix(smoothstep(.25+f,.25-f,abs(q-.25)),.5,smoothstep(.2,.5,f));c=mix(vec3(.93),vec3(.82,.12,.1),r);ir=.85;}
 else if(k<2.5){float a=ns(vec3(vUV*.16,2.)),b=ns(vec3(vUV*1.7,6.));b=mix(b,.5,smoothstep(.5,1.6,max(fw.x,fw.y)*1.7));c=vC*(.72+.35*a+.34*b);ir=.62+.25*b;}
 else if(k<3.5){float x=abs(vUV.y),a=fract(vUV.x*4.-x*.9-uTime*.9),w=fw.x*4.+.03,q=smoothstep(.38,.38+w,a)*smoothstep(1.,1.-w,a)*step(x,.8),e=max(step(.9,x),step(.96,abs(vUV.x*2.-1.)));q=max(q,e*.8);c=mix(vec3(.02,.2,.42),vec3(1.,1.,.3),q);ir=q*1.2+.06;glow=1.;}
 else if(k<4.5){c=vC*(.9+.2*smoothstep(.5,.7,vUV.y));ir=.55;}
 else if(k<5.5){float r=fract(vUV.y*4.);c=vC*mix(1.,.55+.6*smoothstep(0.,.5,r)*smoothstep(1.,.6,r),smoothstep(.5,.1,fw.y*4.));ir=.2;}
 else if(k<6.5){ir=c.r>.5?.85:.12;}
 else if(k<7.5){vec2 q=vUV;ir=.6;if(q.y>=0.&&abs(n.y)<.5){vec2 a=abs(fract(q)-.5),f=fw+.01;float w=smoothstep(.36+f.x,.36-f.x,a.x)*smoothstep(.27+f.y,.27-f.y,a.y);w*=smoothstep(1.2,.4,max(fw.x,fw.y));c=mix(c,vec3(.12,.22,.32),w*.85);ir=mix(.6,.15,w);}}
 else if(k<8.5){float b=max(line(fract(vUV.x/2.8)*2.8-1.4,.07)*step(3.,abs(vUV.y)),0.);c=mix(vC,vec3(.85),b*.8);ir=.2+.6*b;}
 else{float a=ns(vec3(vUV*.35+uTime*.12,uTime*.2)),b=ns(vec3(vUV*1.1-uTime*.1,3.));vec3 e=normalize(cameraPosition-vApp);float f=pow(1.-max(e.y,0.),3.);c=mix(vC*(.8+.3*b),mix(FOGC,SKYC,.4),.25+.5*f)+vec3(.35)*smoothstep(.62,.8,a*.6+b*.4);ir=.05;glow=1.;}
 c=glow>.5?c:daylit(c,n);
 for(int i=0;i<3;i++)if(uWave[i].w>0.){float q=distance(vW,uWave[i].xyz),r=q+uRel*uWaveK[i]*far-uWave[i].w;if(q<75.)c=mix(c,vec3(.8,.4,1.),clamp(smoothstep(3.,0.,abs(r))*.9+smoothstep(-22.,0.,r)*step(r,0.)*.3,0.,1.));}
 float h=haze(far);gl_FragColor=vec4(shiftedIR(mix(c,FOGC,h),mix(ir,.35,h)),1.);}`};
const tree={vs:`${REL}attribute vec3 aCol;attribute vec4 aAt;attribute float aYaw;varying vec3 vW,vN,vC;uniform float uFar;
void main(){float c=cos(aYaw),s=sin(aYaw),e=1.-smoothstep(uFar*.88,uFar,distance(aAt.xyz,uObs));vec3 p=position*aAt.w*vec3(1.,e,1.);vW=aAt.xyz+vec3(c*p.x+s*p.z,p.y,c*p.z-s*p.x);vN=vec3(c*normal.x+s*normal.z,normal.y,c*normal.z-s*normal.x);
 vC=aCol*(.82+.36*fract(aYaw*7.31));gl_Position=project(seen(vW));}`,
fs:`${COL}${DAY}varying vec3 vW,vN,vC;void main(){vec3 n=normalize(vN);vec3 c=daylit(vC*1.15,normalize(n+vec3(0.,.35,0.)));float h=haze(distance(vW,uObs));gl_FragColor=vec4(shiftedIR(mix(c,FOGC,h),mix(.7*(.6+.4*n.y),.35,h)),1.);}`};
const sky={vs:`varying vec3 vD;void main(){vD=position;gl_Position=projectionMatrix*vec4(mat3(viewMatrix)*position,1.);gl_Position.z=gl_Position.w*.99999;}`,
fs:`${REL.replace("varying vec3 vApp;varying float vSrc;","").split("vec3 emitted")[0]}uniform float uDop;varying vec3 vD;float vSrc;${NOISE}${COL.replace("uniform vec3 uBeta,uObs;uniform float uRel,uDop;varying vec3 vApp;varying float vSrc;","")}${DAY}
void main(){vec3 d=toWorld(normalize(vD));vSrc=gam()*(1.+dot(uBeta,d));float y=max(d.y,0.),s=max(dot(d,SUN),0.);
 vec3 c=mix(mix(FOGC,vec3(.80,.90,.97),.45),SKYC*vec3(1.,.86,.92),smoothstep(0.,.42,y));float ir=.1;
 // clouds on a flat layer high up
 vec2 q=d.xz/(d.y+.12);float w=0.;if(d.y>.0){w=fbm(vec3(q*1.1,1.))*.75+fbm(vec3(q*3.1,5.))*.32;w=smoothstep(.5,.74,w)*smoothstep(.02,.2,d.y);}c=mix(c,vec3(1.,.99,.96),w*.85);ir=mix(ir,.9,w);
 c+=vec3(1.,.9,.6)*(smoothstep(.9993,.9997,s)*1.2+.32*pow(s,90.)+.12*pow(s,9.));ir=mix(.35,ir,smoothstep(0.,.25,y));c=mix(FOGC,c,smoothstep(-.03,.05,d.y));
 gl_FragColor=vec4(shiftedIR(min(c,vec3(1.3)),ir),1.);}`};

/** Loads the track and adds what the view asks for: scene and tour (see track.js and view.js). */
export async function nurburgring(signal){const T=await loadNurburgring({signal});T.day=true;T.scene=view=>build(view,T);T.tour=tour(T);T.line(0);return T;}

function build(view,T){const low=view.low,S=T.scenery(low?{step:4,trees:1300,low:true,split:2}:{trees:2400,split:2}),W=view.world;
 // everything that stands still in one mesh and one draw call; aCol.a says what it is
 {const parts=Object.keys(KIND).filter(k=>S[k]).map(k=>[KIND[k],S[k]]),n=parts.reduce((a,[,q])=>a+q.P.length/3,0),m=parts.reduce((a,[,q])=>a+q.I.length,0),P=new Float32Array(n*3),N=new Int8Array(n*4),U=new Float32Array(n*2),C=new Uint8Array(n*4),I=new Uint32Array(m);let a=0,b=0;
  for(const[k,q]of parts){const l=q.P.length/3;P.set(q.P,a*3);U.set(q.T,a*2);for(let i=0;i<l;i++){for(let j=0;j<3;j++){N[(a+i)*4+j]=Math.round(q.N[i*3+j]*127);C[(a+i)*4+j]=Math.round(Math.min(1,Math.max(0,q.C[i*3+j]))*255);}C[(a+i)*4+3]=k*20;}for(let i=0;i<q.I.length;i++)I[b+i]=q.I[i]+a;a+=l;b+=q.I.length;}
  const g=new THREE.BufferGeometry;g.setAttribute("position",new THREE.BufferAttribute(P,3));g.setAttribute("normal",new THREE.BufferAttribute(N,4,true));g.setAttribute("aUV",new THREE.BufferAttribute(U,2));g.setAttribute("aCol",new THREE.BufferAttribute(C,4,true));g.setIndex(new THREE.BufferAttribute(I,1));view.add(g,view.mat(land),W);}
 const sk=view.add(new THREE.SphereGeometry(1,24,16),view.mat(sky,{},{side:THREE.BackSide,depthWrite:false}),W);sk.renderOrder=.5;   // after the ground, so that hidden sky costs nothing
 // woods: only the trees that are near enough are drawn
 const far=low?420:620,mt=view.mat(tree,{uFar:{value:far}}),woods=S.trees.map(t=>{const g=new THREE.InstancedBufferGeometry,q=t.mesh;g.setAttribute("position",new THREE.BufferAttribute(q.P,3));g.setAttribute("normal",new THREE.BufferAttribute(q.N,3));g.setAttribute("aCol",new THREE.BufferAttribute(q.C,3));g.setIndex(new THREE.BufferAttribute(q.I,1));
  const at=new THREE.InstancedBufferAttribute(new Float32Array(t.count*4),4),yaw=new THREE.InstancedBufferAttribute(new Float32Array(t.count),1);at.setUsage(THREE.DynamicDrawUsage);yaw.setUsage(THREE.DynamicDrawUsage);g.setAttribute("aAt",at);g.setAttribute("aYaw",yaw);g.instanceCount=0;view.add(g,mt,W);return{g,at,yaw,t};});
 const last=[1e9,0,1e9];view.onFrame=p=>{if(Math.hypot(p.x-last[0],p.z-last[2])<12)return;last[0]=p.x;last[2]=p.z;const r2=(far+12)**2;
  for(const{g,at,yaw,t}of woods){let n=0;const A=t.at;for(let i=0;i<A.length;i+=5){const x=A[i]-p.x,z=A[i+2]-p.z;if(x*x+z*z>r2)continue;at.array.set([A[i],A[i+1],A[i+2],A[i+4]],n*4);yaw.array[n++]=A[i+3];}g.instanceCount=n;at.needsUpdate=yaw.needsUpdate=true;}};}

/** Camera of the menu: behind and above the karts that drive round there. With reduced motion it stands still above the start. */
function tour(T){let at=null,to=null,was=0;const aim=(U,v,h)=>{const p=T.frame(U,v,0).p;return new THREE.Vector3(p[0],p[1]+h,p[2]);};
 return(C,time,calm,wide,race)=>{let a,b;if(calm){a=aim(-46,13,15);b=aim(26,-8,0);at=to=null;}else{const U=race.karts[0].U;a=aim(U-(wide?22:30),-2,wide?12.5:14);b=aim(U+14,0,0);const dt=Math.min(.1,Math.abs(time-was)),q=1-Math.exp(-dt*2.2);was=time;
   if(!at||at.distanceTo(a)>90){at=a.clone();to=b.clone();}else{at.lerp(a,q);to.lerp(b,q);}a=at;b=to;}
  C.position.copy(a);C.up.set(0,1,0);C.lookAt(b);};}
