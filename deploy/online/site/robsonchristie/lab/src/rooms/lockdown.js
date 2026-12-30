import {THREE,GREEN,AMBER,basic,css,$,FONT,calm,clamp,debug} from "../engine.js";
import {V,PHI_TRUE,PHI_FALSE} from "../sim/lockdown.js";
import {link,tag} from "./list.js";
import {LEN,RAMP,zOf,nOf,ground,floorAt,linkOf,bridges,bars,universes,sound} from "./lockdown-show.js";
const NF=151,NX=181,HALF=9,GATE=5.5,CUT=.1;   // CUT: we call it lockdown once the link is under 10%
const GOALS=[
 {t:"Free the universe",d:"Get the false vacuum below 15%.",ok:(f)=>f<.15,tip:(f,n,h)=>h>4?"Give the field more time.":"Expansion is slow enough. Try less environment.",won:"Slow expansion let the field find the deeper valley."},
 {t:"Trap it",d:"Get the false vacuum above 42%.",ok:(f)=>f>.42,tip:()=>"Give the field less time.",won:"Fast expansion raised the barrier before the field could choose."},
 {t:"Lock it early",d:"Lockdown before N = 0.5, at least 25% false.",ok:(f,n)=>n!==null&&n<.5&&f>=.25,tip:(f,n)=>f<.25?"Too few are trapped. Speed up a little.":"The bridges last too long. More environment, or slower expansion.",won:"Expansion set the odds. The environment broke the bridges."}];
let lockZ=null;                              // where lockdown happens in the hall, or null
export default {name:"Cosmic Lockdown",label:"Computing…",hint:"Walk the ridge to move through time. Step off it into a valley.",start:{z:GATE,pitch:-.08},exit:{x:0},stop:4,
 walk(me,dt){const z=me.z-2.2*dt,to=lockZ!==null&&z<lockZ+3&&z>-LEN-3?PHI_FALSE:0,x=me.x+clamp(to-me.x,-2*dt,2*dt);return{x,z,end:z<-42.6};},
 info:`<h2 id="ih" tabindex="-1" autofocus>Can the universe get stuck in the wrong valley?</h2>${tag("Live simulation")}
 <p>A field that fills space can settle in one of two valleys: the deeper <b>true vacuum</b>, on your left, or the shallower <b>false vacuum</b>, on your right. You walk along the ridge between them. As space expands, the valleys deepen on both sides.</p>
 <h3>Three challenges</h3><p>Use the two sliders to free the universe, trap it, then lock it early. The goals are on the low sign at the start.</p>
 <h3>Expansion picks the odds</h3><p>When expansion is slow, the field has time to find the deeper valley. When it is fast, the barrier rises too quickly and both valleys end up with similar odds.</p>
 <h3>The environment locks the door</h3><p>Turn the environment up and the odds barely move. What changes is the link between the valleys. It is drawn twice: as the bridges over the ridge, and as the two pale corners of the square picture at the top right. Once the link has gone, tunnelling from one valley to the other is strongly suppressed. That is the lockdown. The paper expects only rare hops over the barrier after that.</p>
 <p>In this room, bars rise along the ridge once the link is under 10% of the most it could be. The 10% is our mark for the exhibit, not a number from the paper: the simulated link fades smoothly. With a weak environment and fast expansion it may not get that low before the hall ends.</p>
 <p>The bars do not set the odds. In this simulation the rising barrier has nearly settled them by then, even with no environment. After the bars, the average odds shift by less than 2 percentage points at the settings we checked, and a few single histories are still making up their minds.</p>
 <h3>One universe</h3><p>"All histories" averages over everything that could happen. "One universe" follows a single random history, which ends up in one valley. "Send 25" runs 25 of them. Each light follows the average field value of its own history, and comes to rest at the far end of the hall.</p>
 <h3>The equation being solved</h3><p class="eq">∂ρ/∂N = −i[K(N), ρ] − ½ Γ(N) [φ, [φ, ρ]]</p><p class="eq">K = e<sup>−3N</sup> π²/2H + e<sup>3N</sup> V(φ)/H <br>Γ ∝ λ² e<sup>6N</sup></p>
 <p>The parameters come from the paper's public code. It describes one averaged field mode with values chosen for illustration, so the percentages are not predictions for our universe. Heights in the room are compressed so that everything fits.</p><p>The glow, the odds, the link strength and the paths of the lights are simulated. The arch shape of the bridges, the bars and the way broken strands hang are illustration.</p>
 <h3>Read and watch</h3><p>${link("https://doi.org/10.1088/1475-7516/2026/09/125","Paper in JCAP")}<br>${link("https://arxiv.org/abs/2512.14204","Paper on arXiv")}<br>${link("https://github.com/rchristie95/CosmicLockdownMatlabAndMathematica","Research code")}<br>${link("https://youtu.be/9eTMlHxSXD0","Anton Petrov's video")}<br>${link("https://www.youtube.com/watch?v=0qqDlqXxzQ8","Sabine Hossenfelder's video")}</p>`,
 build(c){c.hall({w:9,z0:-46.6,z1:8.6,h:8.1,rib:6,floor:false});
  const rho=new Float32Array(NF*NX),tex=new THREE.DataTexture(rho,NX,NF,THREE.RedFormat,THREE.FloatType);tex.needsUpdate=true;
  // The floor is the potential itself. Rows before and after the simulated time span are plain landing.
  const COLS=91,zs=[8.6];for(let i=0;i<NF;i++)zs.push(-LEN*i/(NF-1));for(let i=1;i<=12;i++)zs.push(-LEN-RAMP*i/12);zs.push(-46.6);
  const geo=new THREE.PlaneGeometry(1,1,COLS-1,zs.length-1),pos=geo.attributes.position,uvA=geo.attributes.uv;
  zs.forEach((z,r)=>{for(let q=0;q<COLS;q++){const i=r*COLS+q,x=-HALF+2*HALF*q/(COLS-1);pos.setXYZ(i,x,floorAt(x,z),z);uvA.setXY(i,(2*q+.5)/NX,(clamp(r-1,0,NF-1)+.5)/NF);}});
  const land=new THREE.Mesh(geo,new THREE.ShaderMaterial({side:THREE.DoubleSide,uniforms:{t:{value:tex},gate:{value:0}},
   vertexShader:`uniform sampler2D t;varying float d;varying vec3 p;varying float dist;void main(){d=texture2D(t,uv).r;p=position;vec4 m=modelViewMatrix*vec4(p,1.);dist=-m.z;gl_Position=projectionMatrix*m;}`,
   fragmentShader:`varying float d;varying vec3 p;varying float dist;uniform float gate;float ln(float v,float w){float f=abs(fract(v-.5)-.5)/max(fwidth(v),1e-5);return 1.-min(f/w,1.);}
   void main(){float g=max(ln(p.x,1.),ln(p.z/1.2,1.))*.7;if(p.y<-.06)g=max(g,ln(p.y*2.5,1.1));vec3 side=mix(vec3(.12,1.,.45),vec3(1.,.72,.22),smoothstep(-.6,.6,p.x));float on=step(-${LEN}.05,p.z)*step(p.z,.05),b=(1.-exp(-6.*d))*on;
   vec3 c=vec3(.0,.035,.014)+g*mix(vec3(.02,.24,.10),side*.34,smoothstep(-.1,-1.5,p.y))+side*b*(.8+.35*g);
   c+=vec3(.4,.9,.6)*exp(-abs(p.z-gate)*5.)*.45*on;gl_FragColor=vec4(mix(c,vec3(0.,.012,0.),smoothstep(18.,58.,dist)),1.);}`}));
  land.frustumCulled=false;c.scene.add(land);const snd=sound();c.quit=()=>{tex.dispose();snd.stop();lockZ=null;};
  c.board(-1,-4,"Two valleys","The field can settle left, in the deeper true vacuum, or right, in the shallower false one.","Each step forward is a step in time. Watch the valleys deepen.",{size:62});
  c.board(1,-13,"Expansion picks the odds","Slow: the field finds the deeper valley. Fast: the barrier rises first, and the odds end up nearly even.","Try both ends of the slider.",{size:50});
  c.board(-1,-22,"The environment locks it in","More environment hardly shifts the odds. It breaks the link between the valleys, drawn as bridges.","No link, no coherent tunnelling.",{size:50});
  c.board(1,-31,"The paper","Cosmic Lockdown: When Decoherence Saves the Universe from Tunneling. JCAP, 2026.","Click for the equation, paper, code and videos.",{size:62});
  c.spot(-6.6,1.2,"What is the glow on the ground?","<p>It is the probability of finding the field at each value. Left to right is the value of the field. Front to back is time, counted in e-folds: one e-fold is space growing about 2.7 times.</p><p>Green is the side of the true vacuum, amber the side of the false one.</p>");
  c.spot(6.4,-9.5,"What is the curtain ahead of me?","<p>It is a slice through the glow, a few steps ahead of you. The numbers below the view are for that moment. A tall peak means the field is very likely to have that value.</p>");
  c.spot(2.6,-1.6,"What are the bridges?","<p>Each bridge shows how strongly the two valleys are linked at that moment. Whole and bright means fully linked. As the environment leaks away the link, the strands part in the middle.</p><p>The strength comes from the simulation. The arch shape is an illustration.</p>");
  c.spot(-2.6,-6.4,"What are the bars on the ridge?","<p>Lockdown. They start where the link falls under 10%. More environment brings them closer to you. With no environment they never appear.</p><p>The bars are an illustration, and 10% is our choice, not the paper's: the simulated link fades smoothly. You can't walk through them, but the field is not perfectly stuck. Tunnelling is strongly suppressed, and rare hops over the barrier remain possible.</p>");
  for(let N=-2;N<=1.001;N+=.5)c.text(2,.5,[["N = "+N.toFixed(1),42,css.g]],-7.6,.32,zOf(N)-.2,.35,{clear:true});
  const ends=[[PHI_TRUE,GREEN,"True vacuum",css.g],[PHI_FALSE,AMBER,"False vacuum",css.a]].map(([x,col,name,cs])=>{for(const[w,h,dx,y]of[[.16,5,-1.7,2.5],[.16,5,1.7,2.5],[3.56,.16,0,5]])c.add(new THREE.BoxGeometry(w,h,.16),basic(col),x+dx,y,-46.2);
   const glow=c.add(new THREE.PlaneGeometry(3.3,5),basic(col,{transparent:true,opacity:.12}),x,2.5,-46.3);c.text(4,.8,[[name,64,cs]],x,5.8,-46.1,0,{clear:true,center:true});return{x,col,glow,n:0};});
  const gate=new THREE.Group();c.scene.add(gate);
  const gGeo=new THREE.BufferGeometry(),gp=new Float32Array(NX*6),gc=new Float32Array(NX*6),gi=[];
  for(let i=0;i<NX;i++){const x=-HALF+i/10;gp[i*6]=gp[i*6+3]=x;const q=new THREE.Color(x<0?GREEN:AMBER);for(const o of[0,3]){const k=o?1:.25;gc[i*6+o]=q.r*k;gc[i*6+o+1]=q.g*k;gc[i*6+o+2]=q.b*k;}if(i)gi.push(2*i-2,2*i-1,2*i,2*i,2*i-1,2*i+1);}
  gGeo.setAttribute("position",new THREE.BufferAttribute(gp,3));gGeo.setAttribute("color",new THREE.BufferAttribute(gc,3));gGeo.setIndex(gi);
  const sheet=new THREE.Mesh(gGeo,basic(0xffffff,{vertexColors:true,transparent:true,opacity:.62,side:THREE.DoubleSide,depthWrite:false}));sheet.frustumCulled=false;gate.add(sheet);
  const tGeo=new THREE.BufferGeometry(),tp=new Float32Array(NX*3);tGeo.setAttribute("position",new THREE.BufferAttribute(tp,3));const top=new THREE.Line(tGeo,new THREE.LineBasicMaterial({color:0xeafff2}));top.frustumCulled=false;gate.add(top);
  const bGeo=new THREE.BufferGeometry(),bp=new Float32Array(NX*3);bGeo.setAttribute("position",new THREE.BufferAttribute(bp,3));const base=new THREE.Line(bGeo,new THREE.LineBasicMaterial({color:0xbfffd8}));base.frustumCulled=false;gate.add(base);
  c.figure('<canvas width="64" height="64" role="img" aria-label="Density matrix of the field. The two off-diagonal corners are the link between the valleys."></canvas><figcaption><span>Pale corners</span>: the link between the valleys</figcaption>');
  const mx=$("link").querySelector("canvas").getContext("2d"),mi=mx.createImageData(64,64);
  // Signs: the goals at your feet, and a marker that hangs where lockdown happens.
  const board=c.screen(3.7,1.45,0,.36,1.7,0,190),sign=c.screen(3.5,.82,0,4.5,0,0,150),score=c.screen(7,.8,0,7.05,-46.2,0,120);sign.m.visible=false;board.m.rotation.x=-1.05;if(innerWidth<innerHeight){board.m.scale.setScalar(.85);board.m.position.z=1;}sign.m.material.depthTest=false;sign.m.material.transparent=true;sign.m.renderOrder=5;
  const arches=bridges(c),fence=bars(c),lights=universes(c,ends,land1);
  const LK=new Float32Array(NF);let avg=[],solo=[],one=false,job=0,sim=null,sim1=null,counter=null,last="",lockN=null,ready=false,goal=0,event="",quiet=null,score3=[0,0,0],sent=0,shake=0,passed=false,side=0,eye=0,greeted=false;
  const seed=()=>Math.floor(Math.random()*1e9),url=new URL("../sim/lockdown-worker.js",import.meta.url),pct=f=>(100*f).toFixed(0)+"%";
  const hub=c.slider("hub",'Expansion<span class="wide"> speed</span>',"slow","fast",{value:35,show:v=>"H = "+(.05*Math.pow(15,v/100)).toFixed(2),on:again}),lam=c.slider("lam","Environment","none","strong",{max:20,value:5,show:v=>"λ = "+(v/100).toFixed(2),on:again});
  const H=()=>.05*Math.pow(15,hub()/100),L=()=>lam()/100,frames=()=>one?solo:avg;
  c.choose(["All histories","One universe"],i=>{one=!!i;last="";if(one){room4(1);follow();}else{sim1?.stop();sim1=null;paint();state();}});
  const many=c.button("Send 25",()=>{if(L()===0){tell("With no environment, nothing makes a universe choose. Turn the environment up first.");return;}send(25);});
  c.button("Sound",b=>{const v=b.getAttribute("aria-pressed")!=="true";b.setAttribute("aria-pressed",v);snd.toggle(v);last="";},{pressed:false});
  const rn=c.read("n","e-folds N"),rt=c.read("t","true vacuum","t"),rf=c.read("f","false vacuum","f"),rl=c.read("l","link","v"),rp=c.read("p","purity");

  // ---- words on screen
  const tallyText=()=>{const n=score3[0]+score3[1]+score3[2];return n?`${n} universe${n>1?"s":""} landed: ${score3[0]} true, ${score3[1]} false${score3[2]?`, ${score3[2]} not settled`:""}.`:"";};
  function talk(){const g=GOALS[goal];let a=event;if(!a){if(!g)a="All three done. Expansion set the odds; the environment broke the bridges.";else{a=`Goal ${goal+1} of 3: ${g.d}`;if(ready){const f=avg[NF-1].pFalse;a+=` Now ${pct(f)}${goal===2?lockN===null?", no lockdown":", lockdown at "+lockN.toFixed(2):""}. ${g.tip(f,lockN,hub())}`;}}}c.say([a,tallyText()].filter(Boolean).join(" "));}
  function tell(t,ms=9000){event=t;quiet?.();quiet=c.later(()=>{event="";talk();},ms);talk();}
  const state=()=>c.state(one?(solo.length<NF?"Computing one universe…":"Live simulation: one random universe"):ready?"Live simulation: average of all histories":"Computing…");
  function signs(){board.paint((g,w,h)=>{g.textBaseline="middle";GOALS.forEach((q,i)=>{const y=h*(i+.5)/3+(i-1)*-4,done=i<goal,now=i===goal;g.strokeStyle=g.fillStyle=done?css.g:now?css.a:"#4d7a5c";g.lineWidth=4;g.strokeRect(26,y-15,30,30);if(done)g.fillRect(33,y-8,16,16);
     g.font=`700 33px ${FONT}`;g.fillText(q.t,74,y-13);g.font=`22px ${FONT}`;g.fillStyle=done||now?css.w:"#7fa88d";g.fillText(q.d,74,y+18);});});
   score.paint((g,w,h)=>{g.textAlign="center";g.textBaseline="middle";g.font=`34px ${FONT}`;g.fillStyle=css.w;g.fillText(tallyText()||"Universes come to rest here",w/2,h/2);});}
  function placeLock(){sign.m.visible=lockN!==null;lockZ=lockN===null?null:zOf(lockN);passed=null;if(lockN===null)return;sign.m.position.z=lockZ;sign.paint((g,w,h)=>{g.textAlign="center";g.textBaseline="middle";g.fillStyle=css.a;g.font=`700 44px ${FONT}`;g.fillText("LOCKDOWN  N = "+lockN.toFixed(2),w/2,h*.36);g.font=`28px ${FONT}`;g.fillStyle=css.w;g.fillText("our mark: link under 10%",w/2,h*.74);});}

  // ---- simulations
  const put=f=>{rho.set(f.rho,f.index*NX);tex.needsUpdate=true;};
  function paint(){rho.fill(0);for(const f of frames())put(f);tex.needsUpdate=true;last="";}
  function again(){clearTally();event="";quiet?.();start();talk();}
  function start(){sim?.stop();avg=[];ready=false;lockN=null;placeLock();arches.clear();if(!one)paint();const id=++job;state();
   sim=c.worker(url,(m,w)=>{if(m.id!==job)return;if(m.done){ready=true;w.stop();state();judge();return;}if(!m.frame)return;
    const f=m.frame,i=f.index;avg[i]=f;LK[i]=linkOf(f.map);if(i%10===0&&i>=20)arches.set(i/10-2,LK[i]);if(!one)put(f);
    if(lockN===null&&i&&LK[i]<CUT){lockN=f.N-.02*(CUT-LK[i])/Math.max(1e-6,LK[i-1]-LK[i]);placeLock();}
    if(!one&&i%15===0)c.state(`Computing… ${Math.round(100*i/(NF-1))}%`);});
   sim.postMessage({id,H:H(),lam:L(),mode:"all",frames:NF,seed:1});if(one)follow();}
  function follow(){sim1?.stop();solo=[];paint();const id=job,mine=[];state();
   sim1=c.worker(url,(m,w)=>{if(w!==sim1||id!==job)return;if(m.done){w.stop();state();const p=new Float32Array(61);for(let i=0;i<61;i++){const u=i*2.5,a=Math.min(NF-2,Math.floor(u));p[i]=mine[a]+(mine[a+1]-mine[a])*(u-a);}lights.add(p,solo[NF-1].pFalse,true);sent++;
      tell(L()===0?"With no environment, a single universe stays undecided.":"One random history. The bridges still show the average. Press again for another.");return;}if(!m.frame)return;solo[m.frame.index]=m.frame;mine[m.frame.index]=m.frame.mean;if(one)put(m.frame);});
   sim1.postMessage({id,H:H(),lam:L(),mode:"one",frames:NF,seed:seed()});}
  function clearTally(){counter?.stop();counter=null;many.disabled=false;lights.clear();score3=[0,0,0];sent=0;signs();}
  function room4(k){if(!lights.room(k)||sent+k>150)clearTally();}
  function send(k){room4(k);many.disabled=true;counter?.stop();counter=c.worker(url,(m,w)=>{if(w!==counter)return;if(m.done){many.disabled=false;w.stop();return;}if(m.outcome===undefined)return;lights.add(m.path,m.outcome);sent++;});
   counter.postMessage({tally:k,frames:61,H:H(),lam:L(),seed:seed()});}
  function land1(s){score3[s]++;if(ends[s])ends[s].hit=1;signs();talk();}
  function judge(){const f=avg[NF-1].pFalse,g=GOALS[goal];if(g?.ok(f,lockN)){goal++;for(const e of ends)e.hit=1;signs();tell(`Goal ${goal} done: ${pct(f)} in the false vacuum. ${g.won}`,12000);if(L()>0)send(25);greeted=true;}
   else{talk();if(!greeted&&!calm&&L()>0)send(12);greeted=true;}}

  // ---- the curtain, the numbers and the matrix picture follow the visitor
  const showGate=z=>{const N=nOf(z),u=(N+2)/3*(NF-1),i=Math.min(Math.floor(u),NF-2),t=u-i,F=frames(),a=F[i],b=F[i+1]||a;gate.position.z=zOf(N);land.material.uniforms.gate.value=zOf(N);gate.visible=!!a;rn(N.toFixed(2));
   if(!a){rt("–");rf("–");rp("–");rl("–");last="";return;}const key=i+":"+t.toFixed(3)+!!F[i+1]+!!avg[i+1];if(key===last)return;last=key;const mix=(p,q)=>p+(q-p)*t;
   for(let k=0;k<NX;k++){const x=gp[k*6],y0=ground(x,N)+.03,y=y0+3*(1-Math.exp(-4*mix(a.rho[k],b.rho[k])));gp[k*6+4]=y;gp[k*6+1]=y0;tp[k*3]=bp[k*3]=x;tp[k*3+1]=y;bp[k*3+1]=y0;}gGeo.attributes.position.needsUpdate=tGeo.attributes.position.needsUpdate=bGeo.attributes.position.needsUpdate=true;
   const m=t<.5?a.map:b.map;let top=1e-9;for(const v of m)if(v>top)top=v;for(let r=0;r<64;r++)for(let q=0;q<64;q++){const v=Math.pow(m[r*64+q]/top,.6),o=((63-r)*64+q)*4,off=(r<32)!==(q<32);mi.data[o]=(off?210:90)*v;mi.data[o+1]=255*v;mi.data[o+2]=(off?255:130)*v+6;mi.data[o+3]=255;}mx.putImageData(mi,0,0);
   const f=mix(a.pFalse,b.pFalse);rf((100*f).toFixed(1)+"%");rt((100-100*f).toFixed(1)+"%");rp(mix(a.purity,b.purity).toFixed(2));if(avg[i+1]){const l=mix(LK[i],LK[i+1]);rl(one?"–":pct(l));snd.link(l);}else rl("–");};
  signs();start();talk();c.test={get frames(){return avg},get lock(){return lockN},get goal(){return goal},ends,lights};
  return(dt,t,me)=>{const cam=debug.cam,front=zOf(nOf(me.z-GATE));
   // past the lockdown the ridge is barred: you stay on the side you chose
   if(lockZ!==null&&me.z<lockZ&&me.z>fence.end){if(!side)side=me.x>0?1:-1;if(me.x*side<.8){me.x=.8*side;cam.position.x=me.x;}}else side=0;
   const g=floorAt(me.x,me.z);eye+=(g-eye)*(1-Math.exp(-12*dt));cam.position.y+=eye;
   if(lockZ!==null){if(passed===null)passed=front<=lockZ+.01;if(!passed&&front<=lockZ+.01){passed=true;snd.thud();if(!calm)shake=1;tell("Lockdown: the link is under 10%, our mark for this room. Tunnelling between the valleys is now strongly suppressed.");}else if(passed&&front>lockZ+1)passed=false;}
   if(shake>.01){shake*=Math.exp(-4*dt);cam.rotation.z+=Math.sin(t*22)*.012*shake;cam.position.y+=Math.sin(t*27)*.03*shake;}
   fence.tick(dt,lockZ,front<=-LEN+.01?-99:front);arches.tick(t);lights.tick(dt);const e=avg[NF-1];for(const k of ends){k.hit=(k.hit||0)*Math.exp(-2*dt);const p=e?(k===ends[1]?e.pFalse:1-e.pFalse):0;k.glow.material.opacity=.08+.5*p+.3*k.hit;}
   showGate(me.z-GATE);};}};
