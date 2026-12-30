// Minkowski Kart, light browser version. Copyright (C) 2026 Robson Christie.
// SPDX-License-Identifier: GPL-3.0-or-later. See LICENSE.txt and COPYING.
// The sounds and the music of the full game, see LICENSE.txt. Create Sound from a click.
const at=n=>new URL(`./assets/sound/${n}.mp3`,import.meta.url).href;
const NAMES="pre_start_race start_race engine_small skid crash crash2 crash3 rocket_boost nitro grab_collectable jump bowling_shoot anvil plunger portal swap goo photon_fire antikarticle_fire warpbubble_use time_dialation asteriod_impact cat_meow energy_bar_unfull last_lap_fanfare race_finish race_finish_victory".split(" ");
const LOOP={engine_small:4,skid:3};   // seconds; these files hold the sound twice, so that a loop from inside the first to inside the second has no gap
const MUSIC={mobius:["highway_gravel",1],nurburgring:["rennfieber",.8]};
const files={},buffers={};
export const preload=()=>{for(const n of NAMES)files[n]||=fetch(at(n)).then(r=>{if(!r.ok)throw Error(`${n}: ${r.status}`);return r.arrayBuffer();}).catch(e=>{console.warn("sound",e.message);delete files[n];return null;});};
const pick=a=>a[Math.random()*a.length|0],CRASH=["crash","crash2","crash3"];
export class Sound{
 constructor(muted,music=true){const A=globalThis.AudioContext||globalThis.webkitAudioContext;if(!A)return;const c=this.c=new A(),g=(v,to)=>{const n=c.createGain();n.gain.value=v;n.connect(to);return n;};this.g=g;
  const k=c.createDynamicsCompressor();k.threshold.value=-14;k.ratio.value=5;k.connect(c.destination);this.out=g(muted?0:.6,k);this.fx=g(1,this.out);this.tune=g(0,this.out);
  this.music=music;this.last={};this.cars=[];this.on=true;preload();
  for(const n of NAMES)(async()=>{if(!buffers[n]){const b=await files[n];if(!b||!this.c)return;try{buffers[n]=await this.c.decodeAudioData(b.slice(0));}catch(e){console.warn("sound",n,e.message);return;}}if(this.c){if(n==="engine_small")for(let i=0;i<4;i++)this.cars.push(this.loop(n,i*.9,i>0));if(n==="skid")this.skid=this.loop(n);}})();}
 // a sound that never ends: silent until its gain is raised
 loop(n,from=0,side=false){const c=this.c,s=c.createBufferSource(),v=this.g(0,this.fx);s.buffer=buffers[n];s.loop=true;s.loopStart=.2;s.loopEnd=.2+LOOP[n];if(side&&c.createStereoPanner){const p=c.createStereoPanner();p.connect(v);s.connect(p);v.pan=p.pan;}else s.connect(v);s.start(0,.2+from);return{s,v};}
 mute(m){if(this.c)this.out.gain.setTargetAtTime(m?0:.6,this.c.currentTime,.03);}
 run(on){if(!this.c||this.c.state==="closed")return;this.on=on;on?this.c.resume():this.c.suspend();this.tape();}
 // ---- music ----
 track(id){if(!this.c)return;const m=MUSIC[id]||null;if(this.song===m){this.level(1);return this.tape();}this.song=m;this.el?.pause();this.el=null;this.node?.disconnect();if(m&&this.music)this.put();this.level(1);this.tape();}
 put(){const e=this.el=new Audio(at(this.song[0]));e.loop=true;e.preload="auto";this.node=this.c.createMediaElementSource(e);this.node.connect(this.tune);}
 level(x,t=.4){this.loud=x;if(this.c)this.tune.gain.setTargetAtTime(this.song&&this.music?this.song[1]*x:0,this.c.currentTime,t);}
 tape(){const e=this.el;if(!e)return;if(this.on&&this.music)e.play().catch(()=>{});else e.pause();}
 setMusic(on){this.music=on;if(!this.c)return;if(on&&this.song&&!this.el)this.put();this.level(this.loud??1);this.tape();}
 // ---- engines ----
 // The pitch rule of the full game (Kart::updateEngineSFX): half from the speed, half from three pretended gears. w: 24 is the engine's top speed.
 pitch(w,air){let f=w/24;if(f>1)f=2-1/f;const q=Math.min(1,f);return air??.6+.35*(.9*f+3*(q%.333334));}
 // others: for each rival its distance, side (-1 left to 1 right) and speed
 engine(w,fire,drift,on,air=false,others=[]){if(!this.c)return;const t=this.c.currentTime,set=(p,v,k=.06)=>p.setTargetAtTime(v,t,k),me=this.cars[0];
  if(me){if(!air||!this.rate)this.rate=this.pitch(w);set(me.s.playbackRate,this.rate,.04);set(me.v.gain,on?.13+.05*Math.min(1,w/24):0,.08);}
  for(let i=1;i<4;i++){const q=this.cars[i],o=others[i-1];if(!q)continue;set(q.v.gain,on&&o&&o.d<60?.2/(1+.3*o.d):0,.1);if(o&&o.d<60){set(q.s.playbackRate,this.pitch(o.w)*(.94+.05*i));if(q.v.pan)set(q.v.pan,o.x*.7);}}
  if(this.skid)set(this.skid.v.gain,on&&drift&&!air?.22:0,.05);
  if(this.jet&&(!on||fire<2)&&t>this.jet.t0+.3){this.fade(this.jet,.25);this.jet=null;}}
 fade(q,s=.3){q.v.gain.cancelScheduledValues(this.c.currentTime);q.v.gain.setTargetAtTime(0,this.c.currentTime,s);q.s.stop(this.c.currentTime+s*6);}
 // one sound; hold: seconds before it fades away
 one(n,v=1,{rate=1,hold=0,gap=.09}={}){const c=this.c,b=buffers[n];if(!c||!b)return null;const t=c.currentTime;if(t<(this.last[n]??-9)+gap)return null;this.last[n]=t;const s=c.createBufferSource(),g=this.g(v,this.fx);s.buffer=b;s.playbackRate.value=rate;s.connect(g);s.onended=()=>g.disconnect();s.start();
  if(hold){g.gain.setTargetAtTime(0,t+hold,.3);s.stop(t+hold+2);}return{s,v:g,t0:t};}
 crash(v){return this.one(pick(CRASH),v,{rate:.93+Math.random()*.14});}
 // race: {laps, place} of the player, for the last lap and the finish
 play(e,race={}){if(!this.c)return;const x=e.x;switch(e.type){case"beep":this.one("pre_start_race",.8);break;case"go":this.one("start_race",.8);break;
  case"pad":this.one("rocket_boost",.55,{hold:2.6,gap:2.4});break;case"boost":this.one("rocket_boost",.3,{hold:x>1?1.3:.8,gap:1});break;
  case"nitro":if(this.jet)this.fade(this.jet,.1);this.jet=this.one("nitro",.9);break;case"box":this.one("grab_collectable",.7);break;
  case"rail":this.crash(.2+.5*Math.min(1,x||0));break;case"bump":this.crash(.45);break;case"land":this.one("crash2",.16,{rate:.7});break;case"jump":this.one("jump",.3);break;
  case"lap":if(race.laps>1&&x===race.laps-1)this.one("last_lap_fanfare",.9);else this.one("pre_start_race",.4);break;
  case"finish":this.level(.3);this.one(race.place===1?"race_finish_victory":"race_finish",.9);break;
  case"slow":this.one("time_dialation",.5,{gap:1.5});break;case"absorb":this.one("goo",1);break;case"bubbleEnd":this.one("energy_bar_unfull",.5);break;
  case"boom":x==="rock"?this.one("asteriod_impact",.6):x==="hole"?this.one("portal",.5,{rate:.6}):this.one("bowling_shoot",.25);break;
  case"hit":this.crash(.7);break;case"kick":this.one("bowling_shoot",.22,{rate:1.4});break;case"blind":this.one("plunger",.9);break;case"worm":this.one("portal",.7);break;
  case"cat":this.one("cat_meow",.9);break;case"heat":this.one("anvil",.5);break;case"score":this.one("grab_collectable",.5,{rate:1.3});break;
  case"use":{const u={rocket:["rocket_boost",.55,{hold:2.6}],hole:["bowling_shoot",.5],rock:["bowling_shoot",.5,{rate:.7}],heat:["anvil",.5],wave:["time_dialation",.5,{gap:1.5}],bubble:["warpbubble_use",.6],worm:["portal",.7],super:["swap",.6],photon:["photon_fire",.8],anti:["antikarticle_fire",.5]}[x];if(u)this.one(...u);break;}}}
 close(){this.el?.pause();if(this.el)this.el.removeAttribute("src");this.el=null;if(this.c&&this.c.state!=="closed")this.c.close();this.c=null;}
}
