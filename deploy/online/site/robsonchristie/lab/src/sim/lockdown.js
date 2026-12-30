// Cosmic Lockdown (arXiv:2512.14204): GKLS equation and SSE trajectories on a position grid.
// Same conventions as Markov_LindbladX_ExpStep_1000.m: hbar=1, mu=0.5, b3=0.025, b4=0.13,
// N from -2 to 1, unitary before N=-1 (where the dephasing rate is negligible).
// Split-operator steps: kinetic term by FFT; potential and dephasing are exact in position.
export const MU = 0.5, B3 = 0.025, B4 = 0.13, N0 = -2, N1 = 1, NOPEN = -1, NREF = 0.3;
export const V = x => -0.5*MU*MU*x*x + 2*B3*MU/3*x*x*x + (B4*B4-B3*B3)/4*x*x*x*x;
export const GAMMA = lam => 131*Math.PI*lam*lam/(512*MU**5);      // times e^{6N}
export const PHI_TRUE = -MU/(B4-B3), PHI_FALSE = MU/(B4+B3);

function makeFFT(n) {                       // in-place radix-2 on (re,im) at an offset
  const cos = new Float64Array(n/2), sin = new Float64Array(n/2), rev = new Uint32Array(n);
  for (let i=0;i<n/2;i++){cos[i]=Math.cos(2*Math.PI*i/n);sin[i]=Math.sin(2*Math.PI*i/n);}
  const bits = Math.log2(n);
  for (let i=0;i<n;i++){let r=0;for(let b=0;b<bits;b++) if(i>>b&1) r|=1<<(bits-1-b);rev[i]=r;}
  return (re,im,o,inv) => {
    for (let i=0;i<n;i++){const j=rev[i];if(j>i){let t=re[o+i];re[o+i]=re[o+j];re[o+j]=t;t=im[o+i];im[o+i]=im[o+j];im[o+j]=t;}}
    for (let i=o;i<o+n;i+=2){const a=re[i],b=im[i],c=re[i+1],d=im[i+1];re[i]=a+c;im[i]=b+d;re[i+1]=a-c;im[i+1]=b-d;}
    for (let s=4;s<=n;s<<=1){const h=s>>1,q=n/s;
      for (let k=0;k<h;k++){const c=cos[k*q],d=inv?sin[k*q]:-sin[k*q];
        for (let i=o+k;i<o+n;i+=s){const j=i+h,x=re[j]*c-im[j]*d,y=re[j]*d+im[j]*c;re[j]=re[i]-x;im[j]=im[i]-y;re[i]+=x;im[i]+=y;}}}
    if (inv) for (let i=o;i<o+n;i++){re[i]/=n;im[i]/=n;}
  };
}
const grid = (n,L) => { const dx=2*L/n, x=new Float64Array(n), k2=new Float64Array(n), v=new Float64Array(n);
  for (let i=0;i<n;i++){x[i]=(i-n/2)*dx;v[i]=V(x[i]);const k=(i<n/2?i:i-n)*Math.PI/L;k2[i]=k*k;} return {n,L,dx,x,k2,v,fft:makeFFT(n)}; };

const BIG = grid(1024,64), MID = grid(256,16), FINE = grid(256,8);

let ground;                                  // ground state of K(N=-2), by imaginary time
function groundState() {
  if (ground) return ground;
  const g=BIG,a2=Math.exp(3*N0),re=new Float64Array(g.n),im=new Float64Array(g.n);
  for (let i=0;i<g.n;i++) re[i]=Math.exp(-g.x[i]*g.x[i]/400);
  for (const [dt,m] of [[.08,900],[.01,600]]) for (let s=0;s<m;s++) {
    for (let i=0;i<g.n;i++){const w=Math.exp(-.5*dt*a2*g.v[i]);re[i]*=w;im[i]*=w;}
    g.fft(re,im,0,false); for (let i=0;i<g.n;i++){const w=Math.exp(-.5*dt*g.k2[i]/a2);re[i]*=w;im[i]*=w;} g.fft(re,im,0,true);
    let z=0; for (let i=0;i<g.n;i++){const w=Math.exp(-.5*dt*a2*g.v[i]);re[i]*=w;im[i]*=w;z+=re[i]*re[i]+im[i]*im[i];}
    z=1/Math.sqrt(z*g.dx); for (let i=0;i<g.n;i++){re[i]*=z;im[i]*=z;}
  }
  return ground={re,im};
}
const stepFor = (N,H) => Math.max(.0004, Math.min(.004, .06*H*Math.exp(-3*Math.max(N,-.6))*8, .012*Math.sqrt(H)));

function psiStep(g,re,im,N,dt,H) {
  const a2=Math.exp(3*(N+dt/2)),n=g.n;
  const kick=()=>{for(let i=0;i<n;i++){const p=-.5*dt*a2*g.v[i]/H,c=Math.cos(p),s=Math.sin(p),a=re[i],b=im[i];re[i]=a*c-b*s;im[i]=a*s+b*c;}};
  kick(); g.fft(re,im,0,false);
  for(let i=0;i<n;i++){const p=-.5*dt*g.k2[i]/(a2*H),c=Math.cos(p),s=Math.sin(p),a=re[i],b=im[i];re[i]=a*c-b*s;im[i]=a*s+b*c;}
  g.fft(re,im,0,true); kick();
}
// Halve the box at fixed n: spectral interpolation to 2n points, keep the middle half.
const up=makeFFT(512),tr=new Float64Array(512),ti=new Float64Array(512);
function refineLine(g,re,im,o){const n=g.n,h=n/2,a=new Float64Array(n),b=new Float64Array(n);
  for(let i=0;i<n;i++){a[i]=re[o+i];b[i]=im[o+i];} g.fft(a,b,0,false); tr.fill(0);ti.fill(0);
  for(let i=0;i<h;i++){tr[i]=2*a[i];ti[i]=2*b[i];tr[2*n-h+i]=2*a[h+i];ti[2*n-h+i]=2*b[h+i];}
  up(tr,ti,0,true); for(let i=0;i<n;i++){re[o+i]=tr[i+h];im[o+i]=ti[i+h];}}

const DISP=181, XMAX=9;                      // output density on phi = -9..9
function sample(g,f){const o=new Float32Array(DISP);for(let i=0;i<DISP;i++){const x=-XMAX+2*XMAX*i/(DISP-1),u=(x+g.L)/g.dx,j=Math.floor(u);
  o[i]=j<0||j>=g.n-1?0:Math.max(0,f[j]+(u-j)*(f[j+1]-f[j]));}return o;}
// The right-well weight uses half of the x=0 point, as a trapezoid would.
const right=(g,f)=>{let s=.5*f[g.n/2];for(let i=g.n/2+1;i<g.n;i++)s+=f[i];return s*g.dx;};
function report(g,f,extra){let z=0,m=0,q=0;for(let i=0;i<g.n;i++){z+=f[i];m+=f[i]*g.x[i];q+=f[i]*g.x[i]*g.x[i];}
  z*=g.dx;m*=g.dx/z;q*=g.dx/z;return{rho:sample(g,f),pFalse:right(g,f)/z,mean:m,variance:q-m*m,...extra};}

const MAPN=64, MAPX=8;                       // |rho(x,y)| picture on phi = -8..8
function coherence(g,R,I){const o=new Float32Array(MAPN*MAPN),n=g.n,ix=[];
  for(let i=0;i<MAPN;i++)ix.push(Math.min(n-1,Math.round((-MAPX+2*MAPX*(i+.5)/MAPN+g.L)/g.dx)));
  for(let i=0;i<MAPN;i++)for(let j=0;j<MAPN;j++){const k=ix[i]*n+ix[j];o[i*MAPN+j]=Math.hypot(R[k],I[k]);}return o;}

// onFrame({N, rho, pFalse, mean, variance, purity, map}); return false from it to stop.
export function run({H=.5,lam=.05,mode="all",frames=151,seed=1,refine=1},onFrame) {
  const gs=groundState(); let g=BIG,re=gs.re.slice(),im=gs.im.slice(),N=N0,f=0,R,I;
  const dN=(N1-N0)/(frames-1),abs2=()=>re.map((a,i)=>a*a+im[i]*im[i]);
  let s=seed>>>0; const u=()=>{s=s+0x6D2B79F5|0;let t=Math.imul(s^s>>>15,1|s);t=t+Math.imul(t^t>>>7,61|t)^t;return((t^t>>>14)>>>0)/4294967296;};
  const gauss=()=>Math.sqrt(-2*Math.log(1-u()))*Math.cos(2*Math.PI*u());
  const G=GAMMA(lam);
  const emit=()=>{ let e;
    if(!R){const map=new Float32Array(MAPN*MAPN),ps=[];for(let i=0;i<MAPN;i++){const k=Math.min(g.n-1,Math.round((-MAPX+2*MAPX*(i+.5)/MAPN+g.L)/g.dx));ps.push(Math.hypot(re[k],im[k]));}
      for(let i=0;i<MAPN;i++)for(let j=0;j<MAPN;j++)map[i*MAPN+j]=ps[i]*ps[j]; e=report(g,abs2(),{purity:1,map});}
    else{const d=new Float64Array(g.n);let p=0;for(let i=0;i<g.n;i++)d[i]=R[i*g.n+i];for(let i=0;i<R.length;i++)p+=R[i]*R[i]+I[i]*I[i];
      e=report(g,d,{purity:p*g.dx*g.dx,map:coherence(g,R,I)});}
    return onFrame({N:N0+f*dN,index:f++,...e})!==false; };
  if(!emit())return;
  while(f<frames){const target=N0+f*dN;
    while(N<target-1e-12){
      if(g===BIG&&N>=NOPEN-1e-9){                       // same spacing: crop the box
        const o=BIG.n/2-MID.n/2;re=re.slice(o,o+MID.n);im=im.slice(o,o+MID.n);g=MID;
        let z=0;for(let i=0;i<g.n;i++)z+=re[i]**2+im[i]**2;z=1/Math.sqrt(z*g.dx);for(let i=0;i<g.n;i++){re[i]*=z;im[i]*=z;}
        if(mode==="all"){R=new Float64Array(g.n*g.n);I=new Float64Array(g.n*g.n);
          for(let i=0;i<g.n;i++)for(let j=0;j<g.n;j++){R[i*g.n+j]=re[i]*re[j]+im[i]*im[j];I[i*g.n+j]=im[i]*re[j]-re[i]*im[j];}}
      } else if(g===MID&&N>=NREF-1e-9){
        if(R){for(let i=0;i<g.n;i++)refineLine(g,R,I,i*g.n);dagger(R,I,g.n);for(let i=0;i<g.n;i++)refineLine(g,R,I,i*g.n);dagger(R,I,g.n);}
        else refineLine(g,re,im,0); g=FINE;}
      const stop=g===BIG?Math.min(target,NOPEN):g===MID?Math.min(target,NREF):target;
      let dt=stepFor(N,H)/refine; const m=Math.max(1,Math.ceil((stop-N)/dt-1e-9)); dt=(stop-N)/m;
      if(R)rhoStep(g,R,I,N,dt,H,G);
      else{psiStep(g,re,im,N,dt,H);
        if(g!==BIG&&G>0){const r=G*Math.exp(6*(N+dt/2)),w=Math.sqrt(r*dt)*gauss();let z=0,m1=0;
          for(let i=0;i<g.n;i++){const p=re[i]**2+im[i]**2;z+=p;m1+=p*g.x[i];}m1/=z;z=0;
          for(let i=0;i<g.n;i++){const d=g.x[i]-m1,k=Math.exp(w*d-r*dt*d*d);re[i]*=k;im[i]*=k;z+=re[i]**2+im[i]**2;}
          z=1/Math.sqrt(z*g.dx);for(let i=0;i<g.n;i++){re[i]*=z;im[i]*=z;}}}
      N=Math.abs(N+dt-stop)<1e-10?stop:N+dt;
    }
    if(!emit())return;}
}
function dagger(R,I,n){for(let i=0;i<n;i++){I[i*n+i]=-I[i*n+i];for(let j=0;j<i;j++){const a=i*n+j,b=j*n+i;let t=R[a];R[a]=R[b];R[b]=t;t=I[a];I[a]=-I[b];I[b]=-t;}}}
function rhoStep(g,R,I,N,dt,H,G){
  const n=g.n,a2=Math.exp(3*(N+dt/2)),r=.25*dt*G*a2*a2,pc=new Float64Array(n),ps=new Float64Array(n),kc=new Float64Array(n),ks=new Float64Array(n),dec=new Float64Array(n);
  for(let i=0;i<n;i++){let p=-.5*dt*a2*g.v[i]/H;pc[i]=Math.cos(p);ps[i]=Math.sin(p);p=.5*dt*g.k2[i]/(a2*H);kc[i]=Math.cos(p);ks[i]=Math.sin(p);dec[i]=Math.exp(-r*(i*g.dx)**2);}
  const kick=()=>{for(let i=0;i<n;i++)for(let j=0;j<n;j++){const k=i*n+j,d=dec[Math.abs(i-j)],c=(pc[i]*pc[j]+ps[i]*ps[j])*d,s=(ps[i]*pc[j]-pc[i]*ps[j])*d,a=R[k],b=I[k];R[k]=a*c-b*s;I[k]=a*s+b*c;}};
  // rho -> U rho U^dag: act with conj(U) along rows, dagger, act again, dagger. The two daggers restore the order.
  const lines=()=>{for(let i=0;i<n;i++){const o=i*n;g.fft(R,I,o,true);for(let j=0;j<n;j++){const q=o+j,a=R[q],b=I[q];R[q]=a*kc[j]-b*ks[j];I[q]=a*ks[j]+b*kc[j];}g.fft(R,I,o,false);}};
  kick();lines();dagger(R,I,n);lines();dagger(R,I,n);kick();
}
