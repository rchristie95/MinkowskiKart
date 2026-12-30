// Open quantum systems in a truncated energy basis: Lindblad averages, SSE and jump trajectories.
// Units hbar = m = 1. Heat-bath model of Breuer and Petruccione used in arXiv:2312.12101, 2411.00490, 2412.17045:
// H_g = H + (g/2)(XP+PX), L = sqrt(4 g kT) X + i sqrt(g/(4 kT)) P.
export function rng(seed){let s=seed>>>0;const u=()=>{s=s+0x6D2B79F5|0;let t=Math.imul(s^s>>>15,1|s);t=t+Math.imul(t^t>>>7,61|t)^t;return((t^t>>>14)>>>0)/4294967296;};
 let keep=null;const g=()=>{if(keep!==null){const k=keep;keep=null;return k;}const r=Math.sqrt(-2*Math.log(1-u())),a=2*Math.PI*u();keep=r*Math.sin(a);return r*Math.cos(a);};return{u,g};}
// Eigenvalues and vectors of a real symmetric matrix (cyclic Jacobi). Columns of V are eigenvectors.
export function eigh(A,n){const a=Float64Array.from(A),v=new Float64Array(n*n);for(let i=0;i<n;i++)v[i*n+i]=1;
 for(let sweep=0;sweep<40;sweep++){let off=0;for(let i=0;i<n;i++)for(let j=0;j<i;j++)off+=a[i*n+j]**2;if(off<1e-20)break;
  for(let p=0;p<n-1;p++)for(let q=p+1;q<n;q++){const x=a[p*n+q];if(Math.abs(x)<1e-15)continue;const th=(a[q*n+q]-a[p*n+p])/(2*x),t=(th<0?-1:1)/(Math.abs(th)+Math.sqrt(th*th+1)),c=1/Math.sqrt(t*t+1),s=t*c;
   for(let k=0;k<n;k++){const y=a[k*n+p],z=a[k*n+q];a[k*n+p]=c*y-s*z;a[k*n+q]=s*y+c*z;}
   for(let k=0;k<n;k++){const y=a[p*n+k],z=a[q*n+k];a[p*n+k]=c*y-s*z;a[q*n+k]=s*y+c*z;}
   for(let k=0;k<n;k++){const y=v[k*n+p],z=v[k*n+q];v[k*n+p]=c*y-s*z;v[k*n+q]=s*y+c*z;}}}
 const ix=[...Array(n).keys()].sort((i,j)=>a[i*n+i]-a[j*n+j]),V=new Float64Array(n*n);ix.forEach((o,c)=>{for(let k=0;k<n;k++)V[k*n+c]=v[k*n+o];});return{E:Float64Array.from(ix,i=>a[i*n+i]),V};}
export const mat=n=>({n,r:new Float64Array(n*n),i:new Float64Array(n*n)});
export function mul(A,B,C=mat(A.n)){const n=A.n;C.r.fill(0);C.i.fill(0);for(let i=0;i<n;i++)for(let k=0;k<n;k++){const a=A.r[i*n+k],b=A.i[i*n+k];if(a===0&&b===0)continue;for(let j=0;j<n;j++){const c=B.r[k*n+j],d=B.i[k*n+j];C.r[i*n+j]+=a*c-b*d;C.i[i*n+j]+=a*d+b*c;}}return C;}
export const dag=A=>{const n=A.n,C=mat(n);for(let i=0;i<n;i++)for(let j=0;j<n;j++){C.r[i*n+j]=A.r[j*n+i];C.i[i*n+j]=-A.i[j*n+i];}return C;};
export const lin=(...ts)=>{const C=mat(ts[0][1].n);for(const[a,A,b=0]of ts)for(let k=0;k<C.r.length;k++){C.r[k]+=a*A.r[k]-b*A.i[k];C.i[k]+=a*A.i[k]+b*A.r[k];}return C;};
export function expm(A){const n=A.n;let m=0;for(let i=0;i<n;i++){let s=0;for(let j=0;j<n;j++)s+=Math.hypot(A.r[i*n+j],A.i[i*n+j]);m=Math.max(m,s);}const k=Math.max(0,Math.ceil(Math.log2(m))+3),B=lin([2**-k,A]);
 let S=mat(n),T=mat(n);for(let i=0;i<n;i++)S.r[i*n+i]=T.r[i*n+i]=1;for(let q=1;q<13;q++){T=lin([1/q,mul(T,B)]);S=lin([1,S],[1,T]);}for(let q=0;q<k;q++)S=mul(S,S);return S;}
// X, P, X^2, P^2, XP+PX as real / imaginary parts in the Fock basis of size n (products taken before truncation).
function fock(n){const N=n+4,X=mat(N),P=mat(N);for(let k=1;k<N;k++){const s=Math.sqrt(k/2);X.r[(k-1)*N+k]=X.r[k*N+k-1]=s;P.i[(k-1)*N+k]=-s;P.i[k*N+k-1]=s;}
 const cut=A=>{const C=mat(n);for(let i=0;i<n;i++)for(let j=0;j<n;j++){C.r[i*n+j]=A.r[i*N+j];C.i[i*n+j]=A.i[i*N+j];}return C;},XP=mul(X,P),X2=mul(X,X);return{X:cut(X),P:cut(P),X2:cut(X2),X4:cut(mul(X2,X2)),P2:cut(mul(P,P)),XP:cut(lin([1,XP],[1,dag(XP)])),Xbig:X,N};}
// A particle in V(x). Keeps the lowest M energy levels of a basis of nb Fock states.
export function system({V,M,nb=70}){const F=fock(nb),N=F.N,e=eigh(F.Xbig.r,N),H=new Float64Array(nb*nb),v=Float64Array.from(e.E,V);
 for(let i=0;i<nb;i++)for(let j=0;j<=i;j++){let s=0;for(let k=0;k<N;k++)s+=e.V[i*N+k]*v[k]*e.V[j*N+k];H[i*nb+j]=H[j*nb+i]=s+.5*F.P2.r[i*nb+j];}
 const h=eigh(H,nb),W=h.V;for(let c=0;c<M;c++){let s=0;for(let k=0;k<nb;k++)s+=W[k*nb+c]*(k%2?1:1)*(1+k*.01);if(s<0)for(let k=0;k<nb;k++)W[k*nb+c]*=-1;}
 const to=A=>{const C=mat(M),t=new Float64Array(nb*M*2);for(let i=0;i<nb;i++)for(let c=0;c<M;c++){let x=0,y=0;for(let k=0;k<nb;k++){x+=A.r[i*nb+k]*W[k*nb+c];y+=A.i[i*nb+k]*W[k*nb+c];}t[2*(i*M+c)]=x;t[2*(i*M+c)+1]=y;}
  for(let a=0;a<M;a++)for(let c=0;c<M;c++){let x=0,y=0;for(let k=0;k<nb;k++){x+=W[k*nb+a]*t[2*(k*M+c)];y+=W[k*nb+a]*t[2*(k*M+c)+1];}C.r[a*M+c]=x;C.i[a*M+c]=y;}return C;};
 return{M,nb,E:h.E.slice(0,M),W,X:to(F.X),P:to(F.P),X2:to(F.X2),P2:to(F.P2),XP:to(F.XP),
  // coherent state centred at (x,p), and one unit-width Gaussian per well
  coherent(x,p=0){const r=new Float64Array(M),i=new Float64Array(M);let a=Math.exp(-(x*x+p*p)/4),b=0;const ar=x/Math.SQRT2,ai=p/Math.SQRT2;for(let k=0;k<nb;k++){for(let c=0;c<M;c++){r[c]+=W[k*nb+c]*a;i[c]+=W[k*nb+c]*b;}const s=1/Math.sqrt(k+1),t=(a*ar-b*ai)*s;b=(a*ai+b*ar)*s;a=t;}return norm({r,i});},
  // energy eigenfunctions on a list of x values: phi[c][k]
  waves(xs){const o=[];for(let c=0;c<M;c++)o.push(new Float32Array(xs.length));xs.forEach((x,q)=>{let a=0,b=Math.PI**-.25*Math.exp(-x*x/2);for(let k=0;k<nb;k++){for(let c=0;c<M;c++)o[c][q]+=W[k*nb+c]*b;const t=Math.sqrt(2/(k+1))*x*b-Math.sqrt(k/(k+1))*a;a=b;b=t;}});return o;}};}
export function norm(s){let z=0;for(let k=0;k<s.r.length;k++)z+=s.r[k]**2+s.i[k]**2;z=1/Math.sqrt(z);for(let k=0;k<s.r.length;k++){s.r[k]*=z;s.i[k]*=z;}return s;}
export function bath(sys,g,kT){const M=sys.M,a=Math.sqrt(4*g*kT),b=Math.sqrt(g/(4*kT)),H=lin([g/2,sys.XP]);for(let k=0;k<M;k++)H.r[k*M+k]+=sys.E[k];
 const one=mat(M);for(let k=0;k<M;k++)one.r[k*M+k]=1;return{M,H,L:lin([a,sys.X],[0,sys.P,b]),LL:lin([a*a,sys.X2],[b*b,sys.P2],[-a*b,one])};}   // L'L = a2 X2 + b2 P2 - ab
export const ev=(A,s)=>{const n=A.n;let x=0,y=0;for(let i=0;i<n;i++){let p=0,q=0;for(let k=0,o=i*n;k<n;k++,o++){const a=A.r[o],b=A.i[o];p+=a*s.r[k]-b*s.i[k];q+=a*s.i[k]+b*s.r[k];}x+=s.r[i]*p+s.i[i]*q;y+=s.r[i]*q-s.i[i]*p;}return[x,y];};
const app=(A,r,i,R,I)=>{const n=A.n;for(let q=0;q<n;q++){let p=0,s=0;for(let k=0,o=q*n;k<n;k++,o++){const a=A.r[o],b=A.i[o];p+=a*r[k]-b*i[k];s+=a*i[k]+b*r[k];}R[q]=p;I[q]=s;}};
// Exact no-noise propagator plus a second-order noise factor; the state is renormalised each step.
export function sse(B,dt,random,complex=true){const n=B.M,U=expm(lin([0,B.H,-dt],[-dt/2,B.LL])),T=()=>[new Float64Array(n),new Float64Array(n)],[ar,ai]=T(),[br,bi]=T(),q=Math.sqrt(complex?dt/2:dt);
 return s=>{app(B.L,s.r,s.i,ar,ai);let lr=0,li=0;for(let k=0;k<n;k++){lr+=s.r[k]*ar[k]+s.i[k]*ai[k];li+=s.r[k]*ai[k]-s.i[k]*ar[k];}
  let yr,yi,cr,ci;if(complex){yr=lr*dt+q*random.g();yi=-li*dt+q*random.g();cr=yr*yr-yi*yi;ci=2*yr*yi;}else{yr=2*lr*dt+q*random.g();yi=0;cr=yr*yr-dt;ci=0;}
  app(B.L,ar,ai,br,bi);for(let k=0;k<n;k++){const r=s.r[k]+yr*ar[k]-yi*ai[k]+.5*(cr*br[k]-ci*bi[k]),i=s.i[k]+yr*ai[k]+yi*ar[k]+.5*(cr*bi[k]+ci*br[k]);ar[k]=r;ai[k]=i;}
  app(U,ar,ai,s.r,s.i);norm(s);return s;};}
// Quantum jumps: smooth no-jump evolution until the norm falls below a random threshold, then apply L.
export function jumps(B,dt,random){const U=expm(lin([0,B.H,-dt],[-dt/2,B.LL])),n=B.M,r=new Float64Array(n),i=new Float64Array(n);let w=1,R=random.u();
 return s=>{app(U,s.r,s.i,r,i);let z=0;for(let k=0;k<n;k++)z+=r[k]**2+i[k]**2;w*=z;let hit=false;if(w<=R){app(B.L,r,i,s.r,s.i);w=1;R=random.u();hit=true;}else{s.r.set(r);s.i.set(i);}norm(s);return hit;};}
// Lindblad equation by fourth-order Runge-Kutta. Each step ends by restoring Hermiticity: rounding errors outside it would grow.
export function master(B,dt){const K=lin([0,B.H,-1],[-.5,B.LL]),Ld=dag(B.L),n=B.M,f=r=>{const A=mul(K,r),C=mul(mul(B.L,r),Ld);for(let i=0;i<n;i++)for(let j=0;j<n;j++){C.r[i*n+j]+=A.r[i*n+j]+A.r[j*n+i];C.i[i*n+j]+=A.i[i*n+j]-A.i[j*n+i];}return C;};
 return r=>{const a=f(r),b=f(lin([1,r],[dt/2,a])),c=f(lin([1,r],[dt/2,b])),d=f(lin([1,r],[dt,c]));for(let k=0;k<r.r.length;k++){r.r[k]+=dt/6*(a.r[k]+2*b.r[k]+2*c.r[k]+d.r[k]);r.i[k]+=dt/6*(a.i[k]+2*b.i[k]+2*c.i[k]+d.i[k]);}let z=0;for(let i=0;i<n;i++){z+=r.r[i*n+i];r.i[i*n+i]=0;for(let j=0;j<i;j++){const p=i*n+j,q=j*n+i;r.r[p]=r.r[q]=(r.r[p]+r.r[q])/2;r.i[p]=(r.i[p]-r.i[q])/2;r.i[q]=-r.i[p];}}for(let k=0;k<r.r.length;k++){r.r[k]/=z;r.i[k]/=z;}r.lost=(r.lost||0)+1-z;return r;};}
export const pure=s=>{const n=s.r.length,C=mat(n);for(let i=0;i<n;i++)for(let j=0;j<n;j++){C.r[i*n+j]=s.r[i]*s.r[j]+s.i[i]*s.i[j];C.i[i*n+j]=s.i[i]*s.r[j]-s.r[i]*s.i[j];}return C;};
// Harmonic oscillator with frequency 1 in its Fock basis (arXiv:2203.11530). kind: "position" or "damped".
export function oscillator(M,g,kind){const F=fock(M),H=mat(M);for(let k=0;k<M;k++)H.r[k*M+k]=k+.5;let L,LL;if(kind==="position"){L=lin([Math.sqrt(g),F.X]);LL=lin([g,F.X2]);}
 else{L=lin([Math.sqrt(g/2),F.X],[0,F.P,Math.sqrt(g/2)]);LL=mat(M);for(let k=0;k<M;k++)LL.r[k*M+k]=g*k;}return{M,H,L,LL,X:F.X,P:F.P,X2:F.X2,P2:F.P2};}
// Squeezed Gaussian exp(-zeta (x-x0)^2/2) in the Fock basis, by quadrature.
export function squeezed(M,x0,zeta){const r=new Float64Array(M),i=new Float64Array(M);for(let x=-12;x<=12;x+=.02){let a=0,b=Math.PI**-.25*Math.exp(-x*x/2);const w=Math.exp(-zeta*(x-x0)**2/2);for(let k=0;k<M;k++){r[k]+=w*b;const t=Math.sqrt(2/(k+1))*x*b-Math.sqrt(k/(k+1))*a;a=b;b=t;}}return norm({r,i});}
