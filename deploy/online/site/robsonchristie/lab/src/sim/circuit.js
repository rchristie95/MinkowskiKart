// The six-qubit circuit of arXiv:2412.17229 for C(t), and the published ibm_brisbane data.
// Qubits: 0 control, 1 thetaB, 2-4 ancillas A1-A3, 5 rho_eq. State index: qubit 0 is the lowest bit.
export const NAMES=["control","θB","A1","A2","A3","ρ"],TIMES=[0,.2,.4,.6,.8,1],MU=.1,G0=1;
export const columns=sz=>{const c=[[["H",0],["X",1],["H",2],["H",3],["H",4],...(sz?[["H",5]]:[])],sz?[["CX",0,5]]:[],sz?[["H",5]]:[]];for(const a of[2,3,4])c.push([["CX",a,5]],[["RZ",5]],[["CX",a,5]],[["H",a],["RY",5]]);c.push([["CSWAP",0,1,5]],[["H",0]],[["M",0]]);return c;};
const s=Math.SQRT1_2;
export function apply(S,[k,a,b,d],t){const n=64,q=2*Math.sqrt(G0*t/3),y=2*MU*t/3,A=1<<a;if(k==="M")return S;const one=(m,i,j)=>{const[r,u,v,w,x,z,p,o]=m,ar=S[2*i],ai=S[2*i+1],br=S[2*j],bi=S[2*j+1];S[2*i]=r*ar-u*ai+v*br-w*bi;S[2*i+1]=r*ai+u*ar+v*bi+w*br;S[2*j]=x*ar-z*ai+p*br-o*bi;S[2*j+1]=x*ai+z*ar+p*bi+o*br;};
 const swap=(i,j)=>{for(const o of[0,1]){const t=S[2*i+o];S[2*i+o]=S[2*j+o];S[2*j+o]=t;}};
 if(k==="CX"){const B=1<<b;for(let i=0;i<n;i++)if(i&A&&!(i&B))swap(i,i|B);return S;}
 if(k==="CSWAP"){const B=1<<b,D=1<<d;for(let i=0;i<n;i++)if(i&A&&i&B&&!(i&D))swap(i,i^B^D);return S;}
 const m=k==="H"?[s,0,s,0,s,0,-s,0]:k==="X"?[0,0,1,0,1,0,0,0]:k==="RZ"?[Math.cos(q/2),-Math.sin(q/2),0,0,0,0,Math.cos(q/2),Math.sin(q/2)]:[Math.cos(y/2),0,-Math.sin(y/2),0,Math.sin(y/2),0,Math.cos(y/2),0];for(let i=0;i<n;i++)if(!(i&A))one(m,i,i|A);return S;}
export const blank=()=>{const S=new Float64Array(128);S[0]=1;return S;};
export function bloch(S,a){const A=1<<a;let x=0,y=0,z=0;for(let i=0;i<64;i++)if(!(i&A)){const j=i|A,p=S[2*i],q=S[2*i+1],r=S[2*j],u=S[2*j+1];x+=2*(p*r+q*u);y+=2*(p*u-q*r);z+=p*p+q*q-r*r-u*u;}return[x,y,z];}
// Bloch vectors of every qubit after each column.
export function history(sz,t){const S=blank(),o=[NAMES.map((_,i)=>bloch(S,i))];for(const c of columns(sz)){for(const g of c)apply(S,g,t);o.push(NAMES.map((_,i)=>bloch(S,i)));}return o;}
export const ideal=t=>[0,1].reduce((e,z)=>e+history(z,t).at(-1)[0][2]/2,0);
const w=Math.sqrt(G0*G0-4*MU*MU);
export const exactC=t=>.5*(1-Math.exp(-G0*t)*(Math.cosh(w*t)+G0/w*Math.sinh(w*t))),exactR=t=>2*MU*MU/w*Math.exp(-G0*t)*Math.sinh(w*t);
// Counts of outcome 0 out of 10,000 shots (thetaA = 1, thetaA = sigma_z), ten attempts per time. Paper, table of C(t) data.
export const COUNTS=[[[5266,5222],[6243,4605],[6560,4984],[2267,5065],[5198,5001],[5533,3884],[5121,5248],[5608,5171],[5320,5229],[3964,5268]],[[6199,5094],[5727,4944],[5008,5110],[5028,5841],[3140,4978],[5590,4512],[5470,4953],[5050,5833],[5299,5257],[5276,5335]],[[5102,5424],[5103,5307],[4325,5928],[5296,5275],[5094,5555],[4570,5193],[5537,5257],[5547,4884],[5251,5406],[5056,4973]],
 [[4937,4925],[5133,5671],[5317,5071],[4293,5992],[5615,5714],[6022,5133],[5775,4378],[4943,4972],[5740,4813],[5493,5437]],[[5207,6216],[5483,5104],[4426,5008],[5972,5258],[4899,6220],[5698,5682],[5066,4859],[5379,5331],[6248,4765],[5272,5341]],[[5207,5840],[6401,5823],[5868,5035],[4350,5438],[5276,5110],[5086,5102],[4901,4494],[5174,5347],[5142,5405],[4392,5285]]];
export const stat=v=>{const m=v.reduce((a,b)=>a+b)/v.length;return[m,Math.sqrt(v.reduce((a,b)=>a+(b-m)**2,0)/(v.length-1)/v.length)];};
export const hardwareC=COUNTS.map(r=>stat(r.map(([a,b])=>(a+b)/1e4-1)));
// Rate data: published mean and standard error of E_H1; the rate is 2 E_H1.
export const hardwareR=[[-.000758,.0002108],[.001426,.0006264],[.002784,.00042],[.002814,.0003609],[.003022,.0004719],[.004094,.0005809]].map(v=>v.map(x=>2*x));

// Table 6 of the paper: counts of outcome 0 out of 10,000 (rho_eq = |0><0|, rho_eq = |1><1|), five attempts per time.
// E_H1 = mu (n0 + n1 - 10,000) / 10,000 reproduces the table's own E_H1 column; the rate is 2 E_H1.
export const RATE_COUNTS=[[[4816,5087],[4873,5117],[4840,5050],[4874,5083],[4863,5018]],[[5218,4787],[5335,4980],[5283,4809],[4868,5166],[5283,4984]],[[5339,4834],[5435,4929],[5368,4834],[5404,4866],[5351,5032]],
 [[5316,4843],[5299,5084],[5422,4886],[5309,4966],[5332,4950]],[[5196,5020],[5374,4941],[5327,4962],[5299,4918],[5512,4962]],[[5573,4892],[5413,4998],[5420,5004],[5314,4884],[5157,5392]]];
// Single attempts, one number per 20,000 shots.
export const triesC=COUNTS.map(r=>r.map(([a,b])=>(a+b)/1e4-1)),triesR=RATE_COUNTS.map(r=>r.map(([a,b])=>2*MU*(a+b-1e4)/1e4));
// Spread of one 20,000-shot answer when chance is the only error: two binomial counts of 10,000 at p close to 1/2.
export const SHOT=Math.sqrt(2*2500)/1e4;
// One answer from a faultless machine: 10,000 simulated shots of each half.
export function perfectTry(ps){let e=0;for(const p of ps){let k=0;for(let i=0;i<1e4;i++)if(Math.random()<p)k++;e+=(2*k/1e4-1)/2;}return e;}
// How strongly each pair of qubits is linked after each column: size of <ab> - <a><b> over all Pauli pairs, 1 for a Bell pair.
export const PAIRS=[];for(let a=0;a<6;a++)for(let b=a+1;b<6;b++)PAIRS.push([a,b]);
function pauli(S,ops){let x=0,z=0,y=0;for(const[q,p]of ops){if(p<2)x|=1<<q;if(p>0)z|=1<<q;if(p===1)y++;}let re=0,im=0;
 for(let i=0;i<64;i++){let n=0;for(let m=i&z;m;m&=m-1)n^=1;const j=i^x,g=n?-1:1,a=S[2*i],b=S[2*i+1],c=S[2*j],d=S[2*j+1];re+=g*(c*a+d*b);im+=g*(c*b-d*a);}return[re,-im,-re,im][y%4];}
export function links(S){const v=NAMES.map((_,q)=>[0,1,2].map(p=>pauli(S,[[q,p]])));return PAIRS.map(([a,b])=>{let s=0;for(let p=0;p<3;p++)for(let r=0;r<3;r++)s+=(pauli(S,[[a,p],[b,r]])-v[a][p]*v[b][r])**2;return Math.sqrt(s/3);});}
export function webs(sz,t){const S=blank(),o=[links(S)];for(const c of columns(sz)){for(const g of c)apply(S,g,t);o.push(links(S));}return o;}
