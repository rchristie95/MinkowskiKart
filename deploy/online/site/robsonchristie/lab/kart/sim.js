// Minkowski Kart, light browser version. Copyright (C) 2026 Robson Christie.
// SPDX-License-Identifier: GPL-3.0-or-later. See LICENSE.txt and COPYING.
// The race. No drawing in here, so it also runs in node (test/drive.mjs).
//
// The rules of speed are those of the full game (src/relativity/relativity_math.cpp, src/karts/max_speed.cpp, kart.cpp and
// data/kart_characteristics.xml). It moves its karts with a speed of light C ("simulated") and shows the race on the driver's
// clock: slower by "scale", so all shown times are multiplied and all shown speeds divided by it. With C = 20 scale is 4 and
// the dashboard shows light at 5 m/s. Here everything is computed in the shown units at once, which is the same race.
// w and speed are negative while a kart drives backwards; beta too. gamma does not care.
// One second on the player's kart clock is one real second. With gamma = 1/sqrt(1 - v^2/c^2) the track's clock, and with it
// all the rivals, runs gamma times faster. w = gamma v is the speed measured with the kart's own clock.
import{MOBIUS,mod}from"./track.js";
import*as P from"./powers.js";
export const DRIVERS=[{id:"minkowski",name:"Minkowski"},{id:"einstein",name:"Einstein"},{id:"newton",name:"Newton"},{id:"curie",name:"Curie"}];
export const PRESETS=[{id:"extreme",name:"Extreme",C:20},{id:"standard",name:"Standard",C:35},{id:"gentle",name:"Gentle",C:100}],C0=20;
// The boosts of zippers and drifts fade out in 2.5 s, not 1 s as in the full game: there the end of a boost felt like braking.
export const ENGINE=25,REVERSE=.65,MAXBETA=.99,ZIPPER={add:15,time:3.5,fade:2.5,force:250,gain:4.5},NITROS={add:5,time:1,big:3,fade:2.4,force:300,mult:1.2},
 SKID=[{add:4.5,time:3,fade:2.5,force:250,gain:4.5},{add:6.5,time:4,fade:2.5,force:350,gain:6.5}],BUBBLE_ADD=7.5;
const WAVE_R=75,G=21,clamp=(x,a,b)=>x<a?a:x>b?b:x,HN=12;
export const gammaOf=(w,c)=>Math.sqrt(1+w*w/(c*c));
/** Shown seconds for each simulated second (getTimeScale). */
export function timeScale(C){const design=ENGINE*1.2,s=Math.min(design,MAXBETA*C),g=1/Math.sqrt(1-s*s/(C*C));return 1/clamp(design/(s*g),.25,1);}
/** The speed of light on the dashboard. */
export const shownC=C=>C/timeScale(C);
/** getBetaLimit: the part of c that can be reached. The engine alone gets to 0.84, only boost and nitro together to 0.99. */
export function betaLimit(boost=0,nitro=0,max=MAXBETA){const e=Math.atanh(max*.84/.99),m=Math.atanh(max);return Math.tanh(e+(m-e)*.5*(clamp(boost,0,1)+clamp(nitro,0,1)));}
/** Top speed in shown m/s: the ordinary limit (add in simulated m/s) or the part of the kart's own c (shown), whichever is lower. */
export const topSpeed=(c,scale,boost=0,nitro=0,add=0)=>Math.min((ENGINE+add)/scale,c*betaLimit(boost,nitro));
/** getEngineForceFactor: the engine makes up for part of the slower clock. */
export const forceFactor=(scale,gamma)=>Math.max(1,.75*scale/gamma);
/** Acceleration in simulated m/s^2 of track time at the simulated speed v: gears, friction, 350 kg, force on two pairs of wheels. */
export function engineAccel(v,factor=1,add=0,mult=1){const q=v/ENGINE,gear=q<=.2?2.5:q<=.45?2.1:q<=.7?1.7:q<=1?1.4:q<=1.25?1.2:0;return 2/350*((gear?950*gear+add:950+2*add)*mult*factor-5*v**1.5);}
// Rivals have the same engine and the same limits, times a part "top" (as the full game slows its computer drivers), and get a
// boost, as from a drift, about every "puff" seconds. They aim for "pads" of ten zipper pads. A track
// can change this for each speed of light (rivals in nurburgring.js), so that the speed of light does not set the difficulty.
export const LEVELS={easy:{name:"Easy",top:[.89,.915,.94],arms:.3,puff:26,big:0,pads:2},normal:{name:"Normal",top:[.955,.98,1],arms:.5,puff:10,big:.2,pads:6},hard:{name:"Hard",top:[.985,1,1],arms:.8,puff:5.5,big:.5,pads:9}};
export const DRIFT1=1,DRIFT2=2.4;          // seconds of drifting for a short and for a long boost
const NONE={},rng=s=>()=>{s=s+0x6D2B79F5|0;let t=Math.imul(s^s>>>15,1|s);t=t+Math.imul(t^t>>>7,61|t)^t;return((t^t>>>14)>>>0)/4294967296;};

/** How fast full lock turns a kart, in radians per second of its own time. */
export const turnRate=w=>1.32/(1+Math.max(0,w-26)/65)*clamp(w/3,-1,1);
// own-clock speed at which a bend of this curvature takes 80 % of full lock (a kart does 0.6 of the turning by itself)
const BRAKING=[0,12,25,40,60],bendSpeed=q=>{const a=1.056/Math.max(.4*q,1e-6);return a<26?a:(-39+Math.sqrt(39*39+260*a))/2;};
const up=()=>({level:0,left:-9,add:0,fade:1,force:0});
export class Race{
 constructor({C=C0,track=MOBIUS,level="normal",driver=0,seed=7,player=true,laps=track.LAPS,scale=timeScale(C),karts=4}={}){
  Object.assign(this,{track,M:track.mPerU,C,c:C/scale,scale,level,laps,t:0,count:player?3.2:0,phase:player?"count":"race",waves:[],things:[],worms:[],blasts:[],bands:[],superT:0,HN,events:[],results:[],hasPlayer:player});this.rand=rng(seed);
  this.boxes=track.BOXES.map(b=>({...b,back:0}));this.nitro=track.NITRO.map(b=>({...b,back:0}));
  const order=[driver,...DRIVERS.keys()].filter((d,i,a)=>a.indexOf(d)===i).slice(0,karts),grid=player?[3,0,1,2]:[0,1,2,3],HIST=this.HIST=track.LAP*track.mPerU>2500?4096:2048,top=LEVELS[level].top;
  this.karts=order.map((d,i)=>{const g=grid[i],row=g>>1,at=track.GRID?.[g],U=at?at.U:track.START-(6.15+row*5.33+(g&1)*1.64)/this.M,v=at?at.v:(g&1)?-2.6:2.6;
   return{i,d,name:DRIVERS[d].name,ai:!player||i>0,U,v,h:0,vh:0,psi:0,w:0,steer:0,top:!player?top[i%3]:i?top[i-1]:1,cl:this.c,lim:0,zip:up(),skid:up(),nit:up(),fire:0,grip:1,climb:0,
    drift:0,charge:0,slip:0,carry:0,cf:1,cfT:1,cfLeft:0,cfFrom:1,cfRamp:1,item:"",roll:0,tau:0,time:0,dist:0,short:0,gamma:1,speed:0,air:false,scrape:0,
    lap:0,lapT:[],lapTau:[],lastT:0,lastTau:0,done:false,place:i+1,topBeta:0,lane:v,think:0,useIn:0,puff:3+LEVELS[level].puff*this.rand(),pad:-1,
    safe:0,stun:0,guard:0,heat:0,kick:0,blind:0,cat:0,lift:0,spin:0,seg:0,wait:0,bubble:false,hist:new Float64Array(HIST*HN),hn:0,ht:-1};});
  for(const k of this.karts)this.remember(k,true);this.rank();}
 get me(){return this.karts[0];}
 /** What a track changes about the rivals at this level and this speed of light: {puff, top, nitro}, see nurburgring.js. */
 get rivals(){return this.track.rivals?.[this.C]?.[this.level]||NONE;}
 say(type,k,x){if(this.events.length<64)this.events.push({type,k:k?.i,x});}
 cOf(k){return this.c*k.cf;}
 /** The top speed of the engine, for how long things on the road last. */
 get fast(){return topSpeed(this.c,this.scale);}
 /** Changes the speed of light (simulated m/s). Speeds stay as they are in simulated units, as far as the new limits allow. */
 setLight(C){const old=this.scale,q=[];for(const k of this.karts)q.push(k.w/gammaOf(k.w,k.cl)*old);const r=this.waves.map(w=>w.c*(this.t-w.t0));
  if(C!==this.C&&this.phase!=="count")this.mixed=true;   // speeds and times of this race no longer belong to one setting
  this.C=C;this.scale=timeScale(C);this.c=shownC(C);this.karts.forEach((k,i)=>this.setV(k,q[i]/this.scale));this.waves.forEach((w,i)=>{w.c=this.c;w.t0=this.t-r[i]/w.c;});}
 /** Sets the speed v on the track (negative: backwards), always below the kart's own c. */
 setV(k,v){const c=k.cl=this.cOf(k);v=clamp(v,-c*MAXBETA,c*MAXBETA);k.w=v/Math.sqrt(1-v*v/(c*c));k.gamma=gammaOf(k.w,c);k.speed=v;k.beta=v/c;}
 /** dt is seconds of the player's clock (of the track's clock when nobody plays). */
 step(dt,input={}){
  if(!(dt>0))return;let left=Math.min(dt,.25);while(left>1e-9){const h=Math.min(left,1/120);this.tick(h,input);left-=h;}}
 tick(h,input){
  if(this.phase==="count"){const a=Math.ceil(this.count);this.count-=h;const b=Math.ceil(this.count);if(b!==a&&b>0&&b<4)this.say("beep",null,b);this.t+=h;for(const k of this.karts)this.remember(k);if(this.count<=0){this.phase="race";this.t0=this.t;this.say("go");}return;}
  const me=this.me,lead=this.hasPlayer?me:null;
  // how much track time passes in this step
  const dt=lead?h*gammaOf(me.w,this.cOf(me)):h;this.t+=dt;
  for(const k of this.karts){if(k.auto){k.auto(k,dt);this.remember(k);continue;}const dtau=k===lead?h:dt/gammaOf(k.w,this.cOf(k));this.move(k,dtau,k.idle?NONE:k.ai||k.done?this.think(k,dtau):input,dt);}
  this.touch(h);this.wavesStep();P.step(this,dt);
  for(const b of this.boxes)if(b.back>0)b.back-=dt;for(const b of this.nitro)if(b.back>0)b.back-=dt;
  this.rank();}
 move(k,d,inp,dt){
  const T=this.track,sc=this.scale,E=T.edge?T.edge(k.U,k.v):T.EDGE;if(k.safe>0)k.safe-=d;inp=P.suffer(this,k,d,inp);
  // the kart's own speed of light: bubbles and waves change it, smoothly within a second as in the full game
  if(k.cfLeft>0){k.cfLeft-=d;if(k.cfLeft<=0){this.setC(k,1);if(k.bubble){k.bubble=false;this.say("bubbleEnd",k);}}}
  if(k.cfRamp<1){k.cfRamp=Math.min(1,k.cfRamp+d);const s=k.cfRamp*k.cfRamp*(3-2*k.cfRamp);k.cf=k.cfFrom*(1-s)+k.cfT*s;}
  const steer=clamp(inp.steer||0,-1,1);k.steer+=(steer-k.steer)*(1-Math.exp(-d*11));
  // drifting: hold it in a bend, release for a boost
  const wantDrift=!!inp.drift&&!k.air&&k.speed>10/sc;
  if(wantDrift&&!k.drift&&Math.abs(steer)>.25){k.drift=Math.sign(steer);k.charge=0;this.say("drift",k);}
  if(k.drift){if(wantDrift){const before=k.charge;k.charge+=d;for(const m of[DRIFT1,DRIFT2])if(before<m&&k.charge>=m)this.say("charge",k,m);}
   else{if(k.charge>=DRIFT1&&!k.air&&!inp.brake&&k.w>0){const full=k.charge>=DRIFT2;this.boost(k,"skid",SKID[full?1:0]);this.say("boost",k,full?2:1);}k.drift=0;k.charge=0;}}
  k.slip+=((k.drift*.42+k.steer*.05)-k.slip)*(1-Math.exp(-d*8));
  // engine: the boosts count on the kart's clock, then fade out
  let add=k.bubble?BUBBLE_ADD:0,force=0;for(const b of[k.zip,k.skid,k.nit]){if(b.left<=-b.fade){b.level=0;continue;}b.left-=d;b.level=b.left>0?Math.min(1,b.level+d*4):Math.min(b.level,Math.max(0,1+b.left/b.fade));add+=b.add*b.level;if(b.left>0)force+=b.force;}
  k.fire=k.nit.level>.35?2:Math.max(k.zip.level,k.skid.level)>.35?1:0;
  const cl=this.cOf(k),gr=T.grip(k.U,k.v),rub=!T.open&&Math.abs(k.v)>E-.02,to=Math.min(gr.top,rub?.8:1);k.grip+=(to-k.grip)*(1-Math.exp(-d*(rub?6:to<k.grip?2:3)));   // rubbing along a rail is slow, and so is grass
  const push=Math.max(k.zip.level,k.skid.level);let most=topSpeed(cl,sc,push,k.nit.level,add);
  // faster light (a warp bubble) is no brake: the speed on the kart's own clock carries over and only then eases down, never below what the engine gives outside
  if(cl>this.c){const v=topSpeed(this.c,sc);k.carry=Math.max(k.carry*Math.exp(-d*.5),v/Math.sqrt(1-v*v/(this.c*this.c)));const top=topSpeed(this.c*10,sc,push,k.nit.level,add),w=Math.max(k.carry,top*gammaOf(top/Math.sqrt(1-(top/this.c/10)**2),this.c*10));
   most=Math.max(k.bubble?Math.min(most,w/gammaOf(w,cl)):most,k.carry/gammaOf(k.carry,cl));}   // no short jump up either while the light speeds up
  else k.carry=k.w;
  const lim=k.lim=most*k.grip*(k.drift?.985:1)*(k.ai||k.done?Math.min(1,k.top*(k.pace||1)*(this.rivals.top??1)):1);
  // when its light gets slower a kart keeps v, as in the full game; when it gets faster it keeps w, so that this does not feel like braking
  let s=clamp(k.w/gammaOf(k.w,Math.max(k.cl,cl)),-cl*MAXBETA,cl*MAXBETA),ga=1/Math.sqrt(1-s*s/(cl*cl));
  const a=Math.abs(s)*ga;
  // brake first, then backwards, up to 0.65 of the engine's top speed (max-speed-reverse-ratio); boosts do not help there
  if(inp.brake&&s<=0){const m=REVERSE*topSpeed(cl,sc,0,0,k.bubble?BUBBLE_ADD:0)*k.grip;s=s<-m?Math.min(-m,this.slow(s,ga,cl,(3/sc+.9*a)*d)):Math.max(-m,s-engineAccel(-s*sc,forceFactor(sc,ga))/(sc*sc)*ga*d);}
  else if(inp.brake||inp.gas&&s<0)s=this.slow(s,ga,cl,(20/sc+.9*a)*d);
  else if(inp.gas)s=Math.max(0,s+engineAccel(s*sc,forceFactor(sc,ga),force,k.nit.left>0?NITROS.mult:1)/(sc*sc)*ga*d);
  else s=this.slow(s,ga,cl,(3/sc+.25*a)*d);   // a boost needs the accelerator too, as in the full game: without it the kart only rolls
  this.setV(k,Math.min(s,lim));
  // steering. A straight line leaves the lane by "bend"; the kart does part of that work itself.
  const{e,bend}=T.metric(k.U,k.v),cs=Math.cos(k.psi),grip=k.air?.45:1,turn=turnRate(k.w),own=T.curvature?.4:k.ai?0:.4,moves=Math.min(1,Math.abs(k.w)/3);   // turn is negative when driving backwards: the nose swings the other way
  const eff=k.drift?clamp(k.drift*.3+k.steer*.5,-1.3,1.3):k.steer;
  k.psi+=eff*turn*grip*d+bend*k.w*cs/e*own*d;
  k.psi-=k.psi*(1-Math.exp(-d*(Math.abs(steer)>.1?.5:2.1*clamp(k.w/22,.4,1))*grip*moves));k.psi=clamp(k.psi,-.95,.95);
  const go=k.w*d,U0=k.U,v0=k.v;k.U+=go*cs/e;k.v+=go*Math.sin(k.psi);
  if(go<0&&!k.air&&T.ground(k.U,k.v)>k.h+.5){k.U=U0;k.v=v0;k.w=0;if(!(k.scrape>0))this.say("rail",k,.3);k.scrape=.4;}   // backwards against the high end of a ramp
  // rails
  if(k.scrape>0)k.scrape-=d;
  if(T.open&&Math.abs(k.v)>E){const s=Math.sign(k.v);k.v=s*E;if(k.psi*s*k.w>0)k.psi*=Math.exp(-d*6);}   // no rail: the kart slides along the end of the ground
  else if(Math.abs(k.v)>E){const s=Math.sign(k.v);k.v=s*E;if(k.psi*s*k.w>0){const hit=Math.sin(Math.abs(k.psi));k.w*=1-.38*hit;k.psi*=-.32;if(k.scrape<=0&&hit>.12)this.say("rail",k,hit);k.scrape=.25;}
   k.w-=k.w*.55*d;}   // rubbing along the rail costs speed all the time
  // height above the strip; gravity points to the surface on both sides
  const g0=T.ground(k.U,k.v),was=k.h,Gs=G/sc;   // gravity: weaker on the slower clock, but less so than in the full game, so that jumps stay short
  if(k.air){k.vh-=Gs*d;k.h+=k.vh*d;if(k.h<=g0){k.h=g0;k.vh=0;k.air=false;this.say("land",k);}}
  else if(g0<was-.25){k.air=true;k.vh=Math.min(6,k.climb*k.w);k.h+=k.vh*d;this.say("jump",k);}
  else{k.h=g0;if(go>1e-6)k.climb=clamp((g0-was)/go,0,.3);}
  k.gamma=gammaOf(k.w,cl);k.speed=k.w/k.gamma;k.beta=k.speed/cl;
  if(!k.done){k.tau+=d;k.time+=dt;k.dist+=go;k.short+=k.speed*d;if(!k.bubble)k.topBeta=Math.max(k.topBeta,Math.abs(k.beta));}
  this.pick(k);this.laps_(k,d,dt);this.remember(k);}
 laps_(k,d,dt){const S=this.track.START,L=this.track.LAP,n=Math.floor((k.U-S)/L);if(k.done||n<=0||n<=k.lap)return;
  // the moment the line was crossed inside this step
  const over=(k.U-S-n*L)*this.M/Math.max(k.w,1e-6),f=clamp(over/d,0,1),T=k.time-f*dt,tau=k.tau-f*d;
  k.lap=n;k.lapT.push(T-k.lastT);k.lapTau.push(tau-k.lastTau);k.lastT=T;k.lastTau=tau;
  if(n>=this.laps&&this.hasPlayer){k.done=true;k.endT=T;k.endTau=tau;k.item="";this.results.push(k);this.results.sort((a,b)=>a.endT-b.endT);if(k===this.me)this.phase="done";this.say("finish",k);}
  else this.say("lap",k,n);}
 /** Starts a boost: what is "zip" (pad or rocket), "skid" (after a drift) or "nit" (nitro). */
 boost(k,what,b,time=b.time){const q=k[what];if(q.left>0&&q.add>b.add)return;q.add=b.add;q.fade=b.fade;q.force=b.force;q.left=Math.max(q.left,time);if(b.gain){const s=k.speed+b.gain/this.scale,m=topSpeed(this.cOf(k),this.scale,1,k.nit.level,b.add)*k.grip*(k.ai?Math.min(1,k.top*(k.pace||1)*(this.rivals.top??1)):1);if(s>k.speed)this.setV(k,Math.max(k.speed,Math.min(s,m)));q.level=1;}}
 /** Takes dw from the speed on the kart's own clock, forwards or backwards. */
 slow(s,g,c,dw){const w=Math.max(0,Math.abs(s)*g-dw);return Math.sign(s)*w/gammaOf(w,c);}
 setC(k,f){k.cfFrom=k.cf;k.cfT=f;k.cfRamp=0;}
 pick(k){const{LAP,PADS}=this.track,U=mod(k.U,LAP),near=(b,l,w)=>{let x=U-b.U;if(x>LAP/2)x-=LAP;if(x<-LAP/2)x+=LAP;return Math.abs(x)*this.M<l&&Math.abs(k.v-b.v)<w;};
  if(!k.air&&k.w>=0&&!this.noPads){let on=-1;for(let i=0;i<PADS.length;i++)if(near(PADS[i],PADS[i].len/2+.4,PADS[i].wide/2+.4)){on=i;break;}
   if(on>=0&&on!==k.pad){this.boost(k,"zip",ZIPPER);this.say("pad",k);}k.pad=on;}
  if(k.done)return;
  for(const b of this.boxes)if(b.back<=0&&k.h<2&&near(b,1.6,1.5)){b.back=4;if(this.superT>this.t&&this.rand()<.5){P.cat(this,k);continue;}if(!k.item){k.item=k.ai&&this.rand()>LEVELS[this.level].arms?"rocket":P.choose(k.place,this.karts.length,this.rand);k.useIn=1.5+3*this.rand();k.wait=0;}this.say("box",k,k.item);}
  if(k.w>=0)for(const b of this.nitro)if(b.back<=0&&k.h<2&&near(b,1.6,1.4)){b.back=4;this.boost(k,"nit",NITROS,b.big?NITROS.big:NITROS.time);this.say("nitro",k,b.big);}}
 /** Uses the power-up of a kart. back: throw it backwards. */
 use(k=this.me,back=false){if(!k.item||k.done||k.stun>0||this.phase!=="race")return false;const it=k.item;k.item="";
  if(it==="rocket")this.boost(k,"zip",ZIPPER);
  if(it==="bubble"){k.bubble=true;k.heat=k.cat=k.blind=0;this.setC(k,10);k.cfLeft=4.5;}
  if(it==="wave"){for(const w of this.waves)w.hit|=1<<k.i;k.safe=Math.max(k.safe,3);const f=this.track.frame(k.U,k.v,k.h+.5);this.waves.push({p:f.p.slice(),t0:this.t,c:this.c,by:k.i,hit:1<<k.i});}
  if(it!=="rocket"&&it!=="bubble"&&it!=="wave"&&!P.use(this,k,it,back)){k.item=it;return false;}
  this.say("use",k,it);return true;}
 // The wave spreads with the speed of light. Whoever it reaches gets slower light for 2.4 seconds of kart time:
 // half of c at its source, normal c at 75 m (time_dilation_wave of the full game).
 // Not in the full game: after a hit a kart is safe for 6 seconds, and a wave of your own stops those on their way to you.
 wavesStep(){for(const w of this.waves){const r=w.c*(this.t-w.t0);for(const k of this.karts){if(w.hit>>k.i&1||k.done)continue;const p=this.track.frame(k.U,k.v,k.h).p,d=Math.hypot(p[0]-w.p[0],p[1]-w.p[1],p[2]-w.p[2]);
   if(d<=r&&d<WAVE_R){w.hit|=1<<k.i;if(k.bubble){this.say("absorb",k);continue;}if(k.safe>0)continue;k.safe=2.4+6;this.setC(k,.5+.5*d/WAVE_R);k.cfLeft=2.4;this.say("slow",k,w.by);}}}
  this.waves=this.waves.filter(w=>w.c*(this.t-w.t0)<WAVE_R*2.6);}
 // karts that touch slide apart smoothly: the noses turn away from each other within about a quarter of a second, and nobody is moved further than MOVE in one step
 touch(d=1/120){const MOVE=12*d,turn=1-Math.exp(-d*4),K=this.karts,T=this.track,{LAP}=T,M=this.M,put=(k,v)=>{const E=T.edge?T.edge(k.U,v):T.EDGE;k.v=clamp(v,-E,E);};for(let i=0;i<K.length;i++)for(let j=i+1;j<K.length;j++){const a=K[i],b=K[j];let x=mod(a.U-b.U,LAP);if(x>LAP/2)x-=LAP;x*=M;const y=a.v-b.v;if(Math.abs(x)>1.9||Math.abs(y)>1.35||Math.abs(a.h-b.h)>1)continue;
   const px=1.9-Math.abs(x),py=1.35-Math.abs(y),s=y>=0?1:-1,near=q=>Math.min(q/2,MOVE);
   if(py<px){put(a,a.v+s*near(py));put(b,b.v-s*near(py));const w=Math.max(0,.5-s*(a.psi-b.psi))*turn/2;a.psi+=s*w;b.psi-=s*w;}
   else{const q=x>=0?1:-1,f=q>0?a:b,r=q>0?b:a;f.U+=near(px)/M;r.U-=near(px)/M;if(r.speed>f.speed){const m=(r.speed-f.speed)*.5,v=Math.min(f.speed+m*.8,f.lim);this.setV(r,r.speed-m);if(v>f.speed)this.setV(f,v);}put(r,r.v+(r.v>=f.v?.02:-.02));}
   if(!(this.bump>this.t)){this.bump=this.t+.5*this.me.gamma;this.say("bump",a.ai?b:a);}}}
 /** Computer driver. d is time on its own clock. */
 think(k,d){const T=this.track,{LAP,PADS,HALF}=T;
  const o=k.in||={steer:0,gas:true,brake:false,drift:false};let hold=0;
  // on a road with real bends: steer with the bend, and slow down for one that is too tight for this speed
  if(T.curvature){const{e,bend}=T.metric(k.U,k.v);hold=-.4*bend*k.w*Math.cos(k.psi)/e/Math.max(.2,turnRate(k.w));o.brake=false;
   for(const a of BRAKING)if(k.w>26&&k.w>bendSpeed(Math.abs(T.curvature(k.U+a/this.M)))+a*.7){o.brake=true;break;}}
  if(k.done){o.steer=clamp((0-k.v)*.1-k.psi*2+hold,-1,1);k.pace=.62;return o;}
  k.think-=d;const U=mod(k.U,LAP),ahead=b=>mod(b.U-U,LAP)*this.M;
  if(k.think<=0){k.think=.35+.5*this.rand();k.wander??=0;if(this.rand()<.12)k.wander=(this.rand()-.5)*9;k.lane=T.line?clamp(T.line(k.U+Math.max(8,k.w*.9)/this.M)+k.wander*.25,2-HALF,HALF-2):k.wander;
   let best=52;if(!k.item)for(const b of this.boxes){const a=ahead(b);if(b.back<=.5&&a>5&&a<best){best=a;k.lane=b.v;}}
   for(const b of this.nitro){const a=ahead(b);if(b.back<=.5&&a>5&&a<best){best=a;k.lane=b.v;}}
   const pads=LEVELS[this.level].pads;for(let i=0;i<PADS.length;i++){const b=PADS[i],a=ahead(b);if(a>3&&a<best){best=a;k.lane=(i*7+k.i*3+k.lap*4)%10<pads?b.v+(k.i-1.5)*.5:b.v+(b.v>0?-3.6:3.6);}}
   for(const w of this.worms){const a=ahead(w.a);if(this.t<w.t1&&a>3&&a<60)k.lane=w.a.v;}
   for(const q of this.karts){if(q===k)continue;const a=ahead({U:q.U});if(a<(q.speed<k.speed*.6?17:9)&&Math.abs(q.v-k.v)<1.9&&q.speed<k.speed*1.04)k.lane=q.v+(q.v>0?-2.7:2.7);}
   k.lane=clamp(k.lane,2-HALF,HALF-2);
   // keep the race close, gently
   if(this.hasPlayer){const gap=(this.me.U-k.U)*this.M;k.pace=1+clamp(gap/800,-.08,.05);}}
  if(k.item){k.useIn-=d;if(k.useIn<=0){k.wait+=d;const go=P.ready(this,k,k.wait);if(go)this.use(k,go.back);if(k.item)k.useIn=.4;}}
  // now and then a short boost, as if from a drift
  k.puff-=d;if(k.puff<=0){const L=LEVELS[this.level],q=this.rivals;k.puff=L.puff*(q.puff??1)*(.6+.8*this.rand());if(!k.air){this.boost(k,"skid",SKID[this.rand()<L.big?1:0]);if(q.nitro&&this.rand()<q.nitro)this.boost(k,"nit",NITROS);}}
  const want=clamp((k.lane-k.v)*.085,-.34,.34);o.steer=clamp((want-k.psi)*3.2+hold,-1,1);o.gas=!(k.blind>0&&k.speed>.5*k.lim);   // blinded: carefully
  if(this.stay!==undefined){const gap=(k.U-this.me.U)*this.M-this.stay;o.gas&&=gap<8;o.brake=false;k.pace=clamp(1-gap/40,.3,1.08);}   // keeps its distance from the player (demos)
  return o;}
 rank(){const o=this.karts.slice().sort((a,b)=>a.done&&b.done?a.endT-b.endT:a.done?-1:b.done?1:b.U-a.U);o.forEach((k,i)=>k.place=i+1);this.order=o;}
 // ---- what is seen: karts are seen where they were when their light left them -------------------------------
 remember(k,fill){if(!fill&&this.t-k.ht<clamp(.5/this.c,1/36,.1))return;k.ht=this.t;const i=(k.hn++%this.HIST)*HN;const H=k.hist;H[i]=this.t;H[i+1]=k.U;H[i+2]=k.v;H[i+3]=k.h+k.lift;H[i+4]=k.psi+k.slip+k.spin;H[i+5]=k.steer-k.drift*.5;H[i+6]=k.fire;H[i+7]=k.done&&k.place<=3?1:0;H[i+8]=k.cf<.97?1:0;H[i+9]=k.air?k.vh:0;H[i+10]=(k.bubble?1:0)|(k.heat>0?2:0)|(k.cat>0?4:0)|(k.blind>0?8:0)|(k.stun>0&&k.torn?16:0);H[i+11]=k.seg;}
 /** All places at which light now reaching eye left kart (or thrown thing) k. Normally one. A kart that was faster than this light for a
  * while is seen several times: its images appear and vanish in pairs. Fills list, returns how many. reach: how far back in metres of light. */
 images(k,eye,c,list,reach=150){const HIST=k.len||this.HIST,n=Math.min(k.hn,HIST),H=k.hist,frame=this.track.frame,f=this._f||=frame(0,0),G=(U,v,h,t)=>{frame(U,v,h,f);return Math.hypot(f.p[0]-eye[0],f.p[1]-eye[1],f.p[2]-eye[2])-c*(this.t-t);};let A,fa,seg,m=0;
  if(k.dead){A=null;}else{A=[this.t,k.U,k.v,k.h+k.lift,k.psi+k.slip+k.spin];fa=G(A[1],A[2],A[3],A[0]);seg=k.seg;}
  for(let j=0;j<n&&m<5;j++){const i=((k.hn-1-j)%HIST+HIST)%HIST*HN,fb=G(H[i+1],H[i+2],H[i+3],H[i]);
   if(A&&seg===H[i+11]&&(fa>=0)!==(fb>=0)){const s=fb===fa?1:clamp(fa/(fa-fb),0,1),o=list[m++]||=(list[m-1]={}),mix=q=>A[q]+(H[i+q]-A[q])*s,dt=A[0]-H[i];o.t=mix(0);o.U=mix(1);o.v=mix(2);o.h=mix(3);o.psi=mix(4);this.look(o,H,i);o.speed=dt>1e-6?(A[1]-H[i+1])*this.M/dt:0;}
   if(c*(this.t-H[i])>reach)break;A=[H[i],H[i+1],H[i+2],H[i+3],H[i+4]];fa=fb;seg=H[i+11];}
  return m;}
 look(o,H,i){o.steer=H[i+5];o.boost=H[i+6];o.cheer=H[i+7];o.slowed=H[i+8];o.vh=H[i+9];o.flags=H[i+10];}
 /** Finds the time at which light now reaching eye (at speed c) left kart k, from its recorded path. */
 seen(k,eye,c,o){const HIST=this.HIST,n=Math.min(k.hn,HIST),at=j=>((k.hn-1-j)%HIST+HIST)%HIST*HN,H=k.hist,frame=this.track.frame,f=this._f||=frame(0,0);
  const late=j=>{const i=at(j);frame(H[i+1],H[i+2],H[i+3],f);return Math.hypot(f.p[0]-eye[0],f.p[1]-eye[1],f.p[2]-eye[2])-c*(this.t-H[i]);};
  // newest state first
  frame(k.U,k.v,k.h,f);let fa=Math.hypot(f.p[0]-eye[0],f.p[1]-eye[1],f.p[2]-eye[2]),A=[this.t,k.U,k.v,k.h+k.lift,k.psi+k.slip+k.spin],seg=k.seg,lo=0,hi=n-1;
  let fb=late(0),jb=0;if(fb>0){if(late(hi)>0){   // its light from the start is still on the way: it stood there before
    const i=at(hi);late(hi);o.t=this.t-Math.hypot(f.p[0]-eye[0],f.p[1]-eye[1],f.p[2]-eye[2])/c;o.U=H[i+1];o.v=H[i+2];o.h=H[i+3];o.psi=H[i+4];o.steer=o.boost=o.cheer=o.slowed=o.vh=o.speed=o.flags=0;return o;}else{while(hi-lo>1){const m=lo+hi>>1;late(m)>0?lo=m:hi=m;}jb=hi;const i=at(lo);seg=H[i+11];A=[H[i],H[i+1],H[i+2],H[i+3],H[i+4]];fa=late(lo);}fb=late(jb);}
  const i=at(jb),s=fb>=fa||seg!==H[i+11]?1:clamp(fa/(fa-fb),0,1),mix=q=>A[q]+(H[i+q]-A[q])*s;
  o.t=mix(0);o.U=mix(1);o.v=mix(2);o.h=mix(3);o.psi=mix(4);this.look(o,H,i);const dt=A[0]-H[i];o.speed=dt>1e-6&&seg===H[i+11]?(A[1]-H[i+1])*this.M/dt:k.speed;return o;}
}
export{WAVE_R};
