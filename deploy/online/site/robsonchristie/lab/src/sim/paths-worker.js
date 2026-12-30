// Rare crossings in the quartic well of arXiv:2411.00490: V = 0.01 x^4 - 0.35 x^2, gamma = 0.25, real-noise SSE.
import {system,bath,sse,rng,ev,norm,eigh} from "./open.js";
const M=28,DT=.004,TF=15,NS=76,ST=Math.round(TF/(NS-1)/DT),XM=Math.sqrt(17.5),SPLIT=2.2,VB=3.0625;let S,Q,cur=null,B,Bt=null;
const init=()=>{if(S)return;S=system({V:x=>.01*x**4-.35*x*x,M,nb:80});Q=eigh(S.X.r,M);};
const point=(s,o,k)=>{o[2*k]=ev(S.X,s)[0];o[2*k+1]=ev(S.P,s)[0];},copy=s=>({r:s.r.slice(),i:s.i.slice()}),conj=s=>({r:s.r.slice(),i:s.i.map(v=>-v)});
const kick=(s,d)=>{const r=new Float64Array(M),i=new Float64Array(M),V=Q.V;for(let e=0;e<M;e++){let a=0,b=0;for(let k=0;k<M;k++){a+=V[k*M+e]*s.r[k];b+=V[k*M+e]*s.i[k];}const c=Math.cos(d*Q.E[e]),q=Math.sin(d*Q.E[e]),x=a*c-b*q,y=a*q+b*c;for(let k=0;k<M;k++){r[k]+=V[k*M+e]*x;i[k]+=V[k*M+e]*y;}}return norm({r,i});};
const weight=(s,T)=>{let z=0;for(let k=0;k<M;k++)z+=(s.r[k]**2+s.i[k]**2)*Math.exp(-(S.E[k]-S.E[0])/T);return z;};
// Run forwards and backwards from a state at slice k. Backwards uses the time-reversed (conjugate) state, as in the paper.
function grow(s,k,step){const st=Array(NS);st[k]=copy(s);let a=copy(s);for(let j=k+1;j<NS;j++){for(let q=0;q<ST;q++)step(a);st[j]=copy(a);}a=conj(s);for(let j=k-1;j>=0;j--){for(let q=0;q<ST;q++)step(a);st[j]=conj(a);}const o=new Float32Array(2*NS);st.forEach((s,j)=>point(s,o,j));return{st,o};}
const joins=o=>o[0]<-SPLIT&&o[2*NS-2]>SPLIT;
onmessage=({data:m})=>{init();const T=m.TB*VB,R=rng(m.seed);if(Bt!==T){B=bath(S,.25,T);Bt=T;cur=null;}const step=sse(B,DT,R,false);
 if(m.cmd==="launch"){for(let j=0;j<m.n;j++){const s=S.coherent(-XM),o=new Float32Array(2*NS);point(s,o,0);let hit=false;for(let k=1;k<NS;k++){for(let q=0;q<ST;q++)step(s);point(s,o,k);if(o[2*k]>SPLIT)hit=true;}postMessage({id:m.id,path:o,hit},[o.buffer]);}postMessage({id:m.id,done:true});return;}
 if(m.cmd==="shoot"){let tries=0;
  if(!cur)for(let j=0;j<400&&!cur;j++){tries++;const g=grow(S.coherent(0),Math.floor(NS/2),step);if(joins(g.o)){cur=g;postMessage({id:m.id,first:true,tries,path:g.o.slice(),k:Math.floor(NS/2)});}}
  if(!cur){postMessage({id:m.id,fail:true,done:true});return;}
  for(let j=0;j<m.n;j++){const k=8+Math.floor(R.u()*(NS-16)),old=cur.st[k],s=kick(old,R.g()*.35*Math.sqrt(T)),g=grow(s,k,step),ok=joins(g.o)&&R.u()<weight(s,T)/weight(old,T);const o=g.o.slice();if(ok)cur=g;postMessage({id:m.id,shot:true,ok,path:o,k});}
  postMessage({id:m.id,done:true});}};
