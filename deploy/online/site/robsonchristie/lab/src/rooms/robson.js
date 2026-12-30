// The rigged character (Meshy model). Its joints are set here so the hand follows the real glass and a planted foot stays where it is.
import {THREE,clamp} from "../engine.js";
import {GLTFLoader} from "three/addons/loaders/GLTFLoader.js";
const V=(x=0,y=0,z=0)=>new THREE.Vector3(x,y,z),Q=()=>new THREE.Quaternion(),X=V(1,0,0),ease=u=>u*u*(3-2*u);
// rotation taking the pair (a, b) to the pair (c, d): first vectors match exactly, second as closely as possible
const frame=(a,b)=>{const x=a.clone().normalize(),z=x.clone().cross(b).normalize(),y=z.clone().cross(x);return Q().setFromRotationMatrix(new THREE.Matrix4().makeBasis(x,y,z));},turn=(a,b,c,d)=>frame(c,d).multiply(frame(a,b).invert());
export const STRIDE=1.12;   // metres walked per full cycle (two steps)
const ON=.62;             // share of the cycle a foot spends on the ground
// One foot of the walk at phase p (0 = heel lands), stride scaled by a: ankle ahead of the hip, ankle height, foot pitch (+ is toe down), toe pitch.
function foot(p,a){const R=ON*STRIDE*a,F=.46*R,ground=w=>{const z=F-R*w,q=w<.16?-.3*a*(1-w/.16):w>.5?.85*a*((w-.5)/.5)**1.6:0,[y0,z0]=q<0?[-.15,-.05]:[-.12,.09],c=Math.cos(q),s=Math.sin(q);   // rolls over the heel, then over the ball of the foot
  return[z+z0-(y0*s+z0*c),y0*(1-c)+z0*s,q,Math.min(0,q)];};
 if(p<ON)return ground(p/ON);const u=(p-ON)/(1-ON),e=ground(1),b=ground(0),m=-STRIDE*a*(1-ON),k=u*u*(3-2*u);
 return[(1+2*u)*(1-u)**2*e[0]+u*(1-u)**2*m+k*b[0]+u*u*(u-1)*m,e[1]*(1-k)+b[1]*k+.055*a*Math.sin(Math.PI*u)**2,e[2]*(1-k)+b[2]*k,b[3]*k+.35*a*Math.sin(Math.PI*u)*(1-u)];}
export async function robson(data){const f=await new GLTFLoader().parseAsync(data,""),g=new THREE.Group();g.add(f.scene);const skins=[];f.scene.traverse(o=>{if(o.isMesh)skins.push(o.material);});
 // the pictures are decoded straight from the file: no blob: address, which strict pages block
 for(const skin of skins){const map=new THREE.Texture(await createImageBitmap(new Blob([await f.parser.getDependency("bufferView",skin.userData.picture)],{type:"image/jpeg"})));map.flipY=false;map.colorSpace=THREE.SRGBColorSpace;map.anisotropy=4;map.needsUpdate=true;skin.map=map;}g.updateMatrixWorld(true);const B={},R={};
 f.scene.traverse(o=>{if(o.isMesh){o.frustumCulled=false;const m=o.material;m.emissiveMap=m.map;m.emissive.set(0xffffff);m.emissiveIntensity=.38;}if(o.isBone){const p=V(),q=Q();o.matrixWorld.decompose(p,q,V());B[o.name]=o;R[o.name]={p,q,l:o.quaternion.clone(),up:o.parent.isBone?o.parent.name:null,pq:o.parent.getWorldQuaternion(Q())};}});
 const order=[];(function go(o){if(o.isBone)order.push(o.name);o.children.forEach(go);})(f.scene);
 const inv=R.Hips.pq.clone().invert(),unit=B.Hips.parent.getWorldScale(V()).x,base=B.Hips.parent.getWorldPosition(V());
 const len=(a,b)=>R[a].p.distanceTo(R[b].p),dir=(a,b)=>R[b].p.clone().sub(R[a].p),mouth=V(0,1.4,.1),MOUTH=V(0,1.558,.088);
 function pose({glass=null,sit=0,step=0,walk=0,wave=0,drink=0,lean=0,look=0,t=0,top=1,stride=1}){const e=ease(sit),W={},S={},up=1-e,ph=step/2/Math.PI,c1=walk*stride*Math.cos(step),s1=walk*stride*Math.sin(step),idle=up*(1-walk),sway=idle*Math.sin(t*.45+.6*Math.sin(t*.21));
  const H=R.Hips.p.clone();H.y+=(.865-H.y)*e+.0025*Math.sin(t*1.6)-.012*idle-walk*stride*(.034+.014*Math.cos(2*step));H.x+=.02*s1+.022*sway;
  const L=.42*Math.sin(Math.PI*e)+.04*e+lean+.045*walk,rot=(x,y,z)=>Q().setFromEuler(new THREE.Euler(x,y,z,"YXZ")),qp=rot(0,-.1*c1,.035*s1+.03*sway),qs=rot(L,.09*c1,-.02*s1-.025*sway),piv=H.clone().add(dir("Hips","Spine02").applyQuaternion(qp)),at=n=>dir("Spine02",n).applyQuaternion(qs).add(piv);
  S.Hips=qp.clone().multiply(R.Hips.q);S.Spine02=qs.clone().multiply(R.Spine02.q);const qh=Q().setFromEuler(new THREE.Euler(L*.25-.3*drink,look,0,"YXZ"));S.Head=qh.clone().multiply(R.Head.q);mouth.copy(MOUTH).sub(R.Head.p).applyQuaternion(qh).add(at("Head"));
  // two bones from joint a to a target, elbow or knee pointing along pole
  const limb=(a,b,c,from,to,pole,rest)=>{const l=len(a,b),m=len(b,c),d=to.clone().sub(from),n=clamp(d.length(),Math.abs(l-m)+.01,l+m-.004);d.normalize();const k=pole.clone().addScaledVector(d,-pole.dot(d)).normalize(),u=(l*l-m*m+n*n)/2/n,E=from.clone().addScaledVector(d,u).addScaledVector(k,Math.sqrt(Math.max(0,l*l-u*u))),T=from.clone().addScaledVector(d,n),bend=k.negate(),p=E.clone().sub(from),q=T.clone().sub(E);
   S[a]=turn(dir(a,b),rest,p,bend).multiply(R[a].q);S[b]=turn(dir(b,c),rest,q,bend).multiply(R[b].q);return q.normalize();};
  // point the hand (fingers, palm) and share the twist with the forearm
  const hand=(s,axis,fingers,palm)=>{const h=s+"Hand",a=s+"ForeArm",q=turn(V(s==="Right"?-1:1,0,0),V(0,-1,0),fingers,palm).multiply(R[h].q),r=q.clone().multiply(S[a].clone().multiply(R[h].l).invert());let w=2*Math.atan2(r.x*axis.x+r.y*axis.y+r.z*axis.z,r.w);w=Math.atan2(Math.sin(w),Math.cos(w));S[a].premultiply(Q().setFromAxisAngle(axis,w*.6));S[h]=q;};
  const AX={},rs=at("RightArm"),ls=at("LeftArm"),swing=x=>-x*c1,hang=(s,x)=>{const a=swing(x);return s.clone().add(V(x*(.045-.02*walk*Math.max(0,a)),-.468+.05*Math.abs(a)+.03*Math.max(0,a),.045+.2*a));},F=V(0,0,1);
  if(glass){const q=glass.q,f=V(.5+.3*drink,0,.87-.3*drink).normalize().applyQuaternion(q),y=V(0,1,0).applyQuaternion(q),p=y.clone().cross(f),wrist=glass.p.clone().addScaledVector(y,.105).addScaledVector(f,-.079).addScaledVector(p,-.069);const ax=limb("RightArm","RightForeArm","RightHand",rs,wrist,V(-.7,-1,-.2),F);hand("Right",ax,f,p);}
  else AX.Right=limb("RightArm","RightForeArm","RightHand",rs,hang(rs,-1).lerp(V(-.2,top+.06,.36),e),V(-.4,-.3,-1),F);
  const lw=hang(ls,1).lerp(V(.17,top+.035,.37),e).lerp(V(.44+.06*Math.sin(t*8),ls.y+.25,.14),wave),la=limb("LeftArm","LeftForeArm","LeftHand",ls,lw,V(.5+.4*wave,-.4-.6*wave,-1+wave),F);
  // idle hands hang with the palms towards the thighs
  const ease3=(a,b,k)=>a.lerp(b,ease(k)).normalize();if(!glass){const f=V(.05,-1,.14+.35*swing(-1)),q=V(1,.05,-.45);hand("Right",AX.Right,ease3(f,V(.55,0,.83),e),ease3(q,V(0,-1,0),e));}
  hand("Left",la,ease3(ease3(V(-.05,-1,.14+.35*swing(1)),V(-.55,0,.83),e),V(.12*Math.sin(t*8+.6),1,.05),wave),ease3(ease3(V(-1,.05,-.45),V(0,-1,0),e),V(0,0,1),wave));
  for(const[s,x]of[["Left",1],["Right",-1]]){const a=s+"UpLeg",n=s+"Foot",hip=dir("Hips",a).applyQuaternion(qp).add(H),r=R[n].p,[fz,fy,fq,ft]=foot(((ph+(x<0?.5:0))%1+1)%1,stride);
   // standing: feet a hand's width apart, one a little ahead; walking: just either side of the line he follows
   const to=V(x*.128,r.y,r.z+(x>0?.05:-.025)).lerp(V(x*.078,r.y+fy,R.Hips.p.z+fz),walk).lerp(V(x*.13,.41,.27),e),out=x*(.1*(1-walk)-.1*walk)*up;limb(a,s+"Leg",n,hip,to,V(x*(.12+.13*e),.25*e,1),V(0,0,-1));
   const y=rot(0,out,0);S[n]=y.clone().multiply(rot(.12*e+walk*fq,0,0)).multiply(R[n].q);S[s+"ToeBase"]=y.multiply(rot(.12*e+walk*ft,0,0)).multiply(R[s+"ToeBase"].q);}
  for(const n of order){const up=R[n].up,pq=up?W[up]:R[n].pq;W[n]=S[n]||pq.clone().multiply(R[n].l);B[n].quaternion.copy(pq).invert().multiply(W[n]);}
  const hp=H.sub(base).applyQuaternion(inv).divideScalar(unit);
  B.Hips.position.copy(hp);}
 return{g,mouth,pose};}
