// Minkowski Kart, light browser version. Copyright (C) 2026 Robson Christie.
// SPDX-License-Identifier: GPL-3.0-or-later. See LICENSE.txt and COPYING.
// The Nürburgring track of the full game (stk-assets/tracks/nurburgring_gp; it follows the Sprint course), as a track object and as plain arrays
// for drawing. No three.js in here, so it also runs in node (test/nurburgring.mjs). The data file is made by
// test/convert_nurburgring.py.
//
// Data: road map © OpenStreetMap contributors, Open Database License (ODbL), https://www.openstreetmap.org/copyright
// assets/nurburgring.bin holds data derived from it and is therefore offered under the ODbL too. Heights: SRTM (NASA/USGS,
// public domain) through OpenTopoData, https://www.opentopodata.org/ . "Nürburgring" is a trademark of its owner. This is a
// free fan project, not connected with the circuit. The licences give no rights to the name.
//
// U is metres along the centre line and is never wrapped. v is metres to the driver's right. x is east, z is south, y is
// up, all in metres (right-handed, as WebGL wants it).
export const CREDITS={
 short:"Map data © OpenStreetMap contributors",link:"https://www.openstreetmap.org/copyright",
 text:"Road map: © OpenStreetMap contributors, Open Database License (ODbL). Heights: OpenTopoData, SRTM 30 m (NASA/USGS, public domain). “Nürburgring” is a trademark of its owner. This is a free fan project, not connected with the circuit. The licences give no rights to the name.",
 links:[["OpenStreetMap","https://www.openstreetmap.org/copyright"],["ODbL","https://opendatacommons.org/licenses/odbl/"],["OpenTopoData","https://www.opentopodata.org/"]]};
/** Sun, sky and fog of the full game's scene.xml (colours 0 to 1). */
export const LOOK={sun:[.0083,.7683,.6400],sunColor:[1,.804,.196],ambient:[.294,.353,.569],sky:[.051,.647,1],fog:{color:[.255,.510,.710],from:150,to:750,max:.7}};
const HALF=6,EDGE=10,APRON=16,CURB=.7,TAU=2*Math.PI,clamp=(x,a,b)=>x<a?a:x>b?b:x,mod=(x,m)=>((x%m)+m)%m;
const soft=(a,b)=>b>4*a?a:Math.pow(Math.pow(a,-8)+Math.pow(b,-8),-1/8);   // a smooth "smaller of the two"
// kinds of trees, with height and crown radius in metres at scale 1 (heights as in the full game's models)
export const TREES=[{id:"tallPine",h:15,r:4.4},{id:"pine",h:11.3,r:3},{id:"widePine",h:9.2,r:3.8},{id:"lowPine",h:10,r:3.6},{id:"birch",h:13.4,r:3.2},{id:"autumn",h:13.6,r:5},{id:"autumnLow",h:12.1,r:5},{id:"bush",h:3.6,r:1.9}];

export async function loadNurburgring({signal,url=new URL("./assets/nurburgring.bin",import.meta.url)}={}){
 const r=await fetch(url,{signal});if(!r.ok)throw Error("Nürburgring data: "+r.status);return makeNurburgring(await r.arrayBuffer());}

/** buffer: the contents of assets/nurburgring.bin */
export function makeNurburgring(buffer){
 const L=new DataView(buffer).getUint32(0,true),H=JSON.parse(new TextDecoder().decode(new Uint8Array(buffer,4,L)));let o=4+L;
 const take=(T,n)=>{const a=new T(buffer,o,n);o+=a.byteLength;return a;};
 const N=H.knots,LAP=H.lap,G=H.terrain,ctrl=take(Float32Array,N*3),ground16=take(Int16Array,G.nx*G.nz),treeXZ=take(Int16Array,H.trees*2),treeB=take(Uint8Array,H.trees*3),Q=N/LAP;
 // centre line: closed cubic B-spline. C gets place (0-2), first (3-5) and second (6-8) derivative with U.
 const C=new Float64Array(9);
 function curve(U){let x=mod(U*Q,N),i=Math.floor(x);if(i>=N)i=0;const f=x-Math.floor(x),g=1-f,
   b=[g*g*g/6,(3*f*f*f-6*f*f+4)/6,(-3*f*f*f+3*f*f+3*f+1)/6,f*f*f/6],d=[-g*g/2*Q,(3*f*f-4*f)/2*Q,(-3*f*f+2*f+1)/2*Q,f*f/2*Q],e=[g*Q*Q,(3*f-2)*Q*Q,(1-3*f)*Q*Q,f*Q*Q];
  C.fill(0);for(let j=0;j<4;j++){const a=((i+j-1+N)%N)*3;for(let k=0;k<3;k++){const c=ctrl[a+k];C[k]+=b[j]*c;C[3+k]+=d[j]*c;C[6+k]+=e[j]*c;}}return C;}
 /** Curvature of the centre line seen from above, 1/m; positive where the road bends to the right. */
 function curvature(U){curve(U);const h=Math.hypot(C[3],C[5]);return(C[8]*C[3]-C[6]*C[5])/(h*h*h);}
 /** Position, unit forward t, unit right s and unit up n at (U, v), h above the surface. Any U is allowed. */
 function frame(U,v,h=0,o={p:[0,0,0],t:[0,0,0],s:[0,0,0],n:[0,0,0]}){
  curve(U);const hs=Math.hypot(C[3],C[5]),fx=C[3]/hs,fz=C[5]/hs,k=(C[8]*fx-C[6]*fz)/hs,a=hs-k*v,e=Math.hypot(a,C[4]),{p,t,s,n}=o;
  t[0]=fx*a/e;t[1]=C[4]/e;t[2]=fz*a/e;s[0]=-fz;s[1]=0;s[2]=fx;
  n[0]=s[1]*t[2]-s[2]*t[1];n[1]=s[2]*t[0]-s[0]*t[2];n[2]=s[0]*t[1]-s[1]*t[0];
  p[0]=C[0]+v*s[0]+h*n[0];p[1]=C[1]+h*n[1];p[2]=C[2]+v*s[2]+h*n[2];return o;}
 /** Metres per unit of U at v, and how that grows with v (it makes a straight line leave the lane). */
 function metric(U,v){curve(U);const hs=Math.hypot(C[3],C[5]),k=(C[8]*C[3]-C[6]*C[5])/(hs*hs),a=hs-k*v,e=Math.hypot(a,C[4]);return{e,bend:-k*a/e};}
 // At a tight bend the inner side of the ribbon would fold over itself. So there the limit comes nearer to the road.
 // (smallest value within 12 m, then a running mean of the same width: smooth, and never more than the bend allows)
 const NE=Math.round(LAP/2),limits=(most,part)=>[-1,1].map(s=>{const a=Array.from({length:NE},(_,i)=>soft(most,part/Math.max(curvature(i*LAP/NE)*s,1e-9))),w=(a,f)=>a.map((_,i)=>f(Array.from({length:13},(_,j)=>a[(i+j-6+NE)%NE])));
  return Float64Array.from(w(w(a,q=>Math.min(...q)),q=>q.reduce((x,y)=>x+y)/13));}),LE=limits(EDGE,.6),LA=limits(APRON,.85),
  look=(T,U)=>{const x=mod(U/LAP*NE,NE),i=Math.floor(x)%NE,f=x-Math.floor(x);return T[i]*(1-f)+T[(i+1)%NE]*f;};
 /** Furthest |v| of a kart at U on the side of v: EDGE, less on the inside of the hairpin. There e >= 0.4. */
 const edge=(U,v=1)=>look(LE[v<0?0:1],U);
 const apron=(U,v=1)=>look(LA[v<0?0:1],U);
 const ground=()=>0;
 /** Off the road: top speed times "top"; a faster kart loses the excess at the rate "drag" per second. From materials.xml:
  *  grass has max-speed 0.5, slowdown-time 1.5. The curb still counts as road; then it changes over 1 m, wheel by wheel.
  *  The race (sim.js) only takes "top" and lets it work within about half a second of the kart's clock. */
 function grip(U,v){const x=clamp(Math.abs(v)-HALF-CURB,0,1);return{top:1-.5*x,drag:x/1.5};}
 // terrain: heights on a grid, each cell cut in two triangles along the same diagonal as drawn
 function heightAt(x,z){const a=clamp((x-G.x0)/G.dx,0,G.nx-1),b=clamp((z-G.z0)/G.dz,0,G.nz-1),i=Math.min(G.nx-2,Math.floor(a)),j=Math.min(G.nz-2,Math.floor(b)),f=a-i,g=b-j,q=j*G.nx+i,A=ground16;
  return G.unit*(f>=g?A[q]*(1-f)+A[q+1]*(f-g)+A[q+G.nx+1]*g:A[q]*(1-g)+A[q+G.nx]*(g-f)+A[q+G.nx+1]*f);}
 /** The way a good driver takes: v at U. Found by making the path as little bent as the width of the road allows,
  *  first with points far apart, then closer and closer. */
 let way=null;const line=U=>{if(!way){const most=HALF-1.7;for(let n=Math.round(LAP/36);way===null||way.length<700;n*=2){
    const old=way,q=Array.from({length:n},(_,i)=>{curve(i*LAP/n);const h=Math.hypot(C[3],C[5]);return[C[0],C[2],-C[5]/h,C[3]/h];}),a=new Float64Array(n);if(old)for(let i=0;i<n;i++){const x=i/2,j=Math.floor(x);a[i]=old[j]*(1-x+j)+old[(j+1)%old.length]*(x-j);}
    const X=(i,k)=>q[i][k]+a[i]*q[i][2+k];for(let turn=0;turn<400;turn++)for(let i=0;i<n;i++){const[b,c,d,e]=[-2,-1,1,2].map(j=>(i+j+n)%n);let v=0;for(const k of[0,1])v+=q[i][2+k]*((4*(X(c,k)+X(d,k))-X(b,k)-X(e,k))/6-q[i][k]);a[i]=clamp(v,-most,most);}
    way=a;}}
  const x=mod(U/LAP*way.length,way.length),i=Math.floor(x)%way.length,f=x-Math.floor(x);return way[i]*(1-f)+way[(i+1)%way.length]*f;};
 const track={id:"nurburgring",name:"Nürburgring GP",open:false,sides:1,LAP,START:0,LAPS:H.laps,mPerU:1,HALF,EDGE,APRON,CURB,frame,metric,ground,grip,edge,apron,curvature,line,heightAt,
  /** So many pads and nitro help a good driver, and the more the slower light is. So the rivals differ from those on the strip, for each
   *  speed of light (C): puff multiplies the time between their boosts, top their top speed, nitro is how often nitro comes with a boost.
   *  Tuned with scripted drivers, so that a level is about as hard at every speed of light. */
  rivals:{20:{normal:{puff:.55,nitro:.15,top:.985},hard:{puff:.25,nitro:.6}},
   35:{easy:{top:.94},normal:{top:.945},hard:{puff:.5,top:.98}},
   100:{easy:{top:.91},normal:{top:.95},hard:{puff:.8,top:.96}}},
  PADS:H.pads.map(([U,v,len,wide])=>({U,v,len,wide})),BOXES:H.boxes.map(([U,v])=>({U,v})),NITRO:H.nitro.map(([U,v,big])=>({U,v,big})),
  /** The full game's bananas ("compactifications") and its twelve start places. */
  BANANAS:H.bananas.map(([U,v])=>({U,v})),GRID:H.grid.map(([U,v])=>({U:U>LAP/2?U-LAP:U,v})),
  PLACES:H.places,LAKE:H.lake,credits:CREDITS,look:LOOK};
 track.trees=(max=H.trees)=>treesOf(max,treeXZ,treeB,H.trees,heightAt);
 track.scenery=opt=>buildScenery(track,G,opt);
 return track;}

/** Trees by kind: {kind, mesh, count, at: x, y, z, yaw, scale for each}. The first ones in the file are the most useful, so
 *  a smaller max gives an even, thinner wood. */
function treesOf(max,xz,b,n,heightAt){const out=TREES.map((k,kind)=>({kind,id:k.id,at:[]}));
 for(let i=0;i<Math.min(max,n);i++){const x=xz[i*2]/20,z=xz[i*2+1]/20;out[b[i*3]].at.push(x,heightAt(x,z)-.2,z,b[i*3+2]/256*TAU,b[i*3+1]/100);}
 for(const t of out){t.at=new Float32Array(t.at);t.count=t.at.length/5;}return out;}

// ---- meshes as plain arrays: P place, N normal, T two shader coordinates, C colour, I triangles (front side outwards) ------
class Mesh{
 constructor(){this.P=[];this.N=[];this.T=[];this.C=[];this.I=[];}
 vert(p,n,t,c){this.P.push(p[0],p[1],p[2]);this.N.push(n[0],n[1],n[2]);this.T.push(t[0],t[1]);this.C.push(c[0],c[1],c[2]);return this.P.length/3-1;}
 /** four corners, anticlockwise seen from the front */
 quad(a,b,c,d,col,t=[[0,0],[1,0],[1,1],[0,1]]){const u=sub(b,a),w=sub(d,a),n=unit([u[1]*w[2]-u[2]*w[1],u[2]*w[0]-u[0]*w[2],u[0]*w[1]-u[1]*w[0]]),i=[a,b,c,d].map((p,k)=>this.vert(p,n,t[k],col));this.I.push(i[0],i[1],i[2],i[0],i[2],i[3]);}
 /** (na x nb) cells of f(i, j) -> [p, n, t, c]; flip turns the front side round */
 grid(na,nb,f,flip=false){const o=this.P.length/3;for(let i=0;i<=na;i++)for(let j=0;j<=nb;j++)this.vert(...f(i,j));
  for(let i=0;i<na;i++)for(let j=0;j<nb;j++){const a=o+i*(nb+1)+j,b=a+nb+1;flip?this.I.push(a,b,b+1,a,b+1,a+1):this.I.push(a,b+1,b,a,a+1,b+1);}}
 /** box: middle of its base, half width along a, half depth along b (both flat unit vectors), from y0 to y1 */
 box(c,a,b,w,d,y0,y1,col,uv){const P=(i,j,y)=>[c[0]+a[0]*w*i+b[0]*d*j,y,c[2]+a[2]*w*i+b[2]*d*j],r=a[0]*b[2]-a[2]*b[0]>0?1:-1,Q=(p,q,len)=>this.quad([...p,0].slice(0,3),q,[q[0],y1,q[2]],[p[0],y1,p[2]],col,uv?[[0,uv(y0)],[len,uv(y0)],[len,uv(y1)],[0,uv(y1)]]:undefined);
  const k=[P(-1,-r,y0),P(1,-r,y0),P(1,r,y0),P(-1,r,y0)];/* clockwise from above when r = 1 */k.reverse();for(let i=0;i<4;i++)Q(k[i],k[(i+1)%4],i%2?2*d:2*w);
  this.quad(...k.map(p=>[p[0],y1,p[2]]),col,uv?[[-1,-1],[-1,-1],[-1,-1],[-1,-1]]:undefined);}
 done(){const n=this.P.length/3,P=this.P,same=(a,b)=>P[a*3]===P[b*3]&&P[a*3+1]===P[b*3+1]&&P[a*3+2]===P[b*3+2],I=[];
  for(let i=0;i<this.I.length;i+=3){const[a,b,c]=this.I.slice(i,i+3);if(!same(a,b)&&!same(b,c)&&!same(a,c))I.push(a,b,c);}this.I=I;return{P:new Float32Array(this.P),N:new Float32Array(this.N),T:new Float32Array(this.T),C:new Float32Array(this.C),I:n>65535?new Uint32Array(this.I):new Uint16Array(this.I),tris:this.I.length/3};}}
const sub=(a,b)=>[a[0]-b[0],a[1]-b[1],a[2]-b[2]],unit=a=>{const l=Math.hypot(a[0],a[1],a[2])||1;return[a[0]/l,a[1]/l,a[2]/l];};
const mixc=(a,b,t)=>a.map((x,i)=>x+(b[i]-x)*t);
const hash=(i,j=0)=>{let h=Math.imul(i,374761393)+Math.imul(j,668265263);h=Math.imul(h^h>>>13,1274126177);return((h^h>>>16)&65535)/65535;};
const GRASS=[.17,.37,.13],DRY=[.30,.36,.16],WOOD=[.10,.20,.08],WHITE=[.93,.93,.93],BLACK=[.05,.05,.06],RED=[.80,.13,.11],STEEL=[.62,.65,.68],ROAD=[.31,.31,.33];

/** Low-poly tree of one kind at scale 1, foot at the origin. low: about a third of the triangles. */
export function treeMesh(kind,low=false){const M=new Mesh,{h,r}=TREES[kind],cone=(y0,y1,r0,r1,n,c0,c1,turn=0)=>M.grid(n,1,(i,j)=>{const a=i/n*TAU+turn,q=j?r1:r0,s=(r0-r1)/(y1-y0),l=Math.hypot(1,s);return[[Math.cos(a)*q,j?y1:y0,Math.sin(a)*q],[Math.cos(a)/l,s/l,Math.sin(a)/l],[i/n,j],j?c1:c0];});
 const blob=(y,ry,q,n,c0,c1)=>{const rings=low?2:4;if(!low)n+=2;M.grid(n,rings,(i,j)=>{const a=i/n*TAU,b=(j/rings-.5)*Math.PI,w=j&&j<rings?.86+.28*hash(i%n+kind*31,j):1,x=j&&j<rings?Math.cos(b)*w:0,u=Math.sin(b);return[[Math.cos(a)*x*q,y+u*ry,Math.sin(a)*x*q],unit([Math.cos(a)*x/q,u/ry,Math.sin(a)*x/q]),[i/n,j/rings],mixc(c0,c1,j/rings)];});};
 const bark=[.23,.16,.10];
 if(kind<4){const g=[[.05,.17,.09],[.06,.20,.09],[.08,.21,.10],[.07,.23,.12]][kind],t=[.16,.37,.17],n=low?5:7,k=low?2:3,y0=h*.13;
  if(!low)cone(-1,h*.2,.36,.26,4,mixc(bark,BLACK,.4),bark);
  for(let i=0;i<k;i++){const a=y0+(h-y0)*i/k*.86,b=i===k-1?h:a+(h-y0)*(low?.68:.50);cone(a,b,r*(1-i/k*.8),0,n,mixc(g,BLACK,.25),mixc(g,t,.35+.3*i/k),i*.45);}}
 else if(kind<7){const c=[[.45,.42,.13],[.52,.27,.08],[.55,.36,.10]][kind-4],w=kind===4?[.72,.70,.66]:bark;if(!low)cone(-1,h*.5,.32,.18,4,mixc(w,BLACK,.3),w);blob(h*.64,h*.36,r,low?5:7,mixc(c,BLACK,.45),mixc(c,WHITE,.12));}
 else blob(h*.42,h*.5,r,low?5:6,[.17,.12,.05],[.50,.30,.11]);
 return M.done();}

/** The whole place as plain arrays. step: metres between cross-sections. trees: how many. low: simpler trees.
 *  split: finer terrain triangles (each side cut in so many parts).
 *  Shader coordinates T: road [v, U] in metres; curbs [0 at the road .. 1 outside, w], red where floor(w) is even, and w
 *  fits at the end of the lap; grass and terrain [x, z] in metres; pads as on the strip [0..1 forward, -1..1 across];
 *  tyres, rail [U, height]; buildings [metres along the wall / 3, floor], windows where floor >= 0, roof -1;
 *  parking [along, across] in metres; water [x, z]. C alone already gives a sensible colour everywhere. */
function buildScenery(K,G,{step=2.5,trees=2400,low=false,split=1}={}){
 const{LAP,frame,edge,apron,heightAt,curvature}=K,out={},put=(M,F,v,h,a,t,c)=>{const p=[0,1,2].map(k=>F.p[k]+v*F.s[k]+h*F.n[k]),x=Math.cos(a),y=Math.sin(a);return[p,[0,1,2].map(k=>F.n[k]*x+F.s[k]*y),t,c];};
 // ribbon along the lap: cols(U, F) -> list of [v, h, angle of the normal towards the right, t, c]; columns go left to right
 const ribbon=(M,rows,cols,from=0,to=LAP)=>{let last=-1,row,F;const n=cols(0,frame(0,0)).length-1;M.grid(rows,n,(i,j)=>{if(i!==last){last=i;const U=from+(to-from)*i/rows;F=frame(U,0);row=cols(U,F);}return put(M,F,...row[j]);});};
 const rows=Math.ceil(LAP/step),nc=8;
 let M=new Mesh;ribbon(M,rows,U=>Array.from({length:nc+1},(_,j)=>{const v=HALF*(2*j/nc-1);return[v,0,0,[v,U],ROAD];}));out.road=M.done();
 M=new Mesh;const bands=2*Math.round(LAP/3)/LAP;for(const s of[-1,1])ribbon(M,rows,U=>{const c=[[s*HALF,.02,0,[0,U*bands],mixc(RED,WHITE,.5)],[s*(HALF+CURB),.02,0,[1,U*bands],mixc(RED,WHITE,.5)]];return s<0?c.reverse():c;});out.curbs=M.done();
 // grass: flat as far as a kart can go, then down to the ground
 M=new Mesh;for(const s of[-1,1])ribbon(M,rows,(U,F)=>{const A=apron(U,s),f=Math.min(edge(U,s)+1.9,A-.8),x=F.p[0]+s*A*F.s[0],z=F.p[2]+s*A*F.s[2],y=(heightAt(x,z)-.1-F.p[1])/F.n[1],q=Math.atan2(-y,A-f)*s,col=v=>mixc(GRASS,DRY,.18*hash(Math.round(U/7),s*Math.round(v))),
   g=(v,h,a)=>[s*v,h,a,[F.p[0]+s*v*F.s[0],F.p[2]+s*v*F.s[2]],col(v)],c=[g(HALF,-.03,0),g((HALF+f)/2,0,0),g(f,0,q*.4),g(A,y,q*.7)];return s<0?c.reverse():c;});out.grass=M.done();
 // ground, darker under the trees, with a wide rim that runs into the fog
 {const T=K.trees(trees),W=new Float32Array(G.nx*G.nz);for(const t of T)for(let i=0;i<t.count;i++){const a=(t.at[i*5]-G.x0)/G.dx,b=(t.at[i*5+2]-G.z0)/G.dz,p=Math.floor(a),q=Math.floor(b);for(const[x,z]of[[0,0],[1,0],[0,1],[1,1]])if(p+x>=0&&p+x<G.nx&&q+z>=0&&q+z<G.nz)W[(q+z)*G.nx+p+x]+=Math.abs(1-x-a+p)*Math.abs(1-z-b+q);}
  const full=.55*Math.max(1,trees/1500),colour=(x,z)=>{const a=clamp(Math.round((x-G.x0)/G.dx),0,G.nx-1),b=clamp(Math.round((z-G.z0)/G.dz),0,G.nz-1);return mixc(mixc(GRASS,DRY,.5*hash(a,b)),WOOD,Math.min(1,W[b*G.nx+a]/full));};
  const nrm=(x,z)=>unit([heightAt(x-12,z)-heightAt(x+12,z),24,heightAt(x,z-12)-heightAt(x,z+12)]),v=(x,z)=>[[x,heightAt(x,z),z],nrm(x,z),[x,z],colour(x,z)];
  M=new Mesh;const nx=(G.nx-1)*split,nz=(G.nz-1)*split,X=i=>G.x0+G.dx*i/split,Z=j=>G.z0+G.dz*j/split;M.grid(nz,nx,(j,i)=>v(X(i),Z(j)),true);
  // no ground below the road: where light is slow the picture is bent, and it could show through
  // (marked on a grid twice as fine, so that a triangle across the inside of the hairpin, with only its corners near the road, stays)
  {const x1=G.dx/split/2,z1=G.dz/split/2,w=2*nx+1,hide=new Uint8Array(w*(2*nz+1));for(let U=0;U<LAP;U+=2){const p=frame(U,0).p,r=Math.min(apron(U,-1),apron(U,1))-1.5,a=(p[0]-G.x0)/x1,b=(p[2]-G.z0)/z1;
    for(let j=Math.ceil(b-r/z1);j<=b+r/z1;j++)for(let i=Math.ceil(a-r/x1);i<=a+r/x1;i++)if(Math.hypot((i-a)*x1,(j-b)*z1)<r)hide[j*w+i]=1;}
   const I=[],at=k=>[k%(nx+1),Math.floor(k/(nx+1))],mid=(k,l)=>{const[a,b]=at(k),[c,d]=at(l);return hide[(b+d)*w+a+c];};
   for(let i=0;i<M.I.length;i+=3){const[a,b,c]=M.I.slice(i,i+3);if(!(mid(a,a)&&mid(b,b)&&mid(c,c)&&mid(a,b)&&mid(b,c)&&mid(c,a)))I.push(a,b,c);}M.I=I;}
  // The rim: strips straight outwards from the middle, 1100 m wide. All of its triangles are narrow. Near c the picture behind the driver is
  // spread over a wide angle, and one large triangle from behind to beside the driver would be drawn right across the sky.
  const cx=(X(0)+X(nx))/2,cz=(Z(0)+Z(nz))/2,round=[];for(let i=0;i<nx;i++)round.push([X(i),Z(0)]);for(let j=0;j<nz;j++)round.push([X(nx),Z(j)]);for(let i=nx;i>0;i--)round.push([X(i),Z(nz)]);for(let j=nz;j>=0;j--)round.push([X(0),Z(j)]);
  const rim=8;M.grid(round.length-1,rim,(i,k)=>{const[x,z]=round[i],q=v(x,z);if(!k)return q;const g=(k/rim)**1.6,l=1100/Math.hypot(x-cx,z-cz)*g,a=x+(x-cx)*l,b=z+(z-cz)*l;return[[a,q[0][1]+(14-q[0][1])*Math.min(1,g*1.6),b],[0,1,0],[a,b],mixc(q[3],WOOD,Math.min(1,k/3))];},true);out.terrain=M.done();
  out.trees=T.filter(t=>t.count).map(t=>({...t,mesh:treeMesh(t.kind,low)}));}
 M=new Mesh;for(const p of K.PADS)ribbon(M,6,U=>[-1,0,1].map(b=>[p.v+b*p.wide/2,.09,0,[(U-p.U)/p.len+.5,b],[.25,.95,1]]),p.U-p.len/2,p.U+p.len/2);out.pads=M.done();
 // what stops the karts: a rail all along, tyres on the outside of the bends
 {const rail=new Mesh,tyres=new Mesh,n=2*Math.round(LAP/8),d=LAP/n;for(const s of[-1,1])for(let i=0;i<n;i++){const U=i*d,k=curvature(U+d/2)*s,tyre=k<-1/60,off=u=>edge(u,s)+1.2;
   if(tyre){const c=i%2?RED:WHITE,cols=u=>{const v=off(u),q=[[v,-.1,-s*Math.PI/2,[u,0],mixc(c,BLACK,.45)],[v,1,-s*Math.PI/2,[u,1],c],[v,1,0,[u,1],c],[v+.9,1,0,[u,1],c]].map(x=>[s*x[0],...x.slice(1)]);return s<0?q.reverse():q;};ribbon(tyres,1,cols,U,U+d);}
   else{ribbon(rail,1,u=>{const v=off(u),q=[[v,.35,-s*Math.PI/2,[u,.35],mixc(STEEL,BLACK,.25)],[v,.8,-s*Math.PI/2,[u,.8],STEEL],[v+.18,.8,0,[u,.8],STEEL],[v+.18,.35,s*Math.PI/2,[u,.35],mixc(STEEL,BLACK,.3)]].map(x=>[s*x[0],...x.slice(1)]);return s<0?q.reverse():q;},U,U+d);
    const F=frame(U,0),w=s*(off(U)-.01),q=(a,y)=>[F.p[0]+w*F.s[0]+a*F.t[0]*s,F.p[1]+y,F.p[2]+w*F.s[2]+a*F.t[2]*s];rail.quad(q(-.07,-.3),q(.07,-.3),q(.07,.8),q(-.07,.8),mixc(STEEL,BLACK,.45),[[U,0],[U,0],[U,.8],[U,.8]]);}}
  out.rail=rail.done();out.tyres=tyres.done();}
 // start: chequered line, marks of the grid, and a gate over the whole width
 M=new Mesh;for(let i=0;i<2;i++)for(let j=0;j<12;j++)ribbon(M,1,U=>[j,j+1].map(v=>[v-HALF,.03,0,[v,U],(i+j)%2?WHITE:BLACK]),K.START+(i-1)*.8,K.START+i*.8);
 for(const g of K.GRID)ribbon(M,1,U=>[-1.15,1.15].map(v=>[g.v+v,.03,0,[v,U],WHITE]),g.U+1.3,g.U+1.5);out.line=M.done();
 M=new Mesh;{const F=frame(K.START,0),f=unit([F.t[0],0,F.t[2]]),s=F.s,y=F.p[1],w=EDGE+2.4,at=(v,b=0)=>[F.p[0]+v*s[0]+b*f[0],y,F.p[2]+v*s[2]+b*f[2]];
  for(const e of[-1,1])M.box(at(e*w),s,f,.35,.35,y-1.5,y+8.2,STEEL);M.box(at(0),s,f,w,.3,y+6.5,y+8.1,mixc(STEEL,BLACK,.6));
  const m=24,q=2*w/m;for(const e of[-1,1])for(let r=0;r<2;r++)for(let j=0;j<m;j++){const a=at(-w+j*q,e*.32),b=at(-w+(j+1)*q,e*.32),y0=y+6.55+r*.75,A=[a[0],y0,a[2]],B=[b[0],y0,b[2]],up=p=>[p[0],y0+.75,p[2]],col=(j+r)%2?WHITE:BLACK;e<0?M.quad(A,B,up(B),up(A),col):M.quad(B,A,up(A),up(B),col);}}
 out.gate=M.done();
 // buildings reach 4 m into the ground, so that none floats on a slope
 M=new Mesh;const lots=new Mesh;for(const p of K.PLACES){const a=[p.tx,0,p.tz],b=[-p.tz,0,p.tx],at=(i,j)=>[p.x+a[0]*i+b[0]*j,p.z+a[2]*i+b[2]*j];
  const drape=(n,m,f,col)=>lots.grid(n,m,(i,j)=>{const[x,z,t]=f(i,j);return[[x,heightAt(x,z)+.25,z],[0,1,0],t,col];});
  if(p.kind==="parking"){const n=Math.round(p.w/4),m=Math.round(p.d/4);drape(n,m,(i,j)=>{const x=(i/n-.5)*p.w,y=(j/m-.5)*p.d;return[...at(x,y),[x,y]];},[.24,.24,.25]);
   const c=frame(p.U,0).p,g=[p.x-c[0],0,p.z-c[2]],l=Math.hypot(g[0],g[2]),e=unit(g),to=l-p.d/2,k=Math.max(1,Math.round((to-APRON-.3)/4));if(to>APRON+1)drape(k,1,(i,j)=>{const r=APRON+.3+(to-APRON-.3)*i/k,w=(j?1:-1)*3;return[c[0]+e[0]*r-e[2]*w,c[2]+e[2]*r+e[0]*w,[r,w]];},[.28,.28,.28]);continue;}
  const base=Math.max(...[[0,0],[-1,-1],[1,-1],[1,1],[-1,1]].map(([i,j])=>heightAt(...at(i*p.w/2,j*p.d/2)))),low4=Math.min(...[[-1,-1],[1,-1],[1,1],[-1,1]].map(([i,j])=>heightAt(...at(i*p.w/2,j*p.d/2)))),col={pit:[.70,.71,.74],paddock:[.62,.63,.66],medical:[.93,.93,.95],stand:[.56,.60,.68]}[p.kind];
  M.box([p.x,0,p.z],a,b,p.w/2,p.d/2,low4-1,base+p.h,col,y=>(y-base)/3.2);M.box([p.x,0,p.z],a,b,p.w/2+.5,p.d/2+.5,base+p.h,base+p.h+.35,mixc(col,BLACK,.45),()=>-1);
  if(p.kind==="medical")for(const[u,w,e]of[[a,b,p.d/2],[b,a.map(x=>-x),p.w/2]])for(const g of[-1,1])for(const[x,y]of[[.6,1.8],[1.8,.6]]){const m=base+2.7,q=(i,j)=>[p.x+w[0]*g*(e+.06)+u[0]*i*x*-g,m+j*y,p.z+w[2]*g*(e+.06)+u[2]*i*x*-g];M.quad(q(-1,-1),q(1,-1),q(1,1),q(-1,1),RED,[[-1,-1],[-1,-1],[-1,-1],[-1,-1]]);}}
 out.buildings=M.done();out.parking=lots.done();
 {const w=K.LAKE;M=new Mesh;M.grid(10,8,(i,j)=>{const a=(i/10-.5)*w.w,b=(j/8-.5)*w.d,x=w.x+a*w.tx-b*w.tz,z=w.z+a*w.tz+b*w.tx;return[[x,w.y,z],[0,1,0],[x,z],[.09,.27,.48]];});out.water=M.done();}
 return out;}
