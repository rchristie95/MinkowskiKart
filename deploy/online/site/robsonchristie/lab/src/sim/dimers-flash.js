// One flash of light shared by two proteins: the paper's two-level stochastic Schrodinger equation, L = sqrt(gamma/2) sigma_z.
// s = [re left, im left, re right, im right]. J in cm^-1, time in fs. No allocation, so hundreds of runs fit between frames.
export const G=1/60,CM=1.88365e-4,SPAN=900;   // dephasing 1/60 fs; cm^-1 to rad/fs; length of one run in fs
const k=Math.sqrt(G/2);
export function bright(s){s[0]=s[2]=Math.SQRT1_2;s[1]=s[3]=0;return s;}   // the shared bright state
export function hop(s,J,h,rnd){const w=J*CM*h,c=Math.cos(w),n=Math.sin(w),p=s[0]*c+s[3]*n,q=s[1]*c-s[2]*n,r=s[2]*c+s[1]*n,u=s[3]*c-s[0]*n;
 const z=p*p+q*q-r*r-u*u,dW=Math.sqrt(h)*rnd.g(),x=Math.exp(k*(1-z)*dW-k*k*(1-z)**2*h),y=Math.exp(k*(-1-z)*dW-k*k*(1+z)**2*h),m=1/Math.sqrt((p*p+q*q)*x*x+(r*r+u*u)*y*y);
 s[0]=p*x*m;s[1]=q*x*m;s[2]=r*y*m;s[3]=u*y*m;}
// Did the flash settle on one protein (over 99%) and later settle on the other, within SPAN?
const t=new Float64Array(4);
export function crosses(J,rnd,h=.5){bright(t);let side=0;for(let f=0;f<SPAN;f+=h){hop(t,J,h,rnd);const p=t[0]*t[0]+t[1]*t[1],now=p>.99?1:p<.01?-1:0;if(now){if(side&&now!==side)return true;side=now;}}return false;}
