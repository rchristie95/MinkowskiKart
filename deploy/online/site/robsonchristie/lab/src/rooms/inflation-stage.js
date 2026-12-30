// The stage in the inflation room: paths of all patches against time, three zones to guess, and the crowd piled up by field value.
import {THREE,GREEN,AMBER,PALE,basic,glass,css,calm,FONT} from "../engine.js";
export const Y0=2.85,SC=.28,END=10,ZS=-6.5,XL=-4.7,XR=4.1,TOP=5.75,BOT=.12,BIN=.8,NAMES=["high","middle","low"];
const COL=[AMBER,PALE,GREEN],CSS=[css.a,css.w,css.g],EVERY=5;
export const yOf=q=>Math.min(TOP-.1,Math.max(BOT+.1,Y0+SC*q)),xOf=N=>XL+(XR-XL)*Math.min(1,N/END);
// Normal distribution function (Abramowitz and Stegun 26.2.17)
const cdf=x=>{const t=1/(1+.2316419*Math.abs(x)),p=Math.exp(-x*x/2)/Math.sqrt(2*Math.PI)*t*(.31938153+t*(-.356563782+t*(1.781477937+t*(-1.821255978+t*1.330274429))));return x>0?1-p:p;};
const inBin=(x,s)=>cdf((x+BIN/2)/s)-cdf((x-BIN/2)/s);
// A flat strip through points in a plane of constant z, thick enough to see from across the room.
function ribbon(c,n,color,w,z){const g=new THREE.BufferGeometry(),p=new Float32Array(n*6),ix=[];for(let i=1;i<n;i++)ix.push(2*i-2,2*i-1,2*i,2*i,2*i-1,2*i+1);
 g.setAttribute("position",new THREE.BufferAttribute(p,3));g.setIndex(ix);g.setDrawRange(0,0);const m=new THREE.Mesh(g,basic(color,{side:THREE.DoubleSide,fog:false,transparent:true}));m.frustumCulled=false;m.renderOrder=2;c.scene.add(m);let k=0,x0=0,y0=0;
 return{m,clear(){k=0;g.setDrawRange(0,0);},add(x,y){if(k>=n)return;let dx=x-x0,dy=y-y0;const r=Math.hypot(dx,dy);if(!k||r<1e-9){dx=1;dy=0;}else{dx/=r;dy/=r;}const o=k*6;p[o]=x-dy*w;p[o+1]=y+dx*w;p[o+3]=x+dy*w;p[o+4]=y-dx*w;p[o+2]=p[o+5]=z;x0=x;y0=y;k++;g.setDrawRange(0,Math.max(0,(k-1)*6));g.attributes.position.needsUpdate=true;}};}
export function stage(c,NP,ME,pick){
 // floor: a grid that stretches by e^N; when a cell has grown enough, finer lines appear inside it
 const floor=c.add(new THREE.PlaneGeometry(18,42),new THREE.ShaderMaterial({uniforms:{n:{value:0}},vertexShader:`varying vec2 p;varying float d;void main(){vec4 w=modelMatrix*vec4(position,1.);p=w.xz-vec2(0.,2.);vec4 m=viewMatrix*w;d=-m.z;gl_Position=projectionMatrix*m;}`,
  fragmentShader:`varying vec2 p;varying float d;uniform float n;float ln(float v){float w=fwidth(v);float f=abs(fract(v-.5)-.5)/w;return (1.-min(f/1.3,1.))*(1.-smoothstep(.25,.6,w));}
  void main(){float s=fract(n/log(2.)),a=0.;for(int k=0;k<5;k++){float t=float(k)+s,g=.45*exp2(t),w=smoothstep(0.,1.6,t)*(1.-smoothstep(3.6,5.,t));a=max(a,w*max(ln(p.x/g),ln(p.y/g)));}gl_FragColor=vec4(mix(vec3(.002,.022,.008)+a*vec3(.03,.30,.13),vec3(0.,.012,0.),smoothstep(14.,50.,d)),1.);}`}),0,0,-13);floor.rotation.x=-Math.PI/2;
 c.text(5.4,.5,[["Floor: illustration of space stretching",30,css.d]],0,.02,-3.4,0,{clear:true,center:true}).rotation.x=-Math.PI/2;
 // every patch's history: line pieces stored one time slice after another, so only the newest slice is sent to the graphics card
 const NS=Math.round(END/.04/EVERY),V=NS*NP*2,fp=new Float32Array(V*3),fc=new Uint8Array(V*3),fg=new THREE.BufferGeometry(),pa=new THREE.BufferAttribute(fp,3),ca=new THREE.BufferAttribute(fc,3,true);
 fg.setAttribute("position",pa);fg.setAttribute("color",ca);fg.setDrawRange(0,0);const fan=new THREE.LineSegments(fg,new THREE.LineBasicMaterial({vertexColors:true,transparent:true,opacity:.4,depthWrite:false}));fan.frustumCulled=false;c.scene.add(fan);
 const zp=new Float32Array(NP),old=new Float32Array(NP);for(let i=0;i<NP;i++)zp[i]=ZS-1.5+2.6*((i*.618034)%1);let slice=0,count=0;
 const trail=ribbon(c,260,0xffffff,.035,ZS+1.3),quant=ribbon(c,120,0xffffff,.03,ZS+.3),walk=ribbon(c,120,AMBER,.03,ZS+.28);
 const star=c.add(new THREE.SphereGeometry(.23,20,14),basic(0xffffff,{fog:false}),XL,Y0,ZS+1.3),halo=c.add(new THREE.SphereGeometry(.36,16,12),glass(0xc9a6ff,.28),XL,Y0,ZS+1.3);
 for(const[w,h,x,y]of[[XR-XL,.03,0,BOT],[.03,TOP-BOT,XL,(TOP+BOT)/2]])c.add(new THREE.BoxGeometry(w,h,.03),basic(0x1f7a42),x,y,ZS);
 c.text(3.2,.4,[["start",28,css.d]],XL+1.7,.5,ZS+.1,0,{clear:true});c.text(4,.4,[["time (e-folds)  → 10",28,css.d]],XR-1.7,.5,ZS+.1,0,{clear:true});
 const unit=new THREE.BoxGeometry(1,1,1),sheet=new THREE.PlaneGeometry(1,1),zones=NAMES.map((name,i)=>{const bar=c.add(unit,basic(COL[i],{fog:false,transparent:true}),XR+.25,0,ZS),band=c.add(sheet,glass(COL[i],0),0,0,ZS-1.6),label=c.text(1.9,.5,[[name.toUpperCase(),38,CSS[i]]],XR+1.36,0,ZS,0,{clear:true});for(const m of[bar,band,label])c.click(m,()=>pick(i));return{bar,band,label};});
 const rails=[0,1].map(()=>c.add(unit,basic(PALE,{transparent:true,opacity:.5}),0,0,ZS));
 const board=c.screen(5.2,1.24,0,.52,0,0,170);board.m.rotation.x=-.7;
 const wrap=(g,t,x,y,max,lh)=>{let l="";for(const w of t.split(" ")){if(g.measureText(l+w).width>max&&l){g.fillText(l,x,y);y+=lh;l="";}l+=w+" ";}g.fillText(l,x,y);return y+lh;};
 return{board,zones,
  say(title,col,text){board.paint((g,w)=>{g.textBaseline="top";g.textAlign="left";g.fillStyle=col;let k=50;do g.font=`700 ${k}px ${FONT}`;while(g.measureText(title).width>w-52&&--k>30);g.fillText(title,26,18);g.fillStyle=css.w;g.font=`33px ${FONT}`;wrap(g,text,26,82,w-52,40);});},
  // th: edge of the middle zone, in field units
  reset(th,bet,q){slice=count=0;fg.setDrawRange(0,0);trail.clear();quant.clear();walk.clear();for(let i=0;i<NP;i++)old[i]=q[i];trail.add(XL,yOf(q[ME]));const a=Y0+SC*th,b=Y0-SC*th,e=[[a,TOP],[b,a],[BOT,b]];
   zones.forEach((z,i)=>{const[lo,hi]=e[i],h=Math.max(.02,hi-lo),y=(lo+hi)/2;z.bar.scale.set(.16,Math.max(.02,h-.05),.16);z.bar.position.y=y;z.band.scale.set(XR-XL,h,1);z.band.position.y=y;z.label.position.y=y;const on=bet===i;z.bar.material.opacity=bet<0||on?1:.28;z.band.material.opacity=on?.17:0;});
   rails[0].position.y=a;rails[1].position.y=b;for(const r of rails)r.scale.set(XR-XL,.018,.018);},
  step(N,q){if(N>END+1e-6)return;trail.add(xOf(N),yOf(q[ME]));if(++count%EVERY||slice>=NS)return;const x0=xOf(N-.04*EVERY),x1=xOf(N),o=slice*NP*6;
   for(let i=0;i<NP;i++){const j=o+i*6,v=q[i],k=Math.min(1,Math.abs(v)/3),r=v>0?255:150-140*k,g=v>0?255-90*k:255,b=v>0?190-160*k:190-120*k;fp[j]=x0;fp[j+1]=yOf(old[i]);fp[j+3]=x1;fp[j+4]=yOf(v);fp[j+2]=fp[j+5]=zp[i];for(const s of[0,3]){fc[j+s]=r;fc[j+s+1]=g;fc[j+s+2]=b;}old[i]=v;}
   for(const a of[pa,ca]){a.addUpdateRange(o,NP*6);a.needsUpdate=true;}slice++;fg.setDrawRange(0,slice*NP*2);},
  // Pile positions: one row per bin of width BIN, sorted by value. Also draws the two predicted counts for such bins.
  pile(q,tx,ty,sd,sc){const row=v=>Math.max(-12,Math.min(12,Math.round(v/BIN))),n=new Int32Array(25),seen=new Int32Array(25);for(const v of q)n[row(v)+12]++;const gap=Math.min(.2,6.6/Math.max(...n));
   for(const i of[...q.keys()].sort((a,b)=>q[a]-q[b])){const r=row(q[i]);tx[i]=XR-.2-gap*seen[r+12]++;ty[i]=yOf(r*BIN);}
   for(const[l,s]of[[quant,sd],[walk,sc]]){l.clear();for(let k=0;k<116;k++){const v=-9.2+k*.16;l.add(XR-.2-gap*q.length*inBin(v,s),Y0+SC*v);}}},
  frame(N,v,g,t){floor.material.uniforms.n.value=calm?0:N;const x=xOf(N),y=yOf(v);star.position.x=halo.position.x=x-.05*g;star.position.y=halo.position.y=y;star.position.z=halo.position.z=ZS+1.3-1.1*g;halo.scale.setScalar(calm?1:1+.1*Math.sin(t*3));fan.material.opacity=.4-.3*g;trail.m.material.opacity=1-.55*g;quant.m.material.opacity=walk.m.material.opacity=Math.max(0,g*3-2);quant.m.visible=walk.m.visible=g>.67;star.visible=halo.visible=N<=END+.05;}};}
