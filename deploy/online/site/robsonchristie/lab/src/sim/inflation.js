// Coarse-grained field in de Sitter space (arXiv:2606.12636), units H = 1, time N in e-folds.
// The pair (q, u) with u = p/(H V) obeys dx/dN = A x + noise with covariance D per e-fold.
// Fields are reported in units of H/2pi, where massless diffusion is 1 per e-fold.
export function shell(m,s){                              // mode function at horizon ratio x = s, Bunch-Davies start
 const n2=9/4-m*m,x0=60;let ar=1,ai=0,br=0,bi=0,c=1;    // Hankel asymptotic series sum i^k a_k / x^k
 for(let k=1;k<12;k++){c*=(4*n2-(2*k-1)**2)/(8*k*x0);const q=k&3,re=q===0?c:q===2?-c:0,im=q===1?c:q===3?-c:0;ar+=re;ai+=im;br-=k*re/x0;bi-=k*im/x0;}
 // f = x h(x) e^{ix}/sqrt2 up to a constant phase; g = df/dN = -x df/dx
 let f=[x0*ar/Math.SQRT2,x0*ai/Math.SQRT2],d=[(ar+x0*br-x0*ai)/Math.SQRT2,(ai+x0*bi+x0*ar)/Math.SQRT2],g=[-x0*d[0],-x0*d[1]];
 const T=Math.log(x0/s),st=Math.ceil(T*4000),h=T/st;let y=[...f,...g];const F=(N,y)=>{const x=x0*Math.exp(-N),w=x*x+m*m;return[y[2],y[3],-3*y[2]-w*y[0],-3*y[3]-w*y[1]];},ad=(a,b,k)=>a.map((v,i)=>v+k*b[i]);
 for(let j=0;j<st;j++){const N=j*h,a=F(N,y),b=F(N+h/2,ad(y,a,h/2)),e=F(N+h/2,ad(y,b,h/2)),z=F(N+h,ad(y,e,h));y=y.map((v,i)=>v+h/6*(a[i]+2*b[i]+2*e[i]+z[i]));}
 return y;}                                              // [Re f, Im f, Re f', Im f'], |f|^2 = k^3/H^2 |phi|^2 ... f = k^{3/2} phi / H
export function model(m,s){const y=shell(m,s),k=2;      // D_qq = |f|^2/(2 pi^2) = 2|f|^2 in units (H/2pi)^2
 const D=[k*(y[0]**2+y[1]**2),k*(y[0]*y[2]+y[1]*y[3]),k*(y[2]**2+y[3]**2)],A=[0,1,-m*m,-3];
 // exact step over h: x -> E x + noise(Q)
 const flow=S=>{const[a,b,c]=S;return[2*b+D[0],c-m*m*a-3*b+D[1],2*(-m*m*b-3*c)+D[2]];};
 const cov=(S,h,n=40)=>{const e=h/n;for(let i=0;i<n;i++){const a=flow(S),b=flow(S.map((v,j)=>v+e/2*a[j])),c=flow(S.map((v,j)=>v+e/2*b[j])),d=flow(S.map((v,j)=>v+e*c[j]));S=S.map((v,j)=>v+e/6*(a[j]+2*b[j]+2*c[j]+d[j]));}return S;};
 const step=h=>{let E=[1,0,0,1],T=[1,0,0,1];const M=(a,b)=>[a[0]*b[0]+a[1]*b[2],a[0]*b[1]+a[1]*b[3],a[2]*b[0]+a[3]*b[2],a[2]*b[1]+a[3]*b[3]];for(let q=1;q<20;q++){T=M(T,A.map(v=>v*h/q));E=E.map((v,i)=>v+T[i]);}const Q=cov([0,0,0],h);return{E,l:[Math.sqrt(Q[0]),Q[1]/Math.sqrt(Q[0]),Math.sqrt(Math.max(0,Q[2]-Q[1]**2/Q[0]))]};};
 // hbar in these units: the shell mode itself is pure, det(D/3) = (1/4) scale^2
 const scale=Math.sqrt((D[0]*D[2]-D[1]**2)/9)*2,purity=S=>scale/(2*Math.sqrt(Math.max(1e-300,S[0]*S[2]-S[1]**2)));
 const inf=m>0?[(D[2]+6*D[1]+(9+m*m)*D[0])/(6*m*m),-D[0]/2,(m*m*D[0]+D[2])/6]:null;   // stationary covariance
 return{m,s,D,cov,step,purity,start:D.map(v=>v/3),inf,classical:(v,h)=>{const r=2*m*m/3;return r?1/r+(v-1/r)*Math.exp(-r*h):v+h;}};}
