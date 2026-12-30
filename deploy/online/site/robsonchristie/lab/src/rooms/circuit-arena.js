// End of the circuit room: every answer is one ball on a ruler. Top shelf: simulated faultless machine.
// Middle and bottom shelves: single attempts from the paper's tables. One scale, SC metres per unit, for all three.
import {THREE,GREEN,AMBER,PALE,VIOLET,basic,glass,css,calm} from "../engine.js";
import * as Q from "../sim/circuit.js";
export const ZA=-43,SC=22;
const R=.12,N=10,W=6.2,FLY=calm?.01:1.05,GAP=calm?0:.34;
export function arena(c,from){
 const Y=[4.35,2.6,.85],COL=[GREEN,AMBER,VIOLET],o=new THREE.Object3D(),shelf=[];
 const lip=[["PERFECT MACHINE","simulation",css.g],["REAL IBM MACHINE","paper data",css.a],["SAME MACHINE, SLOPE CIRCUIT","paper data",css.v]];
 for(let s=0;s<3;s++){c.add(new THREE.BoxGeometry(2*W,.06,.7),new THREE.MeshLambertMaterial({color:0x0f3a1f}),0,Y[s]-.03,ZA);c.add(new THREE.BoxGeometry(2*W,.05,.05),basic(COL[s]),0,Y[s]-.03,ZA+.36);
  c.text(2*W,.5,[[`${lip[s][0]}: ${lip[s][1]}`,50,lip[s][2]]],0,Y[s]-.36,ZA+.37,0,{clear:true,center:true});
  const balls=new THREE.InstancedMesh(new THREE.SphereGeometry(R,16,12),new THREE.MeshLambertMaterial({color:COL[s],emissive:COL[s],emissiveIntensity:.35}),N);balls.count=0;balls.frustumCulled=false;c.scene.add(balls);
  // average and its uncertainty, shown when the last ball is down
  const mean=new THREE.Group(),bar=new THREE.Mesh(new THREE.BoxGeometry(1,.05,.05),basic(PALE)),dia=new THREE.Mesh(new THREE.OctahedronGeometry(.13),basic(PALE));mean.add(bar,dia);mean.visible=false;c.add(mean,null,0,Y[s]+.02,ZA+.42);
  shelf.push({balls,mean,bar,y:Y[s],to:[],v:[],t:-1,done:null});}
 for(const s of[-1,1])c.add(new THREE.BoxGeometry(.08,6.2,.08),basic(GREEN,{transparent:true,opacity:.5}),s*W,3.1,ZA);
 // where the answer should be
 const band=c.add(new THREE.PlaneGeometry(1,3.55),glass(GREEN,.17),0,4.2,ZA-.2),line=c.add(new THREE.BoxGeometry(.035,3.55,.02),basic(PALE),0,4.2,ZA-.24),line2=c.add(new THREE.BoxGeometry(.035,1.15,.02),basic(PALE),0,Y[2]+.58,ZA-.24);
 const arrow=c.add(new THREE.ConeGeometry(.16,.36,4),basic(PALE),0,6.2,ZA-.2);arrow.rotation.x=Math.PI;const sign=c.text(3,.5,[["TRUE ANSWER",52,"#eafff2"]],0,6.66,ZA-.2,0,{clear:true,center:true});
 for(const v of[-.2,-.1,.1,.2])for(let s=0;s<3;s++)c.add(new THREE.BoxGeometry(.02,.95,.02),basic(GREEN,{transparent:true,opacity:.28}),v*SC,Y[s]+.48,ZA-.26);
 for(const v of[-.2,-.1,0,.1,.2])c.text(1.3,.4,[[(v>0?"+":"")+v,44,css.d]],v*SC,.12,ZA+.37,0,{clear:true,center:true});
 function aim(t){const x=Q.exactC(t)*SC;for(const m of[band,line,arrow,sign])m.position.x=x;band.scale.x=4*Q.SHOT*SC;line2.position.x=Q.exactR(t)*SC;for(const s of shelf){s.t=-1;s.done=null;s.balls.count=0;s.mean.visible=false;}}
 function fire(i,v,done){const s=shelf[i];s.v=v;s.done=done;s.t=0;s.mean.visible=false;s.balls.count=v.length;s.to=[];
  for(const e of v){const x=e*SC;let y=R,hit=true;while(hit){hit=false;for(const p of s.to){const dx=Math.abs(p.x-x);if(dx<2*R-1e-6){const h=Math.sqrt(4*R*R-dx*dx);if(Math.abs(p.y-y)<h-1e-6){y=p.y+h;hit=true;}}}}s.to.push({x,y});}
  step(s,0);}
 function step(s,dt){s.t+=dt;let left=0;s.to.forEach((p,k)=>{const u=(s.t-k*GAP)/FLY;if(u<1)left++;if(u<=0)o.position.set(from.x,from.y,from.z),o.scale.setScalar(.001);
   else if(u<1){o.position.set(from.x+(p.x-from.x)*u,from.y+(s.y+p.y-from.y)*u+4*(6.4-Math.max(from.y,s.y))*u*(1-u)*.8,from.z+(ZA-from.z)*u);o.scale.setScalar(1);}
   else{const b=(u-1)*FLY,h=calm?0:.28*Math.exp(-5*b)*Math.abs(Math.sin(9*b));o.position.set(p.x,s.y+p.y+h,ZA);o.scale.setScalar(1);}o.updateMatrix();s.balls.setMatrixAt(k,o.matrix);});
  s.balls.instanceMatrix.needsUpdate=true;
  if(!left&&s.done){const[m,e]=Q.stat(s.v);s.mean.position.x=m*SC;s.bar.scale.x=Math.max(.05,2*e*SC);s.mean.visible=true;const f=s.done;s.done=null;f(m,e);}
  if(!left&&s.t>s.to.length*GAP+FLY+2)s.t=-1;}
 // Land every ball still in the air at once, so a new run never talks over an old one.
 const settle=()=>{for(const s of shelf)if(s.done)step(s,s.to.length*GAP+FLY+1);};
 return{aim,fire,settle,shelf,busy:()=>shelf.some(s=>s.done),update(dt){for(const s of shelf)if(s.t>=0)step(s,dt);}};}
