// The race in the tunnelling room: n quantum runs (SSE) and n classical runs (Langevin) in the same well and heat bath.
// Same equations, start and "first crossing of x = 0" rule as test/tunnel_rates.py, which made data/tunnel-rates.json.
// Each frame holds, for every lane: density on the grid xs, then mean energy, chance of energy above the wall, ball position,
// cloud crossing time, that chance at the crossing, ball crossing time (times are 0 until it happens).
import {system,bath,sse,rng,ev} from "./open.js";
const M=34,DT=.004,G=.25,TOP=3,XM=Math.sqrt(Math.log(6)),F=x=>-x+6*x*Math.exp(-x*x);
export const EXTRA=6;
export function race({T,n,xs,every=10,seed=Date.now()}){const S=race.S||=system({V:x=>x*x/2+3*Math.exp(-x*x),M,nb:84}),W=S.waves(xs),R=rng(seed),step=sse(bath(S,G,T),DT,R,true),nx=xs.length,Z=nx+EXTRA;
 const q=[...Array(n)].map(()=>({s:S.coherent(-XM),t:0,up:0})),b=[...Array(n)].map(()=>({x:-XM,v:0,t:0})),e=Math.exp(-2*G*DT),k=Math.sqrt(T*(1-e*e));let t=0;
 const above=s=>{let u=0;for(let j=0;j<M;j++)if(S.E[j]>TOP)u+=s.r[j]**2+s.i[j]**2;return u;};
 return first=>{if(!first)for(let r=0;r<every;r++){t+=DT;for(const c of q){step(c.s);if(!c.t&&ev(S.X,c.s)[0]>0){c.t=t;c.up=above(c.s);}}
   for(const c of b){c.v+=.5*DT*F(c.x);c.x+=.5*DT*c.v;c.v=e*c.v+k*R.g();c.x+=.5*DT*c.v;c.v+=.5*DT*F(c.x);if(!c.t&&c.x>0)c.t=t;}}
  const f=new Float32Array(n*Z+1);f[n*Z]=t;q.forEach((c,l)=>{const o=l*Z,{r,i}=c.s;for(let a=0;a<nx;a++){let x=0,y=0;for(let j=0;j<M;j++){x+=r[j]*W[j][a];y+=i[j]*W[j][a];}f[o+a]=x*x+y*y;}
   let E=0;for(let j=0;j<M;j++)E+=S.E[j]*(r[j]**2+i[j]**2);f.set([E,above(c.s),b[l].x,c.t,c.up,b[l].t],o+nx);});return f;};}
if(typeof self!=="undefined"&&self.postMessage&&typeof document==="undefined"){let id=0,next=null;
 self.onmessage=({data:m})=>{if(m.T){id=m.id;next=race(m);const f=next(true);self.postMessage({id,frames:[f]},[f.buffer]);}
  if(m.more&&m.id===id&&next){const fs=[];for(let i=0;i<m.more;i++)fs.push(next());self.postMessage({id,frames:fs},fs.map(f=>f.buffer));}};}
