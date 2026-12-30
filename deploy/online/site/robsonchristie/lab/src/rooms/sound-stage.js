// The instrument in the sound room: a floor of keys, one pillar of two threads per matrix entry, and the two ear waves overhead.
// Every shape is drawn from the numbers handed to it: r and theta of each entry, and the note of each level.
import {THREE,GREEN,AMBER,PALE,VIOLET,basic,calm} from "../engine.js";
export const K=10,SP=1.16,Z0=.2,px=j=>(j-(K-1)/2)*SP,pz=i=>Z0-i*SP,LEFT=VIOLET,RIGHT=PALE;
const N=K*K,SEG=96;
export function instrument(c,hz){
 const M=new THREE.Matrix4(),col=new THREE.Color(),cG=new THREE.Color(GREEN),cV=new THREE.Color(VIOLET),cA=new THREE.Color(AMBER),dark=new THREE.Color(0x06140b);
 const many=(geo,mat)=>{const m=new THREE.InstancedMesh(geo,mat,N);m.frustumCulled=false;m.boundingSphere=new THREE.Sphere(new THREE.Vector3(0,1,pz(4.5)),14);c.add(m);return m;};
 // keys on the floor
 const keys=many(new THREE.BoxGeometry(1.02,.05,1.02),basic(0xffffff)),glow=c.add(new THREE.PlaneGeometry(K*SP+.3,K*SP+.3),basic(AMBER,{transparent:true,opacity:0,depthWrite:false}),0,.012,pz(4.5));glow.rotation.x=-Math.PI/2;
 for(let k=0;k<N;k++)keys.setMatrixAt(k,M.makeTranslation(px(k%K),.03,pz(k/K|0)));
 // glass column, rim and phase needle
 const tube=new THREE.CylinderGeometry(.44,.44,1,20,1,true);tube.translate(0,.5,0);const glassy=many(tube,new THREE.MeshBasicMaterial({transparent:true,opacity:.09,depthWrite:false,side:THREE.DoubleSide,blending:THREE.AdditiveBlending}));
 const rim=new THREE.RingGeometry(.4,.45,28);rim.rotateX(-Math.PI/2);const rims=many(rim,basic(0xffffff,{side:THREE.DoubleSide}));
 const nd=new THREE.BoxGeometry(.4,.03,.05);nd.translate(.2,0,0);const needles=many(nd,basic(PALE));
 for(let k=0;k<N;k++){const d=k%K===(k/K|0);col.copy(d?cG:cV);glassy.setColorAt(k,col);rims.setColorAt(k,col);keys.setColorAt(k,dark);}
 // two threads per pillar: left ear carries the row's note, right ear the column's. More turns per metre means a higher note.
 const g=new THREE.InstancedBufferGeometry(),p=[],ix=[];for(let s=0;s<=SEG;s++)p.push(-1,s/SEG,0,1,s/SEG,0);for(let s=0;s<SEG;s++){const a=2*s;ix.push(a,a+1,a+2,a+1,a+3,a+2);}
 g.setAttribute("position",new THREE.Float32BufferAttribute(p,3));g.setIndex(ix);g.instanceCount=2*N;
 const at=new Float32Array(2*N*4),live=new Float32Array(2*N*3),tint=new Float32Array(2*N*3);
 for(let k=0;k<N;k++)for(const e of[0,1]){const q=2*k+e,i=k/K|0,j=k%K;at.set([px(j),pz(i),0,e&&i!==j?-1:1],q*4);col.set(i===j?GREEN:e?RIGHT:LEFT);tint.set([col.r,col.g,col.b],q*3);}
 const aL=new THREE.InstancedBufferAttribute(live,3).setUsage(THREE.DynamicDrawUsage),aA=new THREE.InstancedBufferAttribute(at,4);g.setAttribute("at",aA);g.setAttribute("live",aL);g.setAttribute("tint",new THREE.InstancedBufferAttribute(tint,3));
 const um={now:{value:0}},threads=c.add(g,new THREE.ShaderMaterial({side:THREE.DoubleSide,uniforms:um,vertexShader:`attribute vec4 at;attribute vec3 live,tint;uniform float now;varying vec3 k;
  void main(){float h=live.x,y=position.y*h,a=at.w*(6.2832*at.z*y+live.y),r=.36+live.z*.05*sin(9.*y-now*14.);float w=.02*min(1.,h*3.)*(1.+live.z);k=tint*(.12+.88*smoothstep(.2,1.,h)+.5*live.z);
  gl_Position=projectionMatrix*modelViewMatrix*vec4(at.x+r*cos(a),.06+y+position.x*w,at.y-r*sin(a),1.);}`,fragmentShader:`varying vec3 k;void main(){gl_FragColor=vec4(k,1.);
  #include <colorspace_fragment>
  }`}));threads.frustumCulled=false;
 // lanes that light from a key to its two notes
 const lane=(color)=>c.add(new THREE.BoxGeometry(1,.02,1),basic(color,{transparent:true,opacity:0,depthWrite:false,blending:THREE.AdditiveBlending}),0,.075,0),rowLane=lane(LEFT),colLane=lane(RIGHT);
 // what the two ears receive: a 30 ms stretch of each signal, hung above the far edge
 const W=13,P=360,y0=5.45,zw=-11.6,sy=.72,tab=new Float32Array(K*P*2),strip=(color,o)=>{const b=new THREE.BufferGeometry(),v=new Float32Array(P*6),id=[];for(let n=0;n<P;n++){v[n*6]=v[n*6+3]=(n/(P-1)-.5)*W;if(n<P-1){const a=2*n;id.push(a,a+1,a+2,a+1,a+3,a+2);}}b.setAttribute("position",new THREE.BufferAttribute(v,3).setUsage(THREE.DynamicDrawUsage));b.setIndex(id);const m=c.add(b,basic(color,{side:THREE.DoubleSide,fog:false,...o}),0,y0,zw);m.frustumCulled=false;return{m,v};};
 const gap=strip(VIOLET,{transparent:true,opacity:.2,depthWrite:false}),wl=strip(LEFT),wr=strip(RIGHT);wr.m.position.z+=.03;const yl=new Float32Array(P),yr=new Float32Array(P),ear=new Float32Array(K*4);
 const line=(s,y)=>{const v=s.v,dx=W/(P-1);for(let n=0;n<P;n++){const a=y[Math.max(0,n-1)],b=y[Math.min(P-1,n+1)],m=(b-a)/(2*dx),l=.045/Math.hypot(1,m),x=(n/(P-1)-.5)*W;v[n*6]=x-m*l;v[n*6+1]=y[n]+l;v[n*6+3]=x+m*l;v[n*6+4]=y[n]-l;}s.m.geometry.attributes.position.needsUpdate=true;};
 const hs=new Float32Array(N),hit=new Float32Array(N),loud=new Float32Array(N);let heat=0,laneLife=0,ready=false;
 return{keys,glassy,hit,quit(){for(const m of[keys,glassy,rims,needles])m.dispose();},
  notes(){for(let k=0;k<N;k++)for(const e of[0,1])at[(2*k+e)*4+2]=hz(e?k%K:k/K|0)/250;aA.needsUpdate=true;for(let k=0;k<K;k++)for(let n=0;n<P;n++){const a=2*Math.PI*hz(k)*.03*n/(P-1);tab[(k*P+n)*2]=Math.sin(a);tab[(k*P+n)*2+1]=Math.cos(a);}ready=true;},
  strike(k,r){const i=k/K|0,j=k%K,x=px(0)-1,z=Z0+.75;hit[k]=1;loud[k]=r>0?1:.18;laneLife=1;rowLane.scale.set(px(j)-x,1,.16);rowLane.position.set((px(j)+x)/2,.075,pz(i));colLane.scale.set(.16,1,z-pz(i));colLane.position.set(px(j),.075,(z+pz(i))/2);rowLane.material.color.set(i===j?GREEN:LEFT);colLane.material.color.set(i===j?GREEN:RIGHT);rowLane.userData.a=r>0?.75:.12;},
  draw(dt,now,amp,th,played,under,warm,split){um.now.value=calm?0:now;heat+=((warm?1:0)-heat)*Math.min(1,dt*1.5);glow.material.opacity=.34*heat;
   laneLife=Math.max(0,laneLife-dt*1.1);rowLane.material.opacity=colLane.material.opacity=laneLife*(rowLane.userData.a||0);
   for(let k=0;k<N;k++){const i=k/K|0,j=k%K,d=i===j,h=.02+3.9*Math.pow(amp[k],.62),X=px(j),Z=pz(i);hs[k]+=(h-hs[k])*Math.min(1,dt*14);hit[k]=Math.max(0,hit[k]-dt*.9);const H=hs[k],b=hit[k]*loud[k];
    for(let e=0;e<2;e++){const q=(2*k+e)*3;live[q]=H;live[q+1]=d?0:th[k];live[q+2]=b;}
    glassy.setMatrixAt(k,M.makeScale(1,H,1).setPosition(X,.05,Z));rims.setMatrixAt(k,M.makeScale(1,1,1).setPosition(X,H+.06,Z));
    const s=!d&&amp[k]>.012?1:0,lit=Math.min(1,.08+5*amp[k])+b*.5;col.copy(d?cG:cV);rims.setColorAt(k,col.multiplyScalar(lit));glassy.setColorAt(k,col.multiplyScalar(.6));M.makeRotationY(th[k]).setPosition(X,H+.08,Z);if(!s)M.makeScale(0,0,0);needles.setMatrixAt(k,M);
    col.copy(d?cG:cV).multiplyScalar(Math.min(.5,.03+1.2*amp[k])+.5*b);if(played[k])col.lerp(cA,.42);if(k===under)col.lerp(cA,.3).addScalar(.06);keys.setColorAt(k,col);}
   aL.needsUpdate=true;keys.instanceColor.needsUpdate=rims.instanceColor.needsUpdate=glassy.instanceColor.needsUpdate=glassy.instanceMatrix.needsUpdate=rims.instanceMatrix.needsUpdate=needles.instanceMatrix.needsUpdate=true;
   if(!ready)return;
   // lower half of the matrix only (row >= column), as in the paper: left sum of r sin(2 pi f_row t + th), right sum of r sin(2 pi f_col t - th)
   ear.fill(0);for(let i=0;i<K;i++)for(let j=0;j<=i;j++){const k=i*K+j,x=amp[k]*Math.cos(th[k]),y=i===j?0:amp[k]*Math.sin(th[k]);ear[i*4]+=x;ear[i*4+1]+=y;ear[j*4+2]+=x;ear[j*4+3]-=y;}
   yl.fill(0);yr.fill(0);for(let k=0;k<K;k++){const a=ear[k*4],b=ear[k*4+1],e=ear[k*4+2],f=ear[k*4+3];for(let n=0;n<P;n++){const s=tab[(k*P+n)*2],o=tab[(k*P+n)*2+1];yl[n]+=sy*(a*s+b*o);yr[n]+=sy*(e*s+f*o);}}
   line(wl,yl);line(wr,yr);for(let n=0;n<P;n++){gap.v[n*6+1]=yl[n];gap.v[n*6+4]=yr[n];}gap.m.geometry.attributes.position.needsUpdate=true;
   const m=Math.max(0,1-split*2.5);wl.m.material.color.set(LEFT).lerp(cG,m);wr.m.material.color.set(RIGHT).lerp(cG,m);}};}
