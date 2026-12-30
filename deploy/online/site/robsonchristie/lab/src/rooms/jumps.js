import {THREE,GREEN,AMBER,PALE,basic,css,axes,calm,FONT,$} from "../engine.js";
import {oscillator,squeezed,jumps,sse,rng,ev} from "../sim/open.js";
import {link,tag} from "./list.js";
const M=48,DT=.01,TF=20,NG=54,LIM=4.8,DX=2*LIM/(NG-1),TALL=innerWidth<innerHeight,X0=TALL?2.5:4,Z0=-5.6,W=TALL?4.4:6.4,KIND=["position","damped"];
const mean=(kind,t)=>2*Math.cos(t)*(kind==="damped"?Math.exp(-.1*t):1);
// TALL: on a phone held upright the tables are smaller and closer, so both hills stay in view.
export default {name:"Quantum jumps or noise",label:"Live simulation: the same system told two ways",hint:"One hill jumps. The other drifts. Can you tell which?",exit:{x:6.6},start:{z:TALL?7.2:4.6,pitch:-.05},
 info:`<h2 id="ih" tabindex="-1" autofocus>Does a quantum system jump or drift?</h2>${tag("Live simulation")}
 <p>When a quantum system leaks information into its surroundings, there is more than one way to tell the story of a single run. In one, the state evolves smoothly and is broken by sudden <b>jumps</b>, like clicks in a detector. In the other it is nudged all the time by <b>continuous noise</b>. The paper works out both for the same simple system: a particle in a bowl.</p>
 <h3>What you see</h3><p>Each hill is a Wigner function, a map of where the particle is (left to right) and how fast it moves (front to back). One hill follows the jump story, the other the noise story, and they swap sides at random. Violet means the map has gone negative, which no ordinary probability can do.</p>
 <h3>What to do</h3><p>Watch both hills and decide which one jumps. Look for a sudden change of shape or a violet pit. Then press <b>Average 200 runs</b>. Every hill you see is then the average map of many separate runs, computed here in your browser. When all 200 are in, the tables slide together so you can compare the two. The sliding is for show; the shapes are not.</p>
 <h3>What to notice</h3><ul><li>The noisy hill stays a simple smooth hill for ever. Only its centre wanders.</li><li>After a jump, the jump hill can break into several peaks with violet pits between them.</li><li>Average enough runs of either kind and you get exactly the same answer. With 200 runs a small difference is left, and it is only chance. The left wall shows the same thing for the average position.</li></ul>
 <h3>The equations</h3><p class="eq">Average: dρ/dt = −i[H, ρ] + LρL† − ½{L†L, ρ}</p><p class="eq">Jump: ψ → Lψ, with chance ⟨L†L⟩dt</p><p class="eq">Noise: dψ = (…)dt + (L − ⟨L⟩)ψ(dξ₁ + i dξ₂)/√2</p>
 <p>H is a harmonic oscillator with frequency 1. L = √γ x when position is being watched, and L = √(γ/2)(x + ip) when energy leaks out, with γ = 0.2. Both runs start from the paper's example: a squeezed packet centred at x = 2.</p>
 <h3>Read more</h3><p>${link("https://doi.org/10.1088/1751-8121/ac9d73","Paper in J. Phys. A")}<br>${link("https://arxiv.org/abs/2203.11530","Paper on arXiv")}</p>`,
 build(c){c.hall({z0:-30});
  c.board(-1,1.2,"One story: jumps","Smooth motion, broken by sudden clicks. After a click the hill can split.","Violet pits are places where the map goes negative.",{size:60});
  c.board(1,1.2,"The other: noise","Constant tiny nudges. The hill keeps its shape and only its centre wanders.","",{size:60});
  c.board(1,-13,"Same average","The two stories look nothing alike. Average many runs and they agree exactly.","Press Average 200 runs, watch the two hills, then look at the left wall.",{size:60});
  c.board(1,-21.5,"The paper","Quantum-jump vs stochastic Schrödinger dynamics for Gaussian states with quadratic Hamiltonians and linear Lindbladians. J. Phys. A, 2022.","Click for more.",{size:58});
  c.spot(-2.3,-1.4,"What is the hill?","<p>It is a map of one quantum particle. Left to right is position, front to back is speed. The hill circles because the particle swings back and forth in a bowl.</p><p>Violet areas are negative. No ordinary probability can be negative, so violet is a sign of truly quantum behaviour.</p>");
  c.spot(2.3,-1.4,"Why do the two sides differ?","<p>They describe different ways of watching the same system. A click detector gives jumps. A detector that reads a continuous, noisy signal gives drift. The system and its surroundings are the same in both.</p>");
  c.spot(-6.4,-15.5,"What does the left wall show?","<p>The average position over many runs. Green is the average of the jump runs, amber the average of the noise runs, and white the exact answer from the paper.</p><p>With few runs they are ragged. With more they close in on the white curve.</p>");
  // Two tables. Which one tells the jump story is random, so they start pale and unnamed.
  const NET=`uniform float n;varying float d;varying vec2 u;float ln(float v){float f=abs(fract(v-.5)-.5)/fwidth(v);return 1.-min(f/1.6,1.);}void main(){float g=max(ln(u.x*n/2.),ln(u.y*n/2.));if(g<.25)discard;vec3 c=d>=-.002?vec3(1.,.62,.16):vec3(.72,.5,1.);gl_FragColor=vec4(c*(.45+.55*g),1.);}`;
  const mk=(s,name)=>{const g=c.add(new THREE.Group()),o=c.surface(NG,W,0,.75,0,PALE,8),m=basic(PALE);g.position.set(s*X0,0,Z0);g.add(o.m);
   const put=(geo,mat,x,y,z)=>{const q=new THREE.Mesh(geo,mat);q.position.set(x,y,z);g.add(q);return q;};for(const q of[-1,1]){put(new THREE.BoxGeometry(W+.1,.05,.05),m,0,.75,q*W/2);put(new THREE.BoxGeometry(.05,.05,W+.1),m,q*W/2,.75,0);}
   const net=new THREE.Mesh(o.m.geometry,new THREE.ShaderMaterial({side:THREE.DoubleSide,uniforms:o.m.material.uniforms,vertexShader:o.m.material.vertexShader,fragmentShader:NET}));net.position.y=.79;net.visible=false;net.frustumCulled=false;g.add(net);
   const flash=put(new THREE.PlaneGeometry(W,4.4),basic(PALE,{transparent:true,opacity:0,depthWrite:false,side:THREE.DoubleSide}),0,2.95,-W/2),word=(t,col,w,h,y,z)=>{const q=c.text(w,h,[[t,h>.6?60:34,col]],0,y,z,0,{clear:true,center:true});g.add(q);return q;};
   const axis=word("position →",css.d,3.6,.5,.42,W/2+.04),tags={ask:word("Hill "+name,css.w,3,.8,4.1,-W/2+.05),jump:word("Jumps",css.g,4.4,.8,4.1,-W/2+.05),noise:word("Noise",css.a,4.4,.8,4.1,-W/2+.05)};
   const box=put(new THREE.BoxGeometry(W,2.4,W),basic(0,{visible:false}),0,1.6,0);box.userData.f=()=>guess(s<0?0:1);
   return{s,g,o,net,flash,axis,tags,box,name,as(k){for(const q in tags)tags[q].visible=q===k;const C=new THREE.Color(k==="jump"?GREEN:k==="noise"?AMBER:PALE);m.color.copy(C);o.m.material.uniforms.k.value=[C.r,C.g,C.b];}};};
  const T=[mk(-1,"A"),mk(1,"B")];let Jt=T[0],Nt=T[1];
  // The sign over the tables: what to do now, and how it went.
  const sc=document.createElement("canvas");sc.width=1024;sc.height=208;const sg=sc.getContext("2d"),stx=new THREE.CanvasTexture(sc);stx.colorSpace=THREE.SRGBColorSpace;c.add(new THREE.PlaneGeometry(6.4,1.3),basic(0xffffff,{map:stx,transparent:true,fog:false}),0,5.1,Z0-W/2+.08);
  const sign=(big,small,col=css.w)=>{sg.clearRect(0,0,1024,208);sg.textAlign="center";sg.fillStyle=col;let z=84;do sg.font=`700 ${z}px ${FONT}`;while(sg.measureText(big).width>1000&&(z-=4));sg.fillText(big,512,92);sg.fillStyle=css.d;z=56;do sg.font=`${z}px ${FONT}`;while(sg.measureText(small).width>1000&&(z-=2));sg.fillText(small,512,168);stx.needsUpdate=true;};
  const single=c.screen(10.6,5.2,-2.6,3.3,-29.8,0,100),many=c.screen(8,4.4,-8.66,3.1,-15.5,Math.PI/2,100);
  // position wave functions of the oscillator states on the points the Wigner sum needs
  const NP=2*NG-1+NG,xs=[...Array(NP)].map((_,i)=>-LIM+(i-NG)*DX+DX/1),basis=[];for(let k=0;k<M;k++)basis.push(new Float64Array(NP));xs.forEach((x,q)=>{let a=0,b=Math.PI**-.25*Math.exp(-x*x/2);for(let k=0;k<M;k++){basis[k][q]=b;const t=Math.sqrt(2/(k+1))*x*b-Math.sqrt(k/(k+1))*a;a=b;b=t;}});
  const off=xs.findIndex(x=>Math.abs(x+LIM)<1e-9),NY=30,co=new Float64Array(NG*NY),si=new Float64Array(NG*NY);for(let j=0;j<NG;j++)for(let y=0;y<NY;y++){const p=-LIM+j*DX;co[j*NY+y]=Math.cos(2*p*y*DX);si[j*NY+y]=Math.sin(2*p*y*DX);}
  const a=new Float64Array(NP),b=new Float64Array(NP);
  function wigner(s,o){a.fill(0);b.fill(0);for(let k=0;k<M;k++){const r=s.r[k],i=s.i[k],f=basis[k];for(let q=0;q<NP;q++){a[q]+=r*f[q];b[q]+=i*f[q];}}
   for(let i=0;i<NG;i++){const cr=[],ci=[];for(let y=0;y<NY;y++){const u=off+i+y,d=off+i-y;if(u>=NP||d<0){cr.push(0);ci.push(0);continue;}cr.push(a[u]*a[d]+b[u]*b[d]);ci.push(a[u]*b[d]-b[u]*a[d]);}
    for(let j=0;j<NG;j++){let w=cr[0];for(let y=1;y<NY;y++)w+=2*(cr[y]*co[j*NY+y]-ci[y]*si[j*NY+y]);o.v[j*NG+i]=w*DX/Math.PI;}}o.show();}
  let kind=0,sj,sn,jump,noise,t,acc,nj,glow=0,since=9,tr,paint=0,B,avg=null,w=null,hold=0,R=rng(Date.now());
  let mode="ask",right=0,tries=0,movies=[],now=null,old=null,mix=1,age=0,clock=0,past=0,slide=0;   // mode: ask, told, average
  const picks=T.map((q,i)=>c.button(q.name+" jumps",()=>guess(i))),next=c.button("New pair",()=>{reset();});
  const am=c.button("Average 200 runs",()=>{stop();mode="average";am.disabled=true;show();$("hint").style.opacity=0;tr.ask=false;one();now=old=null;movies=[];avg=null;clock=age=slide=0;sign("Averaging","1 run of each so far");c.say("Working out 200 runs of each story in your browser.");wall();
   w=c.worker(new URL("../sim/jumps-worker.js",import.meta.url),(m,from)=>{if(from!==w)return;avg={n:m.n,jump:m.jump,noise:m.noise,done:m.done};if(m.hills)movies.push(m);wall();if(m.done)stop();});w.postMessage({id:1,kind:KIND[kind],n:200,seed:Math.floor(Math.random()*1e9)});});
  c.choose(["Watch position","Leak energy"],i=>{kind=i;avg=null;reset();wall();if(i)c.say("Hard mode: energy leaks out, both hills shrink towards the bottom of the bowl, and the jumps are faint.");});
  const rs=c.read("score","right","t"),rt=c.read("t","time"),rj=c.read("j","jumps","t"),rn=c.read("neg","negative part: jumps","v"),rm=c.read("neg2","noise","v"),rd=c.read("diff","difference");
  for(const b of $("acts").children)b.style.whiteSpace="normal";const answers=[...$("read").children].slice(2,-1);   // readouts that would give the game away
  function stop(){w?.stop();w=null;}
  // Names, colours and clickable tables for the current mode.
  function show(){const ask=mode==="ask";Jt.as(ask?"ask":"jump");Nt.as(ask?"ask":"noise");for(const q of T){q.g.position.set(q.s*X0,0,Z0);q.net.visible=false;q.o.m.visible=q.axis.visible=true;q.flash.material.opacity=0;const k=c.clicks.indexOf(q.box);if(ask&&k<0)c.clicks.push(q.box);if(!ask&&k>=0)c.clicks.splice(k,1);}
   for(const b of picks)b.disabled=!ask;for(const b of[...picks,am]){b.style.borderColor="";b.style.opacity=b.disabled?.45:1;}if(ask)for(const b of picks)b.style.borderColor=css.a;else if(mode==="told")am.style.borderColor=css.a;for(const a of answers)a.hidden=ask;glow=0;paint=0;}
  function guess(i){if(mode!=="ask")return;const ok=T[i]===Jt,J=Jt.name,n=nj===1?"once":nj+" times";mode="told";if(nj){tries++;if(ok)right++;}show();hold=0;$("hint").style.opacity=0;
   if(!nj){sign(ok?"Yes, but too early":"No, and too early",J+" is the jump story, but it had not jumped yet",css.a);c.say("That one was pure luck, so it does not count. Next time wait for a sudden change.");}
   else{const pit=100*neg(Jt.o.v)>=1;sign(ok?"Right":"Not that one",`${J} had jumped ${n}`,ok?css.g:css.a);c.say((ok?"":"The clue is a sudden change of shape. ")+(pit?`${J} has violet pits right now. The noise hill never does.`:"The noise hill never changes suddenly and never turns violet.")+(tries>=3||right>=2?" Now the surprise: press Average 200 runs.":" The jump hill now flashes at every jump."));}}
  function reset(){stop();am.disabled=false;[Jt,Nt]=R.u()<.5?T:[T[1],T[0]];mode="ask";movies=[];now=old=null;B=oscillator(M,.2,KIND[kind]);sj=squeezed(M,2,2);sn=squeezed(M,2,2);jump=jumps(B,DT,R);noise=sse(B,DT,R,true);t=acc=nj=hold=0;tr={t:[0],j:[2],n:[2],hits:[]};show();sign("Which one jumps?","Watch both hills, then press A or B");c.say("Look for a sudden change of shape, or violet pits.");}
  const ts=[...Array(201)].map((_,i)=>i*TF/200);
  function wall(){many.paint((g,W,H)=>{const x=axes(g,W,H,{x:[0,TF],y:[-2.6,2.6],title:avg?`Average of ${avg.n} runs each`:"Average of many runs",xl:"time",xt:[0,5,10,15,20],yt:[-2,0,2]});x.plot(ts,ts.map(t=>mean(KIND[kind],t)),"#ffffff",6);if(avg){const q=[...Array(101)].map((_,i)=>i*TF/100);x.plot(q,avg.jump,css.g,3);x.plot(q,avg.noise,css.a,3);}x.key([["exact average","#ffffff"],["jump runs",css.g],["noise runs",css.a]],W-300,86);if(!avg){g.fillStyle=css.d;g.fillText("Press Average 200 runs",W/2-150,H-92);}});}
  function one(){single.paint((g,W,H)=>{const ask=tr.ask,x=axes(g,W,H,{x:[0,TF],y:[-5,5],title:"Average position in this one pair of runs",xl:"time",xt:[0,5,10,15,20],yt:[-4,-2,0,2,4]});
   if(!ask){g.strokeStyle="rgba(234,255,242,.35)";for(const h of tr.hits){g.beginPath();g.moveTo(x.X(h),60);g.lineTo(x.X(h),H-74);g.stroke();}}x.plot(ts,ts.map(t=>mean(KIND[kind],t)),"rgba(255,255,255,.5)",3,[8,8]);
   const A=Jt===T[0]?tr.j:tr.n,Bb=Jt===T[0]?tr.n:tr.j;if(ask){x.plot(tr.t,A,css.w,5);x.plot(tr.t,Bb,css.b,5);}else{x.plot(tr.t,tr.j,css.g,5);x.plot(tr.t,tr.n,css.a,5);}
   x.key(ask?[["A",css.w],["B",css.b],["average of all runs","#bcd"]]:[["jumps",css.g],["noise",css.a],["average of all runs","#bcd"]],W-360,86);});}
  const neg=v=>{let s=0;for(const x of v)if(x<0)s-=x;return s*DX*DX;};
  // Difference between the two maps: 0 when identical, 1 when they do not overlap at all.
  const gap=()=>{let s=0,z=0;for(let q=0;q<Jt.o.v.length;q++){const a=Jt.o.v[q],b=Nt.o.v[q];s+=Math.abs(a-b);z+=Math.abs(a)+Math.abs(b);}return s/z;};
  // Averaged maps: read the two films at the clock time, fading from the last count of runs to the new one.
  const film=(m,k,o,a,add,clock)=>{const f=m.hills[k],N=NG*NG,u=clock/TF*(f.length/N-1),i=Math.min(f.length/N-2,Math.floor(u)),h=u-i;for(let q=0;q<N;q++)o[q]=(add?o[q]:0)+a*((1-h)*f[i*N+q]+h*f[(i+1)*N+q]);};
  function average(dt){age+=dt;clock=(clock+dt*1.1)%TF;past=(past+dt*1.1)%TF;if(movies.length&&(!now||age>2.4)){old=now;now=movies.shift();mix=old?0:1;age=0;past=clock;if(!old)clock=4;if(now.done)clock=0;   // the last film starts from the beginning
    if(now.done){sign("Nearly the same",calm?"Green hill: jumps. Amber net: noise":"Now lay one on top of the other",css.g);c.say("200 runs each. Green hill: average of the jump runs. Amber net: average of the noise runs. The small gaps are chance.");}else{sign("Average of "+now.n+(now.n>1?" runs each":" run each"),now.n>1?"The two hills are getting more alike":"Two single runs, side by side");c.say("Each hill is now the average map of many separate runs.");}}
   if(!now)return;mix=Math.min(1,mix+dt*1.4);for(const[k,q]of[[0,Jt],[1,Nt]]){film(now,k,q.o.v,mix,false,clock);if(mix<1)film(old,k,q.o.v,1-mix,true,past);q.o.show();}
   if(now.done&&age>1.2&&slide<1){slide=calm?1:Math.min(1,slide+dt/3);const e=slide*slide*(3-2*slide);for(const q of T)q.g.position.x=q.s*X0*(1-e);Nt.o.m.visible=false;Nt.net.visible=true;Nt.axis.visible=Jt.tags.jump.visible=Nt.tags.noise.visible=false;
    if(slide===1){am.disabled=false;am.style.opacity=1;sign("Nearly the same hill","Green hill: jumps. Amber net: noise",css.g);}}}
  wall();reset();c.test={get s(){return{t,nj,mode,right,tries,jumpOn:Jt.name,slide,clock,n:now?.n,gap:gap(),neg:[neg(Jt.o.v),neg(Nt.o.v)],sum:[Jt.o.v.reduce((a,b)=>a+b)*DX*DX,Nt.o.v.reduce((a,b)=>a+b)*DX*DX],avg}}};
  return dt=>{if(mode==="average")average(dt);
   else{if(t<TF){acc+=dt*1.1;let g=0;while(acc>DT&&g++<20){acc-=DT;t+=DT;if(jump(sj)){nj++;tr.hits.push(t);if(mode==="told"&&since>.5){glow=1;since=0;}}noise(sn);if(Math.round(t/DT)%5===0){tr.t.push(t);tr.j.push(ev(B.X,sj)[0]);tr.n.push(ev(B.X,sn)[0]);}}
     if(t>=TF&&mode==="ask"){if(!nj){reset();c.say("Neither hill jumped in that whole run, so there was nothing to spot. Here is a new pair.");}else sign("Time is up. Which one?","The full story is on the far wall");}}else if((hold+=dt)>(mode==="ask"?20:8))reset();
    wigner(sj,Jt.o);wigner(sn,Nt.o);}
   since+=dt;glow=Math.max(0,glow-dt*1.8);Jt.flash.material.opacity=glow*(calm?.25:.55);
   if((paint-=dt)<0){paint=.3;const ask=mode==="ask",av=mode==="average",P=v=>(100*v).toFixed(0)+"%";tr.ask=ask;if(!av)one();rs(right+" of "+tries);if(!ask){const wait=av&&!now;rn(wait?"–":P(neg(Jt.o.v)));rm(wait?"–":P(neg(Nt.o.v)));rd(wait?"–":P(gap()));rj(av?"–":""+nj);}}rt((mode==="average"?clock:t).toFixed(1));};}};
