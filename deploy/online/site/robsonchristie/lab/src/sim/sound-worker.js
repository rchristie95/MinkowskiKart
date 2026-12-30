// Density matrix of the double well of arXiv:2412.17045 in its energy basis: V = 0.05 x^4 - 0.35 x^2, gamma = 0.1, kT = 0.5.
import {system,bath,sse,master,pure,rng} from "./open.js";
const M=20,K=10;let S=null,job=0;
onmessage=({data:m})=>{if(m.stop){job=0;return;}S||=system({V:x=>.05*x**4-.35*x*x,M,nb:70});postMessage({id:m.id,E:S.E.slice(0,K)});job=m.id;
 const g=m.mode==="closed"?0:.1,B=bath(S,g,.5),DT=.02,every=5,s=m.packet?S.coherent(-1.87):{r:new Float64Array(M),i:new Float64Array(M)};if(!m.packet){s.r[0]=Math.SQRT1_2;s.r[1]=-Math.SQRT1_2;}
 const R=rng(m.seed),one=m.mode==="one"?sse(B,DT,R,false):null,avg=m.mode==="bath"?master(B,DT):null;let r=pure(s),t=0,n=0;const total=Math.round(m.T/DT/every);
 const send=()=>{const a=new Float32Array(K*K),b=new Float32Array(K*K);let p=0;for(let i=0;i<M*M;i++)p+=r.r[i]**2+r.i[i]**2;for(let i=0;i<K;i++)for(let j=0;j<K;j++){a[i*K+j]=r.r[i*M+j];b[i*K+j]=r.i[i*M+j];}postMessage({id:m.id,n,t,a,b,purity:p},[a.buffer,b.buffer]);};send();
 const go=()=>{if(job!==m.id)return;for(let q=0;q<20&&n<total;q++){if(m.mode==="closed"){t+=DT*every;const u={r:new Float64Array(M),i:new Float64Array(M)};for(let k=0;k<M;k++){const c=Math.cos(S.E[k]*t),d=-Math.sin(S.E[k]*t);u.r[k]=s.r[k]*c-s.i[k]*d;u.i[k]=s.r[k]*d+s.i[k]*c;}r=pure(u);}
   else for(let k=0;k<every;k++){t+=DT;if(one){one(s);if(k===every-1)r=pure(s);}else avg(r);}n++;send();}if(n<total)setTimeout(go,0);else postMessage({id:m.id,done:true});};setTimeout(go,0);};
