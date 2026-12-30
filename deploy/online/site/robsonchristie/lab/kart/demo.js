// Minkowski Kart, light browser version. Copyright (C) 2026 Robson Christie.
// SPDX-License-Identifier: GPL-3.0-or-later. See LICENSE.txt and COPYING.
// The demos of the power-ups, after src/modes/tutorial_world.cpp of the full game: first a short scene to watch, then a free round
// in which the player gets the same power-up again and again. No drawing in here.
import{Race}from"./sim.js";
const NONE={},AT=90,cl=x=>Math.max(-1,Math.min(1,x));
/** gap: metres to the other kart (0: there is none). fire, go: seconds until the power-up is used and until the player drives off
 * (go -1: it stands still). end: seconds after that. before and after: what is said. side: watched from beside the road. */
export const DEMOS={
 bubble:{side:.62,before:"Here comes a kart, slower than light. Its warp bubble will outrun that light: you see it twice!",twice:"Now you see it twice. One image drives on, the other goes backwards: light that left later gets to you first. (Slow motion)",after:"The backward image met the old one and both vanished. Now there is one kart again."},
 rock:{gap:18,go:-1,end:14,before:"Asteroid: a big rock that you throw at the kart ahead of you.",after:"You see the impact late: its light has to come back to you."},
 hole:{gap:18,go:-1,end:14,before:"Primordial black hole: it rolls towards the next kart and pulls it apart.",after:"Its gravity bends the light that passes it, so the road behind it looks distorted."},
 rocket:{gap:0,go:0,end:9,before:"The rocket takes you closer to the speed of light.",after:"The closer you are to the speed of light, the more the view bends forward."},
 photon:{gap:7,go:0,end:11,before:"Both karts drive as fast as they can, so you can't catch the one ahead.",after:"Photon! It pulls you forward and dazzles the other driver, so you can overtake."},
 super:{gap:0,fire:5,go:8.5,end:12,before:"Superposition: for a while, nobody knows what is in the boxes.",after:"Each one is a gift and an angry cat, until you drive into it and find out."},
 anti:{gap:-9,fire:5,go:5,end:9,back:true,before:"The anti-karticle is your antiparticle. It mirrors how you drive.",after:"Look back: as you speed up, it drives the other way, into the kart behind you."},
 worm:{gap:0,fire:5,go:9,end:13,before:"Wormhole: a shortcut through spacetime, to a place further along the road.",after:"Drive in here, and come out there. Other karts can use it too!"},
 wave:{side:.62,before:"Time dilation: the other kart, on the left, sends a wave that will slow down your light.",sent:"The wave comes to you at the speed of light. (Fast forward)",slowed:"The wave has slowed your light. Now the kart outruns it, and you will see it twice! (Fast forward)",twice:"There it is, twice, and you still see it waiting on the left. (Slow motion)",after:"With slower light around you, everything near you looks faster and more bent."},
 heat:{gap:14,go:-1,end:12,before:"Maxwell-Boltzmann: it heats up the kart in first place.",after:"It is pushed around at random, like a speck of dust in warm air."}};
export class Demo{
 constructor(id,track,driver=0,turn=false,seed=Date.now()&0xffff){const D=this.D=DEMOS[id];Object.assign(this,{id,turn,t:0,text:turn?"":D.before,over:false,back:!turn&&!!D.back,pace:1,fired:false,count:1,gone:0});
  const fly=this.fly=!turn&&D.side!==undefined,gap=turn?(id==="anti"?-9:18):D.gap,r=this.race=new Race({track,C:fly?15:20,scale:fly?7.5:undefined,karts:fly||gap?2:1,driver,seed,laps:turn?1e6:99,level:"normal"}),me=r.me,q=this.other=r.karts[1],M=r.M;
  Object.assign(r,{phase:"race",count:0,exact:!turn,noPads:!turn});for(const b of r.nitro)b.back=turn?0:1e12;if(!(turn&&id==="super"))for(const b of r.boxes)b.back=1e12;
  const put=(k,x,v,b=0)=>{k.U=k.pU=(AT+x)/M;k.v=k.lane=v;k.psi=0;k.h=track.ground(k.U,v);r.setV(k,b*r.c);};put(me,0,fly?6.6:id==="photon"&&!turn?1.6:0,!turn&&id==="photon"?.84:0);if(q)put(q,fly?-60:gap,!turn&&id==="photon"?-1.6:0);
  if(turn){r.stay=gap;}
  else if(q){q.idle=true;if(id==="photon"){const v=.84*r.c;q.auto=(k,dt)=>{k.gust=(k.gust??v)+((k.blind>0?.45*r.c:v)-(k.gust??v))*Math.min(1,dt*.8);r.setV(k,k.gust);k.U+=k.speed*dt/M;};}
   if(id==="bubble"){this.x=-60;q.auto=(k,dt)=>{const B=r.cOf(me);if(!k.bubble&&this.x>=-16){k.bubble=true;r.say("use",me,"bubble");this.fired=true;}if(this.x>30)k.bubble=false;const v=this.x>60?0:k.bubble?1.8:.6;k.w=k.speed=v*B;k.beta=v;this.x+=v*B*dt;k.U=(AT+this.x)/M;k.steer=k.psi=0;};}
   if(id==="wave"){put(q,-18,0);this.x=-18;q.auto=(k,dt)=>{const c=r.c;if(this.slowed)k.go=Math.min(.97,(k.go||0)+6*dt/r.scale);if(this.x>60)k.go=0;k.w=k.speed=(k.go||0)*c;this.x+=k.speed*dt;k.U=(AT+this.x)/M;};}}
  if(id==="super"&&!turn){r.boxes.forEach((b,i)=>{if(i<3){b.U=(AT+16)/M;b.v=(i-1)*2.5;b.back=0;}});r.superM=1e5;}
  // everything has been here for long, so its light is on the way already
  r.t=0;for(const k of r.karts){k.hn=0;k.seg=0;r.remember(k,true);if(!q||k!==q||!q.auto||id==="wave"){r.t=.01;}}r.t=200;
  if(id==="photon"&&!turn)for(const k of r.karts){k.hn=0;const U=k.U;for(let i=0;i<120;i++){r.t=188+i*.1;k.U=U-(200-r.t)*.84*r.c/M;r.remember(k,true);}k.U=U;r.t=200;}
  if(fly&&id==="bubble"){q.hn=0;me.hn=0;r.t=100;r.remember(me,true);r.remember(q,true);for(let i=0;i<3000&&this.x<-17.5;i++)r.step(1/60,NONE);r.events.length=0;}
  for(const k of r.karts)k.tau=k.time=0;r.t0=r.t;if(fly)r.side=D.side;}
 use(back){return this.race.use(this.race.me,back);}
 step(dt,input){const{race:r,D,other:q}=this,me=r.me,id=this.id;
  if(this.turn){this.t+=dt;
   if(!me.item&&!(me.stun>0)){this.wait=(this.wait??1)-dt;if(this.wait<=0){me.item=id;this.wait=3;}}
   const x=(q.U-me.U)*r.M;if(Math.abs(x)>60||x*Math.sign(r.stay)<-18){q.U=me.U+r.stay/r.M;q.v=q.lane=me.v>0?-2:2;q.h=r.track.ground(q.U,q.v);q.air=false;q.psi=0;q.seg++;r.setV(q,Math.min(Math.abs(me.speed),r.fast));}
   r.step(dt,input);this.text=this.t<14?null:"";return;}
  dt*=this.pace;this.t+=dt;const t=this.t;
  if(this.fly){r.step(dt,NONE);
   if(id==="wave"){if(!this.fired&&t>5){this.fired=true;q.item="wave";r.use(q);this.text=D.sent;}if(!this.slowed&&r.events.some(e=>e.type==="slow"&&e.k===0)){this.slowed=true;me.cfLeft=1e9;this.text=D.slowed;}}
   const f=r.track.frame(me.U,me.v,me.h+.75),n=this.count=r.images(q,f.p.slice(),r.cOf(me),this.L||=[]);
   if(n>1&&!this.two){this.two=t;this.text=D.twice;}this.pace+=((n>1?.35:id==="wave"&&this.fired&&!this.two?1.8:1)-this.pace)*.2;if(this.two&&n===1&&!this.one){this.one=t;this.text=D.after;}
   if(this.one&&t>this.one+6)this.over=true;return;}
  const fire=D.fire??6;if(!this.fired&&t>=fire){this.fired=true;me.item=id;r.use(me);if(id==="super")r.superT=1e12;this.text=D.after;}
  const drive=D.go>=0&&t>=D.go,c=r.track.metric(me.U,me.v),line=id==="photon"?1.6:0;r.step(dt,drive?{gas:true,steer:cl(((line-me.v)*.1-me.psi)*3)}:NONE);
  if(id==="super")for(const e of r.events)if(e.k===0&&(e.type==="box"||e.type==="cat")){this.text=e.type==="cat"?"This time it was the angry cat. It stops you almost at once.":"This time it was a gift: a new power-up.";me.item="";this.till=t+4;}
  if(this.till?t>this.till:t>fire+D.end||id==="photon"&&(me.U-q.U)*r.M>7)this.over=true;}
}
