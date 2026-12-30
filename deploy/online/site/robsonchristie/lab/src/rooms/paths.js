import {THREE,GREEN,AMBER,PALE,basic,css,calm,clamp,debug,FONT} from "../engine.js";
import {link,tag} from "./list.js";
// The floor of this room is the paper's potential V(x) = 0.01x^4 - 0.35x^2, stretched along the hall. Time runs down the hall.
const NS=76,TF=15,LEN=30,Z1=1.5,SX=1.25,XM=Math.sqrt(17.5),VB=3.0625,HY=.6,XT=6.1,SPLIT=2.2,MAX=900,SEG=NS-1,NV=SEG*2;
const V=x=>.01*x**4-.35*x*x+VB,land=x=>HY*V(x),TOP=land(0),ZE=Z1-LEN,zk=k=>Z1-LEN*k/SEG;
const wx=(o,k)=>clamp(o[2*k],-6.6,6.6);
const lerpX=(o,k)=>{const i=Math.min(SEG-1,Math.floor(k)),f=k-i;return wx(o,i)*(1-f)+wx(o,i+1)*f;};
// Height of the ground under a visitor: launch deck, landscape, ramp down at the far end.
const ground=(x,z)=>{if(z<=Z1&&z>=ZE){const q=x/SX;return Math.abs(q)<XT?land(q):0;}if(Math.abs(x)>1.4)return 0;return z>Z1?TOP*clamp((7-z)/2.2,0,1):TOP*clamp((z-ZE+3)/3,0,1);};
const joins=o=>o[0]<-SPLIT&&o[2*SEG]>SPLIT;
export default {name:"Hunting rare quantum paths",label:"Live simulation: single quantum trajectories",hint:"Every spark is one quantum run. Can any get over the ridge? Press Launch 200.",exit:{x:6.6},start:{z:4.7,pitch:-.17},
 info:`<h2 id="ih" tabindex="-1" autofocus>How do you study something that almost never happens?</h2>${tag("Live simulation")}
 <p>Chemical reactions are often rare. A molecule can jiggle for an age before it suddenly changes shape. Simulating it and waiting is hopeless. The paper adapts a trick from chemistry, path sampling, to single quantum trajectories.</p>
 <h3>What you see</h3><p>You are standing on the landscape the particle lives in: two valleys with a ridge between them, drawn from the paper's formula. Each spark is one quantum particle. Left and right is its average position, and time runs away from you down the hall. All of them start in the left valley. Green trails never settle across the ridge. Gold ones reach the right valley, and a gold flag marks where each one went over the top.</p>
 <p>The height of a spark is only the height of the hill at its average position. It is not the particle's energy: its motion and the spread of its cloud are not shown. A quantum particle can also leak partly through a ridge, so "over the top" here means just that its average position passed the middle and reached the far valley.</p>
 <p>The glow on the valley floors reaches as high as the typical heat energy. The pale line on the left slope marks the highest point any launched spark has reached so far. Path sampling does not move it.</p>
 <h3>What to try</h3><ul><li><b>Launch 200</b> at the coldest setting. You will probably see no crossing at all. The paper's rate here is about 9 in 100,000 per unit of time. We ran this room's own simulation 19,220 times at this setting and 26 launches crossed, about 1 in 740. With so few crossings that is rough: anything from 1 in 500 to 1 in 1,100 would fit.</li><li><b>Turn up the temperature</b> and launch again. Crossings appear.</li><li><b>Go cold and press Path sampling.</b> It starts from one path that does cross, picks a random moment on it, gives a small kick, and runs time forwards and backwards from there. New paths that still join the valleys are kept.</li><li><b>Ride one</b> to follow the newest gold path over the ridge. Walk to step off. If you stay on to the end, you are put back where you were standing.</li></ul>
 <h3>The equations</h3><p class="eq">V(x) = 0.01x⁴ − 0.35x²</p><p class="eq">dψ = (−iH<sub>γ</sub> − ½L†L + ⟨L†⟩L − ½|⟨L⟩|²)ψ dt + (L − ⟨L⟩)ψ dξ</p>
 <p>The valleys, the friction (γ = 0.25) and the path length of 15 time units are the paper's. This room keeps a new path if it joins the valleys and its kicked state passes a thermal test. The paper's full rule has one more factor for the odds of the reversed steps, so use the paper and its code, not this room, for actual rates.</p>
 <p>The scoreboard is not a rate either. Each kept path is a small change to the one before, so ten kept paths are not ten separate strokes of luck. The bursts of gold sparks are decoration.</p>
 <h3>Read more</h3><p>${link("https://doi.org/10.1063/5.0246727","Paper in J. Chem. Phys.")}<br>${link("https://arxiv.org/abs/2411.00490","Paper on arXiv")}<br>${link("https://github.com/rchristie95/SSEPathSampling","Research code")}</p>`,
 build(c){c.hall({z0:-36});
  c.board(-1,.5,"One spark, one run","Each spark is a single quantum particle. Time runs down the hall.","They all start in this left valley.",{size:54,y:4.5});
  c.board(1,-6,"Almost none cross","In the cold, a crossing is so rare that hundreds of launches can miss it.","Press Launch 200 and see.",{size:54,y:4.5});
  c.board(-1,-14,"Hunt, don't wait","Path sampling starts from one path that crosses, nudges it, and keeps the new ones that still cross.","",{size:54,y:4.5});
  c.board(1,-22,"The paper","Transition Path and Interface Sampling of Stochastic Schrödinger Dynamics. J. Chem. Phys., 2025.","Click for the method, paper and code.",{size:60,y:4.5});
  c.spot(1.1,-1.6,"What is a spark, exactly?","<p>It follows the average position of one quantum particle that is constantly being nudged by warm surroundings. It is drawn on the hill at that position.</p><p>The real state is a small cloud around the spark, and it has a momentum too. Only the centre of the cloud is drawn.</p>",TOP+1.1);
  c.spot(1.1,-8.5,"What is the ridge?","<p>It is the wall between the two valleys, with its true shape from the paper's formula. A spark that goes over the top and settles on the far side has made a transition.</p><p>Many that reach the top roll straight back. Those are near misses.</p>",TOP+1.1);
  c.spot(-1.1,-15.5,"What does path sampling do?","<p>1. Take a path that crosses. The very first is found by starting at the top of the ridge and running time both ways.<br>2. Pick a random moment on it (the pale ball).<br>3. Give the particle a small random kick there.<br>4. Run time forwards and backwards from that moment.<br>5. If the new path still joins the two valleys, and the kick was not too costly for this temperature, it replaces the old one.</p><p>Repeat, and you collect many crossings without waiting for one.</p>",TOP+1.1);
  // ---- the landscape
  const nx=80,W=2*XT*SX,tg=new THREE.PlaneGeometry(W,LEN,nx,1);tg.rotateX(-Math.PI/2);{const p=tg.attributes.position;for(let i=0;i<p.count;i++)p.setY(i,land(p.getX(i)/SX));}
  const tm=new THREE.ShaderMaterial({side:THREE.DoubleSide,uniforms:{kT:{value:.1}},vertexShader:"varying vec3 p;varying float d;void main(){p=position;vec4 q=modelViewMatrix*vec4(position,1.);d=-q.z;gl_Position=projectionMatrix*q;}",
   fragmentShader:`uniform float kT;varying vec3 p;varying float d;float ln(float v,float w){float f=abs(fract(v-.5)-.5)/fwidth(v);return 1.-min(f/w,1.);}
void main(){float h=p.y/${TOP.toFixed(4)};vec3 k=p.x<0.?vec3(.22,1.,.53):vec3(1.,.72,.25);float far=1.-smoothstep(4.,34.,d)*.7;float g=max(ln(h*5.,1.2)*.5,ln((p.z+15.)/2.,1.2)*.35);float w=1.-smoothstep(kT*.55,kT*1.15,h);
gl_FragColor=vec4(vec3(0.,.018,.008)+k*(g*far*.55+.03*(1.-min(h,1.))+w*.2),1.);}`});c.add(tg,tm,0,0,Z1-LEN/2);
  const sh=new THREE.Shape();sh.moveTo(-XT*SX,0);const rim=[];for(let i=0;i<=nx;i++){const x=XT*(2*i/nx-1);sh.lineTo(x*SX,land(x));rim.push(new THREE.Vector3(x*SX,land(x)+.02,0));}sh.lineTo(XT*SX,0);
  const face=new THREE.ShapeGeometry(sh),dark=basic(0x03130a,{side:THREE.DoubleSide}),edge=new THREE.TubeGeometry(new THREE.CatmullRomCurve3(rim),120,.025,5);for(const z of[Z1,ZE]){c.add(face,dark,0,0,z);c.add(edge,basic(PALE),0,0,z+.02);}
  c.add(new THREE.BoxGeometry(.03,.02,LEN),basic(PALE),0,TOP+.01,Z1-LEN/2);
  // launch deck and the ramps on and off the ridge
  const slab=(z0,y0,z1,y1)=>{const L=Math.hypot(z1-z0,y1-y0),g=new THREE.Group();const a=new THREE.Mesh(new THREE.BoxGeometry(2.8,.08,L),basic(0x05200f));g.add(a);for(const s of[-1.4,1.4]){const b=new THREE.Mesh(new THREE.BoxGeometry(.05,.1,L),basic(GREEN));b.position.x=s;g.add(b);}g.rotation.x=Math.atan2(y1-y0,z0-z1);c.add(g,null,0,(y0+y1)/2-.05,(z0+z1)/2);};
  slab(7,0,4.8,TOP);slab(4.8,TOP,Z1,TOP);slab(ZE,TOP,ZE-3,0);
  for(const[s,t,k]of[[-1,"Left valley",css.g],[1,"Right valley",css.a]])c.text(3.4,.6,[[t,44,k]],s*XM*SX,.35,Z1+.6,0,{clear:true,center:true});
  for(let t=5;t<=15;t+=5)c.text(2,.5,[["t = "+t,40,css.w]],-1.5,TOP+.3,Z1-LEN*t/TF+.1,.2,{clear:true});
  const board=c.screen(9,2.14,0,5.75,-21,0,114);
  const mark=c.add(new THREE.BoxGeometry(.06,.04,LEN),basic(PALE),-XM*SX,-5,Z1-LEN/2);
  // ---- trails: every run lives in one buffer and the graphics card draws each one growing
  const P=new Float32Array(MAX*NV*3),A=new Float32Array(MAX*NV*4),B=new Float32Array(MAX*NV*2),geo=new THREE.BufferGeometry(),at=[[P,3,"position"],[A,4,"a"],[B,2,"b"]].map(([d,n,k])=>{const q=new THREE.BufferAttribute(d,n);q.setUsage(THREE.DynamicDrawUsage);geo.setAttribute(k,q);return q;});geo.setDrawRange(0,0);
  const lm=new THREE.ShaderMaterial({transparent:true,depthWrite:false,blending:THREE.AdditiveBlending,uniforms:{T:{value:0}},
   // a = steps from where the run began, birth time, steps per second, last step. b = kind, shade.
   vertexShader:"attribute vec4 a;attribute vec2 b;uniform float T;varying float g,e,s,d;varying float k;void main(){float n=(T-a.y)*a.z;g=n-a.x;e=n-a.w;k=b.x;s=b.y;vec4 q=modelViewMatrix*vec4(position,1.);d=-q.z;gl_Position=projectionMatrix*q;}",
   fragmentShader:`varying float g,e,s,d;varying float k;void main(){if(g<0.)discard;vec3 run=(k>.5&&k<1.5)||k>2.5?vec3(.9,1.,.95):vec3(.22,1.,.53),rest=k<.5?vec3(.1,.8,.36)*.3:k<1.5?vec3(.62,.42,1.)*.55:vec3(1.,.72,.2)*.7;
float q=smoothstep(0.,25.,e);vec3 c=mix(run*.5,rest,q)*s+run*exp(-g*.28)*(1.-q);gl_FragColor=vec4(c*(1.-smoothstep(10.,60.,d)*.6),1.);}`});
  const web=new THREE.LineSegments(geo,lm);web.frustumCulled=false;c.scene.add(web);
  // glowing heads, and sparks for a crossing
  const NH=320,HP=new Float32Array(NH*3),HC=new Float32Array(NH*4),hg=new THREE.BufferGeometry();hg.setAttribute("position",new THREE.BufferAttribute(HP,3));hg.setAttribute("c",new THREE.BufferAttribute(HC,4));hg.setDrawRange(0,0);
  const dot="float r=length(gl_PointCoord-.5)*2.;if(r>1.)discard;float q=pow(1.-r,2.)+.8*smoothstep(.4,.2,r);",px={value:900};
  const heads=new THREE.Points(hg,new THREE.ShaderMaterial({transparent:true,depthWrite:false,blending:THREE.AdditiveBlending,uniforms:{px},vertexShader:"attribute vec4 c;uniform float px;varying vec3 k;void main(){k=c.rgb;vec4 q=modelViewMatrix*vec4(position,1.);gl_Position=projectionMatrix*q;gl_PointSize=clamp(c.w*px/-q.z,2.,90.);}",fragmentShader:`varying vec3 k;void main(){${dot}gl_FragColor=vec4(k*q,1.);}`}));heads.frustumCulled=false;c.scene.add(heads);
  const NB=70,NP=8*NB,SP=new Float32Array(NP*3),SV=new Float32Array(NP*4).fill(-99),sg=new THREE.BufferGeometry();sg.setAttribute("position",new THREE.BufferAttribute(SP,3));sg.setAttribute("v",new THREE.BufferAttribute(SV,4));let sb0=0;
  const sm=new THREE.ShaderMaterial({transparent:true,depthWrite:false,blending:THREE.AdditiveBlending,uniforms:{px,T:lm.uniforms.T},vertexShader:"attribute vec4 v;uniform float px,T;varying float f;void main(){float t=T-v.w;f=1.-t/1.9;vec3 p=position+v.xyz*(1.-exp(-1.8*t))*.9;p.y-=.9*t*t;vec4 q=modelViewMatrix*vec4(p,1.);gl_Position=f<0.||f>1.?vec4(2.,2.,2.,1.):projectionMatrix*q;gl_PointSize=clamp(.13*px/-q.z,1.5,30.);}",fragmentShader:`varying float f;void main(){${dot}gl_FragColor=vec4(vec3(1.,.75,.28)*q*f,1.);}`});
  const sparks=new THREE.Points(sg,sm);sparks.frustumCulled=false;c.scene.add(sparks);
  // a gold flag for every place a path went over the top
  const NF=80,pole=new THREE.InstancedMesh(new THREE.CylinderGeometry(.018,.018,1,5).translate(0,.5,0),basic(AMBER),NF),knob=new THREE.InstancedMesh(new THREE.OctahedronGeometry(.1),basic(AMBER),NF);let nf=0;for(const m of[pole,knob]){m.count=0;m.frustumCulled=false;c.scene.add(m);}
  const M4=new THREE.Matrix4();function flag(o){let k=0;while(k<SEG&&o[2*k]<=SPLIT)k++;while(k>1&&o[2*k-2]>=0)k--;const i=nf++%NF,z=zk(k-.5);pole.setMatrixAt(i,M4.makeTranslation(0,TOP,z));knob.setMatrixAt(i,M4.makeTranslation(0,TOP+1.05,z));for(const m of[pole,knob]){m.count=Math.min(nf,NF);m.instanceMatrix.needsUpdate=true;}return z;}
  function burst(z){if(calm)return;for(let i=0;i<NB;i++){const j=sb0*NB+i,a=6.283*Math.random(),u=Math.random(),r=1.2+2.2*Math.random();SP.set([0,TOP+.3,z],3*j);SV.set([Math.cos(a)*u*r,.8+r*Math.random()*1.3,Math.sin(a)*u*r,T],4*j);}sb0=(sb0+1)%8;sg.attributes.position.needsUpdate=sg.attributes.v.needsUpdate=true;}
  const tubes=new THREE.Group();c.scene.add(tubes);const shot=c.add(new THREE.SphereGeometry(.17,16,12),basic(PALE),0,-5,0),rider=c.add(new THREE.SphereGeometry(.13,16,12),basic(0xffe9b0),0,-5,0);
  // ---- state
  let T=0,slot=0,used=0,launched=0,hits=0,tries=0,kept=0,top=0,job=0,wk=null,busy=false,over=false,end="",queue=[],fly=[],finds=[],gold=null,ride=null,back=null,cmd=null,next=0,dirty=true,painted=-9,camY=TOP,seen=0,ac=null,loud=false,lastPing=-9;
  function trail(o,kind,k0,rate){const s=slot,v=s*NV,sh=.55+.45*Math.random(),last=Math.max(k0,SEG-k0);slot=(slot+1)%MAX;used=Math.max(used,s+1);
   for(let k=0;k<SEG;k++)for(let q=0;q<2;q++){const j=k+q,i=v+2*k+q,x=wx(o,j);P[3*i]=x*SX;P[3*i+1]=land(x)+.07;P[3*i+2]=zk(j);A[4*i]=Math.abs(j-k0);A[4*i+1]=T;A[4*i+2]=rate;A[4*i+3]=last;B[2*i]=kind;B[2*i+1]=sh;}
   for(const b of at){b.addUpdateRange(v*b.itemSize,NV*b.itemSize);b.needsUpdate=true;}geo.setDrawRange(0,used*NV);}
  function tube(o){const m=new THREE.Mesh(new THREE.TubeGeometry(new THREE.CatmullRomCurve3(Array.from({length:NS},(_,k)=>new THREE.Vector3(wx(o,k)*SX,land(wx(o,k))+.1,zk(k)))),220,.045,6),basic(AMBER,{transparent:true}));tubes.add(m);finds.push(m);while(finds.length>14)drop(finds.shift());finds.forEach((m,i)=>m.material.opacity=.2+.8*((i+1)/finds.length)**2);return m;}
  const drop=m=>{tubes.remove(m);m.geometry.dispose();m.material.dispose();};
  function ping(f,g=.05,d=.35,w=0){if(!loud||!ac)return;const o=ac.createOscillator(),v=ac.createGain(),t=ac.currentTime+w;o.type="triangle";o.frequency.value=f;v.gain.setValueAtTime(0,t);v.gain.linearRampToValueAtTime(g,t+.01);v.gain.exponentialRampToValueAtTime(.0001,t+d);o.connect(v);v.connect(ac.destination);o.start(t);o.stop(t+d+.05);}
  const chime=()=>[523,659,784,1047].forEach((f,i)=>ping(f,.06,.9,i*.09));
  const off=(b,v)=>{b.disabled=v;b.style.opacity=v?.45:"";};
  function crossed(o){gold=o;off(rb,false);burst(flag(o));chime();dirty=true;}
  const stats=()=>{r1(""+launched);r2(""+hits);r5(Math.round(100*top)+"%");r3(""+tries);r4(""+kept);dirty=true;};
  function clear(){slot=used=launched=hits=tries=kept=top=nf=0;pole.count=knob.count=0;geo.setDrawRange(0,0);finds.forEach(drop);finds=[];fly=[];queue=[];gold=null;ride=null;shot.position.y=rider.position.y=-5;off(rb,true);stats();}
  function stop(){wk?.stop();wk=null;busy=over=false;job++;off(lb,false);off(pb,false);}
  const TB=c.slider("tb","Temperature","cold: crossings are rare","hot",{min:10,max:60,value:10,show:v=>(v/100).toFixed(2)+" of the wall",on:()=>{stop();clear();c.say(TB()>10?"Warmer. Launch again and watch the ridge.":"The paper's cold setting: heat energy is a tenth of the wall height.");}});
  const lb=c.button("Launch 200",()=>go({cmd:"launch",n:200})),pb=c.button("Path sampling",()=>go({cmd:"shoot",n:30})),rb=c.button(calm?"Replay one":"Ride one",startRide);
  c.button("Sound",b=>{loud=!loud;b.setAttribute("aria-pressed",loud);const C=window.AudioContext||window.webkitAudioContext;if(loud&&C){ac||=new C();ac.resume();ping(523,.05);}},{pressed:false});
  c.button("Clear",()=>{stop();clear();c.say("");});
  const r1=c.read("n","launched"),r2=c.read("x","crossed","f"),r5=c.read("t","highest climb"),r3=c.read("s","path sampling: tried","v"),r4=c.read("k","kept","f");
  // The short opening show can be cut short by a button; anything else has to finish first.
  function go(m){if(busy&&!cmd.intro)return;queue=[];next=0;busy=true;over=false;cmd=m;seen=0;off(lb,!m.intro);off(pb,!m.intro);const id=++job;c.say(m.cmd==="launch"?"Launching…":"Looking for a first path that crosses…");
   wk||=c.worker(new URL("../sim/paths-worker.js",import.meta.url),r=>{if(r.id!==job)return;if(r.path)queue.push(r);if(r.done){over=true;end=r.fail?"No crossing path found this time. Press again.":"";}});
   wk.postMessage({...m,id,TB:TB()/100,seed:Math.floor(Math.random()*1e9)});}
  // Release one finished calculation from the queue onto the landscape.
  function release(r){if(cmd.cmd==="launch"){const rate=SEG/4.2;launched++;let hk=-1;if(r.hit)for(hk=0;hk<SEG&&r.path[2*hk]<=SPLIT;)hk++;trail(r.path,r.hit?2:0,0,rate);fly.push({o:r.path,t:T,rate,k0:0,last:SEG,hk,n:0,hit:r.hit});}
   else{const slow=r.first||seen<3,d=r.first?2:slow?1.8:.5,k0=r.k,last=Math.max(k0,SEG-k0),rate=last/d,ok=r.first||r.ok;tries+=r.first?r.tries:1;if(!r.first)seen++;shot.position.set(wx(r.path,k0)*SX,land(wx(r.path,k0))+.17,zk(k0));trail(r.path,ok?3:1,k0,rate);fly.push({o:r.path,t:T,rate,k0,last,hk:-1,n:0,ok,first:r.first,slow,shot:true});next=T+d+(slow?.7:.08);
    if(r.first)c.say("A first path, started at the top and run both ways.");else if(slow)c.say("A kick at the pale ball. Now time runs forwards and backwards from there.");else if(seen===4)c.say("Faster now. Gold is kept, violet is dropped.");}
   stats();}
  function landed(f){if(!f.shot)return;if(f.ok){kept++;tube(f.o);crossed(f.o);}else ping(220,.035,.2);stats();if(f.slow)c.say(f.first?"It joins both valleys. Now nudge it.":f.ok?"Still joins both valleys. Kept.":joins(f.o)?"It crossed, but failed the heat test. Dropped.":"It no longer joins the valleys. Dropped.");}
  function finish(){busy=over=false;off(lb,false);off(pb,false);shot.position.y=-5;c.say(end||(cmd.cmd==="launch"?hits?`${hits} of ${launched} launches crossed. Follow the gold.`:`None of ${launched} crossed. The best got ${Math.round(100*top)}% of the way up. Try more heat, or path sampling.`:`${kept} crossing path${kept===1?"":"s"} collected in ${tries} tries. Violet trails were not kept. ${calm?"Replay":"Ride"} one, or press again to collect more.`));}
  // ---- riding a crossing: the view follows a smoothed copy of the path, the ball follows the real one
  function startRide(){if(!gold)return;const walk=document.getElementById("play");if(walk?.getAttribute("aria-pressed")==="true")walk.click();
   const home=ride?.home||back?.home||{...me};back=null;const o=gold,s=new Float32Array(NS);for(let k=0;k<NS;k++){let a=0,w=0;for(let j=Math.max(0,k-9);j<=Math.min(SEG,k+9);j++){const g=Math.exp(-((j-k)**2)/18);a+=g*clamp(wx(o,j),-6,6);w+=g;}s[k]=a/w;}
   let a=0;for(let k=0;k<NS;k++)if(o[2*k]<-SPLIT)a=k;else if(o[2*k]>SPLIT)break;let b=a;while(b<SEG&&o[2*b]<SPLIT)b++;ride={o,s,home,k:0,x:me.x,z:me.z,yaw:0,dt:(b-a)*TF/SEG};if(!calm){ride.x=me.x=s[0]*SX;ride.z=me.z=zk(0)-.01;me.yaw=0;me.pitch=-.16;camY=land(s[0]);}c.say(calm?"The bright ball follows the newest crossing.":"Following one simulated run. Walk at any time to step off.");}
  const me=debug.me,smooth=(s,k)=>{const i=Math.min(SEG-1,Math.floor(k)),f=k-i;return s[i]*(1-f)+s[i+1]*f;};
  function rideOn(dt){const r=ride;if(!calm&&Math.abs(me.x-r.x)+Math.abs(me.z-r.z)>1e-4){ride=null;rider.position.y=-5;c.say("You stepped off. Walk on from here.");return;}
   r.k+=dt*SEG/14;const b=Math.min(SEG,r.k+(calm?0:11)),x=lerpX(r.o,b);rider.position.set(x*SX,land(x)+.2,zk(b));
   if(!calm){const k=Math.min(SEG,r.k),y=clamp(Math.atan2(smooth(r.s,k)*SX-smooth(r.s,b)*SX,Math.max(1.2,zk(k)-zk(b))),-.7,.7),d=(y-r.yaw)*Math.min(1,dt*2.5);r.yaw+=d;me.yaw+=d;const p=debug.cam.position;r.x=smooth(r.s,k)*SX;r.z=clamp(zk(k),ZE+.01,Z1-.01);p.x+=r.x-me.x;p.z+=r.z-me.z;me.x=r.x;me.z=r.z;}
   if(r.k>=SEG){ride=null;if(!calm){rider.position.y=-5;back={home:r.home,t:T+2.5,at:{...me}};}c.say(`Getting from the left side of the ridge to the right took ${r.dt.toFixed(1)} of its ${TF} time units.`);}}
  // after a full ride, pause, then put the visitor back where they pressed the button, unless they have moved or looked around
  function backHome(){const a=back.at;if(me.x!==a.x||me.z!==a.z||me.yaw!==a.yaw||me.pitch!==a.pitch){back=null;return;}if(T<back.t)return;Object.assign(me,back.home);back=null;const p=debug.cam.position;p.x+=me.x-a.x;p.z+=me.z-a.z;debug.cam.rotation.set(me.pitch,me.yaw,0);camY=ground(me.x,me.z);}
  function paintBoard(){board.paint((g,w,h)=>{const row=(y,name,a,b,col)=>{g.textAlign="left";g.font=`700 46px ${FONT}`;g.fillStyle=css.w;g.fillText(name,34,y);g.textAlign="right";g.fillStyle=col;g.fillText(`${a} of ${b}`,w-34,y);g.fillStyle="rgba(138,199,157,.2)";g.fillRect(34,y+16,w-68,14);g.fillStyle=col;if(b)g.fillRect(34,y+16,(w-68)*a/b,14);};g.textBaseline="alphabetic";row(66,"Waiting for luck",hits,launched,css.g);row(158,"Path sampling",kept,tries,css.a);g.textAlign="center";g.font=`38px ${FONT}`;g.fillStyle=css.d;g.fillText("crossed or kept (a tally, not a rate)",w/2,226);});}
  stats();off(rb,true);c.later(()=>{if(!launched&&!busy)go({cmd:"launch",n:60,intro:true});},500);
  c.quit=()=>{ac?.close();ac=null;pole.dispose();knob.dispose();};c.test={get s(){return{launched,hits,tries,kept,busy,top,queue:queue.length,fly:fly.length,ride:ride?.k}},get gold(){return gold}};
  return(dt)=>{T+=dt;lm.uniforms.T.value=T;px.value=debug.gl.domElement.height*.9;
   const hall=TB()/100;tm.uniforms.kT.value+=(hall-tm.uniforms.kT.value)*Math.min(1,dt*4);
   if(queue.length&&T>=next){if(cmd.cmd==="launch"){release(queue.shift());next=T+.014;}else release(queue.shift());}
   let n=0;const head=(o,k,r,g,b,s)=>{if(n>=NH||k<0||k>SEG)return;const x=lerpX(o,k);HP[3*n]=x*SX;HP[3*n+1]=land(x)+.12;HP[3*n+2]=zk(k);HC[4*n]=r;HC[4*n+1]=g;HC[4*n+2]=b;HC[4*n+3]=s;n++;};
   for(let i=fly.length-1;i>=0;i--){const f=fly[i],d=Math.min(f.last,(T-f.t)*f.rate);
    if(f.shot){head(f.o,f.k0+d,.9,1,.95,.42);head(f.o,f.k0-d,.79,.65,1,.42);}
    else{while(f.n<=d){const x=f.o[2*f.n];{const q=x>=0?1:x<-XM?0:V(x)/VB;if(q>top){top=q;if(T-lastPing>.12){lastPing=T;ping(260+520*q);}stats();}}
      if(f.n===f.hk){hits++;f.tube=tube(f.o);crossed(f.o);stats();if(launched&&hits===1)c.say(`A crossing, the first with ${launched} launched.`);}f.n++;}
     if(f.tube)f.tube.geometry.setDrawRange(0,Math.floor(d/SEG*220)*36);f.tube?head(f.o,d,1,.78,.3,.6):head(f.o,d,.35,1,.6,.26);}
    if(d>=f.last){fly.splice(i,1);if(f.tube)f.tube.geometry.setDrawRange(0,Infinity);landed(f);}}
   hg.setDrawRange(0,n);hg.attributes.position.needsUpdate=hg.attributes.c.needsUpdate=true;
   if(over&&!queue.length&&!fly.length)finish();
   const rx=-Math.sqrt(Math.max(0,17.5-Math.sqrt(top*VB/.01)))*SX;if(top>0){mark.position.x=mark.position.y<-1?rx:mark.position.x+(rx-mark.position.x)*Math.min(1,dt*5);mark.position.y=land(mark.position.x/SX)+.05;}else mark.position.y=-5;
   if(ride)rideOn(dt);else if(back)backHome();const g=ground(me.x,me.z);camY+=(g-camY)*Math.min(1,dt*7);debug.cam.position.y+=camY;
   if(dirty&&T-painted>.25){dirty=false;painted=T;paintBoard();}};}};
