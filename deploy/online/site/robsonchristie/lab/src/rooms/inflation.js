import {THREE,css,axes,basic,calm,$} from "../engine.js";
import {model} from "../sim/inflation.js";
import {rng} from "../sim/open.js";
import {link,tag} from "./list.js";
import {stage,Y0,SC,END,ZS,NAMES} from "./inflation-stage.js";
let tour=null;
const COLS=14,ROWS=26,NP=COLS*ROWS,ME=6;
export default {name:"Quantum Stochastic Inflation",label:"Live simulation: 364 patches of space",hint:"Guess where the white ball will end: high, middle or low.",start:{z:6.6,pitch:-.02},exit:{x:6.6},
 info:`<h2 id="ih" tabindex="-1" autofocus>How does quantum jitter turn into ordinary chance?</h2>${tag("Live simulation")}
 <p>While the early universe inflated, tiny quantum ripples were stretched until they were larger than the visible universe of their time. Each stretch adds a small random push to the average field in a patch of space. Cosmologists usually model this as a random walk. The paper starts from quantum mechanics instead and asks when that picture is right.</p>
 <h3>Guess one patch</h3><p>Pick High, Middle or Low. All 364 patches start again and yours, in white, is followed for 10 e-folds. The three zones are set so that the paper's equation gives each one the same chance, one in three. Then every ball flies to a pile at its own field value. One patch is a guess. The shape of the crowd is not.</p>
 <h3>What you see</h3><p>The fan of lines is the real history of all 364 patches in this run, with time from left to right. In the pile, balls are grouped in steps of 0.8 and the curves show how many the full quantum prediction (white) and the random-walk formula (amber) expect in each step.</p><p>In the hall behind the fan, each ball is one patch. Its height is the average field in that patch, and it moves by the paper's equations. The far wall counts the balls and compares them with two predictions: the full quantum one (white) and the older random-walk one (amber).</p>
 <h3>What to try</h3><ul><li><b>Mass near zero.</b> The balls wander freely and both predictions agree. The quantum field really does act like a random walk.</li><li><b>Mass above 1.5.</b> The random-walk formula still expects spread, but the balls hardly move. A heavy field stays a quiet quantum oscillator, with purity near 1.</li></ul>
 <h3>The equation being solved</h3><p class="eq">dρ/dN = −i[K, ρ] + LρL† − ½{L†L, ρ}</p><p class="eq">K = P²/2HV + m²V Q²/2H + ¾{Q, P}</p><p>There is one operator L, so the random pushes and the friction come from the same source. For a free field this is exactly a Fokker-Planck equation for the Wigner function, and that is what the balls sample.</p>
 <p>Heights are in units of H/2π. Balls that drift out of the room stop at the floor or ceiling, but the wall chart keeps their true values. The floor grid is an illustration: it stretches with space, a factor of 2.7 per e-fold, and new lines appear as cells grow. With reduced motion it stays still. Every ball is drawn independently: in a real universe, neighbouring patches share part of their history.</p>
 <h3>Read more</h3><p>${link("https://arxiv.org/abs/2606.12636","Paper on arXiv")}<br>${link("https://github.com/rchristie95/QuantumStochasticInflation","Research code")}</p>`,
 build(c){c.hall({z0:-34,floor:false});
  c.board(-1,1.5,"Patches of space","Each ball is one patch. Its height is the average field in that patch.","Amber is above average, green below.",{size:56});
  c.board(1,-7,"Ripples keep arriving","Space stretches new quantum ripples into every patch. Each one gives a random push.","The same ripples also cause the friction.",{size:52});
  c.board(-1,-15.5,"Light or heavy?","A light field wanders like a drunkard's walk. A heavy one is pulled back and barely moves.","Slide the mass from 0 to 2.5.",{size:60});
  c.board(1,-23.5,"The paper","Quantum Stochastic Inflation. arXiv, 2026.","Click for the equation, paper and code.",{size:62});
  c.spot(-3.4,2.2,"Why do the balls jitter?","<p>Quantum fields are never still. During inflation, ripples too small to matter are stretched until they are as large as a patch. The patch then feels each one as a small shove, up or down at random.</p>");
  c.spot(-5.6,-4,"What is the fan of lines?","<p>Each line is the history of one patch, computed live. Left is the start, right is 10 e-folds later. One e-fold is space growing about 2.7 times wider.</p><p>All patches follow the same equation. When the field is light, they start close together and random pushes drive them apart. When it is heavy, the spread hardly changes.</p>");
  c.spot(1,-12,"What is the purity number?","<p>Purity measures how quantum a state still is. At 1 it is a single pure quantum state. Close to 0 it is a mixture that behaves like ordinary, classical chance.</p><p>Light fields fall towards 0. Heavy fields stay near 1.</p>");
  c.spot(-5.4,-28,"How do I read this chart?","<p>Bars count how many balls have each field value. The white curve is the paper's quantum prediction. The amber dashes are the older random-walk formula, which leaves out the field's momentum.</p><p>When the two curves lie on top of each other, the random-walk picture works.</p>");
  const geo=new THREE.SphereGeometry(.15,14,10),ball=new THREE.InstancedMesh(geo,new THREE.MeshLambertMaterial({color:0xffffff,emissive:0x224433}),NP),rod=new THREE.InstancedMesh(new THREE.BoxGeometry(.018,1,.018),basic(0xffffff),NP);ball.frustumCulled=rod.frustumCulled=false;c.scene.add(ball,rod);
  const px=new Float32Array(NP),pz=new Float32Array(NP),q=new Float64Array(NP),u=new Float64Array(NP),R=rng(Date.now()),M4=new THREE.Matrix4(),col=new THREE.Color();
  for(let i=0;i<NP;i++){const a=i%COLS,s=a<7?-1:1,j=a<7?a:a-7;px[i]=s*(1.35+1.02*j);pz[i]=-9.4-.86*Math.floor(i/COLS);}
  const plane=c.add(new THREE.PlaneGeometry(17,23),basic(0x39ff88,{transparent:true,opacity:.05,side:THREE.DoubleSide,depthWrite:false}),0,Y0,-20.2);plane.rotation.x=-Math.PI/2;
  const hist=c.screen(10.6,5.4,-2.6,3.5,-33.8,0,100),grow=c.screen(6.4,3.8,8.66,3.1,.3,-Math.PI/2,100);
  const tx=new Float32Array(NP),ty=new Float32Array(NP),st=stage(c,NP,ME,i=>{if(where.z>ZS-1)guess(i);});
  let where={z:0},toured=false,P,S,cl,N,run,track,acc,paint,th=0,bet=-1,ended=false,home=false,g=0,shown=0,tries=0,right=0;const H=.04;
  const mass=c.slider("mass","Mass of the field","massless","heavy",{max:50,value:6,show:v=>"m = "+(v/20).toFixed(2)+" H",on:()=>reset()}),cut=c.slider("cut",'Patch size<span class="wide"> cutoff</span>',"large patch","small patch",{value:35,show:v=>"σ = "+sig(v).toFixed(2),on:()=>reset()});
  function sig(v){return .05*Math.pow(20,v/100);}
  const picks=NAMES.map((n,i)=>c.button(n[0].toUpperCase()+n.slice(1),()=>guess(i),{pressed:false}));
  const hold=c.button("Pause",()=>{run=!run;if(ended)home=true;label();});
  function label(){hold.textContent=run?"Pause":ended&&N<END+.02?"Run on to 60":"Continue";}
  function guess(i){$("hint").style.opacity=0;reset(i);}
  const zone=v=>v>th?0:v<-th?2:1;
  const rn=c.read("n","e-folds N"),rs=c.read("s","spread of the balls","t"),rq=c.read("q","quantum prediction"),rc=c.read("c","random-walk formula","f"),rp=c.read("p","purity","v");
  function reset(b=-1){bet=b;ended=home=false;g=shown=0;picks.forEach((p,i)=>p.setAttribute("aria-pressed",i===b));P=model(mass()/20,sig(cut()));S=P.start.slice();cl=S[0];N=0;acc=0;paint=0;run=true;label();th=.430727*Math.sqrt(P.cov(S,END,400)[0]);track={n:[0],b:[S[0]],q:[S[0]],c:[cl]};P.st=P.step(H);const l=[Math.sqrt(S[0]),S[1]/Math.sqrt(S[0]),Math.sqrt(Math.max(0,S[2]-S[1]**2/S[0]))];
   for(let i=0;i<NP;i++){const a=R.g(),b=R.g();q[i]=l[0]*a;u[i]=l[1]*a+l[2]*b;}st.reset(th,bet,q);
   if(bet<0)st.say("Where will the white patch end?",css.w,"Press High, Middle or Low. The equation gives each zone the same chance: 1 in 3.");else st.say(`You said ${NAMES[bet]}.`,[css.a,css.w,css.g][bet],"Watch the white patch. Every other line is another patch obeying the same equation.");
   c.say(mass()/20>1.5?"Above m = 1.5 H the field is heavy: an oscillator, not a random walk.":"");}
  // 10 e-folds reached: say how the guess went and send every ball to the pile
  function finish(){$("hint").style.opacity=0;ended=true;run=false;label();const n=[0,0,0];let far=0;for(const v of q){n[zone(v)]++;far=Math.max(far,Math.abs(v));}st.pile(q,tx,ty,Math.sqrt(S[0]),Math.sqrt(cl));const z=zone(q[ME]),hit=z===bet;if(bet>=0){tries++;if(hit)right++;}
   const heavy=P.m>1.5,still=heavy&&S[0]<.09,crowd=`All 364: ${n[0]} high, ${n[1]} middle, ${n[2]} low. The equation expects about 121 each.`;
   st.say(bet<0?`The white patch ended ${NAMES[z]}.`:hit?`Right: it ended ${NAMES[z]}.`:`It ended ${NAMES[z]}, not ${NAMES[bet]}.`,[css.a,css.w,css.g][z],crowd+(still?` But none is over ${far.toFixed(far<.1?3:2)} H/2π from average.`:" One patch is luck. The crowd is not."));
   c.say((bet<0?"Your turn: press High, Middle or Low.":`Guesses right: ${right} of ${tries}. Luck alone gives 1 in 3.`)+(bet<0?"":still?" A heavy field barely moves.":heavy?"":" Now slide the mass to heavy and guess again."));}
  const variance=()=>{let m=0,v=0;for(const x of q){m+=x;v+=x*x;}return v/NP-(m/NP)**2;};
  function charts(){const sd=Math.sqrt(S[0]),sc=Math.sqrt(cl),R0=[.05,.1,.2,.5,1,2,5,10,20,50].find(r=>r>=2.9*sd)||50,nb=31,w=2*R0/nb,h=new Float64Array(nb);let out=0;for(const x of q){const k=Math.floor((x+R0)/w);if(k>=0&&k<nb)h[k]++;else out++;}
   const g1=(x,s)=>NP*w*Math.exp(-x*x/2/s/s)/s/Math.sqrt(2*Math.PI),top=1.35*Math.max(g1(0,sd),...h),xs=[...Array(161)].map((_,i)=>-R0+R0*i/80);
   hist.paint((g,W,Hh)=>{const a=axes(g,W,Hh,{x:[-R0,R0],y:[0,top],title:"How many patches have each field value",xl:"field value, in units of H/2π",xt:[-R0,-R0/2,0,R0/2,R0]});g.fillStyle="rgba(57,255,136,.6)";for(let k=0;k<nb;k++){const x=a.X(-R0+k*w);g.fillRect(x+1,a.Y(h[k]),a.X(-R0+(k+1)*w)-x-2,a.Y(0)-a.Y(h[k]));}
    a.plot(xs,xs.map(x=>g1(x,sd)),"#ffffff",5);a.plot(xs,xs.map(x=>g1(x,sc)),css.a,5,[14,10]);a.key([["quantum prediction","#ffffff"],["random-walk formula",css.a],["patches in this room",css.g]]);});
   const T=Math.max(10,N),mx=1.25*Math.max(...track.q,...track.c,.02);grow.paint((g,W,Hh)=>{const a=axes(g,W,Hh,{x:[0,T],y:[0,mx],title:"Spread over time",xl:"e-folds N",xt:[0,T/2,T],yt:[0,mx/2,mx],fx:v=>v.toFixed(0),fy:v=>v<.095?v.toFixed(3):v.toFixed(1),pad:[90,58,30,74]});a.plot(track.n,track.b,css.g,3);a.plot(track.n,track.q,"#ffffff",4);a.plot(track.n,track.c,css.a,4,[12,8]);});
   rs(Math.sqrt(track.b.at(-1)).toFixed(sd<.1?3:2));rq(sd.toFixed(sd<.1?3:2));rc(sc.toFixed(2));rp(P.purity(S).toFixed(2));}
  reset();tour=(m,dt)=>{if(toured){toured=false;reset();m.x=0;m.z=6.6;}m.x+=(0-m.x)*Math.min(1,dt*2);if(m.z>5.8)m.z=Math.max(5.8,m.z-2.2*dt);else if(!ended&&m.z>ZS){if(!run){run=true;label();}}else if(!home&&shown<9&&m.z>ZS);else{if(!home){home=run=true;label();}m.z-=2.2*dt;}toured=m.z<-27;return{x:m.x,z:m.z,end:toured};};
  c.quit=()=>{tour=null;ball.dispose();rod.dispose();};
  c.test={get s(){return{N,S,cl,v:variance(),P,q,th,bet,ended,g,tries,right}},guess,reset};
  return(dt,t,me)=>{where=me;if(ended&&!home&&me.z<ZS-3){home=run=true;label();}   // walking on into the hall sets the balls moving again
   if(run&&N<60){acc+=dt*.9;while(acc>=H&&run){acc-=H;const{E,l}=P.st;for(let i=0;i<NP;i++){const a=R.g(),b=R.g(),x=q[i],y=u[i];q[i]=E[0]*x+E[1]*y+l[0]*a;u[i]=E[2]*x+E[3]*y+l[1]*a+l[2]*b;}S=P.cov(S,H,2);cl=P.classical(cl,H);N+=H;if(Math.round(N/H)%5===0){track.n.push(N);track.b.push(variance());track.q.push(S[0]);track.c.push(cl);}st.step(N,q);if(!ended&&N>=END-H/2)finish();}}
   const wide=Math.exp(N);rn(N.toFixed(1)+`, space ×${wide<1e6?Math.round(wide).toLocaleString("en"):"10^"+(N/Math.LN10).toFixed(0)}`+(N>=60?" (end)":""));if((paint-=dt)<0){paint=.25;charts();}
   // g runs 0 to 1 as the balls fly to the pile, and back once you walk on into the hall
   const to=ended&&!home&&me.z>ZS-1?1:0;shown=to?shown+dt:0;g=calm?to:Math.min(1,Math.max(0,g+(to?dt/3:-dt/1.5)));if(to&&shown<.7&&!calm)g=0;st.frame(N,q[ME],g,t);
   for(let i=0;i<NP;i++){const y0=Math.min(7.6,Math.max(.16,Y0+SC*q[i])),k=.4+.6*Math.min(1,Math.abs(q[i])/2),w=Math.min(1,Math.max(0,g*1.6-.6*((i*.618034)%1))),e=w*w*(3-2*w),x=px[i]+(tx[i]-px[i])*e,y=y0+(ty[i]-y0)*e,z=pz[i]+(ZS-pz[i])*e,s=(i===ME?1.5:1)*(1-.3*e);
    M4.makeScale(s,s,s).setPosition(x,y,z);ball.setMatrixAt(i,M4);q[i]>0?col.setRGB(1,1-.42*k,.75-.7*k):col.setRGB(.6-.58*k,1,.75-.5*k);if(e>.5){const h=zone(q[i]);h===0?col.setRGB(1,.58,.08):h===1?col.setRGB(.8,.92,.85):col.setRGB(.03,1,.3);}if(i===ME)col.setRGB(1,1,1);ball.setColorAt(i,col);
    const L=y0-Y0;M4.makeScale(1-e,Math.max(.001,Math.abs(L)*(1-e)),1-e).setPosition(px[i],Y0+L/2,pz[i]);rod.setMatrixAt(i,M4);rod.setColorAt(i,col.multiplyScalar(.45));}
   ball.instanceMatrix.needsUpdate=rod.instanceMatrix.needsUpdate=true;ball.instanceColor.needsUpdate=rod.instanceColor.needsUpdate=true;};},
 // Tour: wait in front of the fan until the pile has formed, then set the field running again and walk through the hall
 walk(me,dt){return tour?tour(me,dt):null;}};
