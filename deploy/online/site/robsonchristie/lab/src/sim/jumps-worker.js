// Averages of many jump runs and many noise runs, for comparison with the exact average (arXiv:2203.11530).
// Also averages the maps themselves: the Wigner function of the mean density matrix, at NF times, after each count in STOPS.
import {oscillator,squeezed,jumps,sse,rng,ev} from "./open.js";
export const NG=54,LIM=4.8,NF=201,STOPS=[1,3,10,30,100,200];
const DX=2*LIM/(NG-1),NY=30,NP=NG+2*NY;
// Wigner function of a density matrix in the Fock basis, on the room's grid (same sum as for one run).
export function wignerOf(M){const f=new Float64Array(M*NP),co=new Float64Array(NG*NY),si=new Float64Array(NG*NY),A=new Float64Array(M*NP),B=new Float64Array(M*NP);
 for(let q=0;q<NP;q++){const x=-LIM+(q-NY)*DX;let a=0,b=Math.PI**-.25*Math.exp(-x*x/2);for(let k=0;k<M;k++){f[k*NP+q]=b;const t=Math.sqrt(2/(k+1))*x*b-Math.sqrt(k/(k+1))*a;a=b;b=t;}}
 for(let j=0;j<NG;j++)for(let y=0;y<NY;y++){const p=-LIM+j*DX;co[j*NY+y]=2*Math.cos(2*p*y*DX);si[j*NY+y]=2*Math.sin(2*p*y*DX);}
 return(r,i,o,out,at)=>{A.fill(0);B.fill(0);for(let k=0;k<M;k++)for(let l=0;l<M;l++){const u=r[o+k*M+l],v=i[o+k*M+l];for(let q=0,a=k*NP,b=l*NP;q<NP;q++,a++,b++){A[a]+=u*f[b];B[a]+=v*f[b];}}
  const cr=new Float64Array(NY),ci=new Float64Array(NY);for(let c=0;c<NG;c++){for(let y=0;y<NY;y++){const u=c+NY+y,d=c+NY-y;let p=0,q=0;for(let k=0;k<M;k++){p+=f[k*NP+d]*A[k*NP+u];q+=f[k*NP+d]*B[k*NP+u];}cr[y]=p;ci[y]=q;}
   for(let j=0;j<NG;j++){let w=cr[0];for(let y=1;y<NY;y++)w+=cr[y]*co[j*NY+y]-ci[y]*si[j*NY+y];out[at+j*NG+c]=w*DX/Math.PI;}}};}
export function average({id,kind,n,seed},post){const M=40,DT=.02,T=20,NS=101,sub=Math.round(T/DT/(NF-1)),B=oscillator(M,.2,kind),s0=squeezed(M,2,2),R=rng(seed),J=new Float64Array(NS),D=new Float64Array(NS),step=sse(B,DT,R,true),mm=M*M,W=wignerOf(M);
 const rho=()=>({r:new Float64Array(NF*mm),i:new Float64Array(NF*mm)}),RJ=rho(),RD=rho();
 const put=(C,k,s)=>{for(let a=0,o=k*mm;a<M;a++)for(let b=0;b<M;b++,o++){C.r[o]+=s.r[a]*s.r[b]+s.i[a]*s.i[b];C.i[o]+=s.i[a]*s.r[b]-s.r[a]*s.i[b];}};
 for(let j=1;j<=n;j++){for(const[A,C,f]of[[J,RJ,jumps(B,DT,R)],[D,RD,step]]){const s={r:s0.r.slice(),i:s0.i.slice()};for(let k=0;k<NF;k++){if(k)for(let q=0;q<sub;q++)f(s);put(C,k,s);if(k%2===0)A[k/2]+=ev(B.X,s)[0];}}
  const stop=STOPS.includes(j)||j===n;let hills;if(stop){hills=[RJ,RD].map(C=>{const o=new Float32Array(NF*NG*NG);for(let k=0;k<NF;k++)W(C.r,C.i,k*mm,o,k*NG*NG);for(let q=0;q<o.length;q++)o[q]/=j;return o;});}
  if(stop||j%10===0)post({id,n:j,jump:J.map(v=>v/j),noise:D.map(v=>v/j),hills,done:j===n},hills?.map(h=>h.buffer));}}
if(typeof WorkerGlobalScope!=="undefined"&&self instanceof WorkerGlobalScope)onmessage=e=>average(e.data,(m,t)=>postMessage(m,{transfer:t||[]}));
