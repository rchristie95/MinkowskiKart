// Minkowski Kart, light browser version. Copyright (C) 2026 Robson Christie.
// SPDX-License-Identifier: GPL-3.0-or-later. See LICENSE.txt and COPYING.
import{Race,DRIVERS,LEVELS,PRESETS,C0,DRIFT1,DRIFT2,shownC,topSpeed}from"./sim.js";
import{TAU,mod}from"./track.js";
import{TRACKS}from"./tracks.js";
import{View,COLORS}from"./view.js";
import{Sound,preload}from"./sound.js";
import{Demo,DEMOS}from"./demo.js";
import{ITEMS}from"./icons.js";
import css from"./style.js";

const keep={C:C0,track:0,laps:TRACKS.map(t=>t.laps),driver:0,level:"normal",rel:true,dop:false,mute:false,music:true,cam:0,seed:3};   // choices survive leaving the room
const clock=t=>{t=Math.max(0,t);const m=Math.floor(t/60),s=t-m*60;return`${m}:${s<9.995?"0":""}${s.toFixed(2)}`;};
// C is the simulated speed of light of the full game's settings, c what the dashboard shows.
const showC=c=>c.toFixed(c<99.95?1:0);
const HTML=`<div class="k"><canvas class="v" tabindex="0" aria-label="Race view. Arrow keys drive."></canvas>
<div class="tz" hidden><div class="knob" hidden><i></i></div></div>
<div class="bar"><button data-a="exit">Back to the lab</button><div data-r="tools" hidden><button class="look" aria-pressed="false">Look back [B]</button><button data-a="dop" aria-pressed="false">Colour shift</button><button data-a="mute" aria-pressed="false">Sound</button><button data-a="pause">Pause</button></div></div>
<div data-r="hud" hidden><div class="lapbox"><b><span data-r="place">4</span><small>/4</small></b><div>Lap <span data-r="lap">1</span>/<span data-r="laps">3</span></div><div data-r="side"></div><ol data-r="order"></ol></div>
<canvas class="map" width="300" height="184" aria-hidden="true"></canvas>
<div class="dash"><div class="beta"><span>β</span><canvas width="360" height="30" aria-hidden="true"></canvas><b data-r="b">0.00</b></div><div class="cells"><div><span data-r="vl">Speed v</span><b class="cy"><i data-r="v">0</i> <small>m/s</small></b></div><div><span>Light c</span><b class="am"><i data-r="c">5.0</i> <small>m/s</small></b></div><div><span>γ</span><b data-r="g">1.0</b></div></div><div class="clocks"><div><span>Track time</span><b data-r="t">0:00.00</b></div><div><span>Kart time</span><b class="gr" data-r="tau">0:00.00</b></div></div></div>
<button class="item" data-a="item" hidden></button><div class="chg" aria-hidden="true" hidden><i></i></div><div class="pads" hidden><button class="drift" tabindex="-1">Drift</button><button class="fwd" tabindex="-1">Forward</button><button class="back" tabindex="-1">Back</button><button class="look" tabindex="-1" aria-pressed="false">Look back</button></div></div>
<div class="blind" aria-hidden="true"></div><div class="cap" hidden><b data-r="capn"></b><p data-r="capt" role="status"></p><small data-r="turn"></small><canvas width="720" height="96" data-r="strip" hidden role="img" aria-label="The road from above: where the other kart is, and where you see it."></canvas><div class="row"><button data-a="skip"></button><button data-a="demos">All power-ups</button></div></div>
<div class="big" aria-live="assertive"></div><div class="msg" role="status"></div><div class="panel"></div></div>`;
const CREDITS=`<details><summary>How it works</summary><ul>
<li>One second on your kart's clock is one real second. The track's clock, and with it the race, runs γ times faster.</li>
<li>Nothing gets past c. The engine brings you to 84 % of c, a boost to 96 %, a boost and nitro together to 99 %. Those limits are rules of the game, γ is the real one.</li>
<li>The view bunches up ahead of you, and you see the others where they were when their light left. A kart that outruns your light is seen several times. Colour shift adds the redshift and blueshift.</li>
<li>Simplified: there is no physics engine, the effects fade out close to your kart, looking back is exact only up to 0.6 c, and the black hole bends more light than its size would allow. The warp bubble and the other power-ups are science fiction.</li></ul></details>
<details><summary>Licence and credits</summary><p class="dim">Game, track and kart models: Minkowski Kart by Robson Christie, based on SuperTuxKart by its contributors. Karts and drivers were generated with Meshy AI and rebuilt for the game; here they are reduced. The idea of slow light in a game, and the full game's colour-shift work, draw on OpenRelativity by the MIT Game Lab. Drawn with three.js (MIT licence).</p><p class="dim">Sounds and music come from the full game. The sounds are by many authors, under Creative Commons and other free licences; <a href="${new URL("./assets/sound/LICENSES.txt",import.meta.url)}" target="_blank" rel="noopener">list of sounds</a> names them.</p><p class="dim">Nürburgring GP: road map and outline © <a href="https://www.openstreetmap.org/copyright" target="_blank" rel="noopener">OpenStreetMap contributors</a>, Open Database License (<a href="https://opendatacommons.org/licenses/odbl/" target="_blank" rel="noopener">ODbL</a>). Heights: SRTM (NASA, USGS) through <a href="https://www.opentopodata.org/" target="_blank" rel="noopener">OpenTopoData</a>. The track file made from them is under the ODbL too. “Nürburgring” is a trademark of its owner. This is a free fan project, not connected with the circuit. The licences give no rights to the name.</p><p class="dim">The program is free software under the GNU General Public License, version 3 or later, without any warranty. The kart models come from the full game, which gives no separate licence for them; the notice says what is known. <a href="${new URL("./LICENSE.txt",import.meta.url)}" target="_blank" rel="noopener">Notice</a> · <a href="${new URL("./COPYING",import.meta.url)}" target="_blank" rel="noopener">Full licence</a></p></details>`;

export async function mount(el,{onExit=()=>{}}={}){
 const host=document.createElement("div"),root=host.attachShadow({mode:"open"});root.innerHTML=`<style>${css}</style>${HTML}`;if(getComputedStyle(el).position==="static")host.style.position="fixed";el.append(host);
 const ac=new AbortController,sig={signal:ac.signal},$=q=>root.querySelector(q),r=n=>$(`[data-r=${n}]`),calmQ=matchMedia("(prefers-reduced-motion: reduce)");
 const k=$(".k"),canvas=$("canvas.v"),panel=$(".panel"),big=$(".big"),msg=$(".msg"),map=$(".map"),mapX=map.getContext("2d"),bar=$(".beta canvas"),barX=bar.getContext("2d");
 let view,race,demo=null,sound=null,mode="menu",paused=false,held=false,dead=false,raf=0,last=0,ready=0,loadedAll=false,hudT=0,lastFocus=document.activeElement;const timers=new Set,keys=new Set,seenNotes=new Set;
 const later=(f,ms)=>{const t=setTimeout(()=>{timers.delete(t);f();},ms);timers.add(t);return t;};
 const touchy=matchMedia("(pointer: coarse)").matches||navigator.maxTouchPoints>0&&(matchMedia("(hover: none)").matches||innerWidth<768);let touch=touchy;
 const input={steer:0,gas:false,brake:false,drift:false},tc={steer:0,gas:false,back:false,drift:false,look:false};
 const destroy=()=>{if(dead)return;dead=true;cancelAnimationFrame(raf);ac.abort();for(const t of timers)clearTimeout(t);timers.clear();sound?.close();sound=null;ro?.disconnect();view?.dispose();host.remove();if(globalThis.kart===api)delete globalThis.kart;if(lastFocus?.isConnected)lastFocus.focus?.({preventScroll:true});};
 const exit=()=>{if(!dead)onExit();};let ro;
 try{view=new View(canvas,{calm:calmQ.matches,low:touchy||innerWidth<768,track:TRACKS[keep.track].track||TRACKS[keep.track=0].track});}catch(e){console.error(e);panel.innerHTML=`<div class="card"><h1>Minkowski Kart</h1><p>This browser could not start WebGL, which the game needs for its 3D picture.</p><p><a href="https://rchristie95.github.io/MinkowskiKart/">Get the full game</a></p></div>`;$("[data-a=exit]").onclick=exit;return{destroy,pause(){},resume(){}};}
 calmQ.addEventListener("change",()=>view.calm=calmQ.matches,sig);view.mode=keep.cam;
 const size=()=>{const w=k.clientWidth||300,h=k.clientHeight||200;view.resize(w,h);if(paused||mode!=="race")draw(0);};
 const turned={yaw:0,pitch:0};   // how far the head is turned while a demo is watched
 const turnBy=(y,p)=>{turned.yaw+=y;turned.pitch=Math.max(-1.2,Math.min(1.2,turned.pitch+p));};
 let lookOn=false,lookPad=false,lookShown=false;   // lookOn: a short press keeps the view back until the next one
 const draw=dt=>{if(race&&!dead){const b=mode==="race"&&(lookOn||lookPad||tc.look||keys.has("look"));view.turn=mode==="race"&&demo&&!demo.turn?turned:null;view.back=b||mode==="race"&&!!demo?.back;if(b!==lookShown){lookShown=b;for(const e of root.querySelectorAll(".look"))e.setAttribute("aria-pressed",b);}}if(race&&!dead)view.render(race,dt,{mode,relativity:keep.rel||!!demo,doppler:keep.dop});};
 const sync=()=>sound?.run(!document.hidden&&!paused&&!held);let doneT=0;
 const say=(t,ms=2600)=>{msg.textContent=t;msg.classList.add("on");clearTimeout(say.t);timers.delete(say.t);say.t=later(()=>msg.classList.remove("on"),ms);};
 const note=(id,t,ms)=>{if(!seenNotes.has(id)){seenNotes.add(id);say(t,ms);}};
 // ---- pages -------------------------------------------------------------------------------------------
 const word=()=>{const c=shownC(keep.C);return c<7?"Light is barely faster than a kart.":c<30?"Clocks slow down and the track bends at racing speed.":"Only a hint of relativity.";};
 const cBox=short=>`<span class="lab">Speed of light</span><div class="row three">${PRESETS.map(p=>`<button data-c="${p.C}" aria-pressed="${p.C===keep.C}">${p.name}<small>${shownC(p.C).toFixed(0)} m/s</small></button>`).join("")}</div>
  <p class="dim"><span data-r="word">${word()}</span> ${short?"Your clock runs in real time, the track's clock runs γ times faster.":"You are in the kart frame: your clock runs in real time, the track's clock runs γ times faster. The closer you get to c, the larger γ."}</p>`;
 const wireC=()=>{for(const b of panel.querySelectorAll("[data-c]"))b.onclick=()=>setC(+b.dataset.c);};
 function setC(C){const p=PRESETS.find(p=>p.C===C);if(!p||demo)return;keep.C=C;if(race)race.setLight(C);
  if(panel.querySelector("[data-c]")){r("word").textContent=word();for(const b of panel.querySelectorAll("[data-c]"))b.setAttribute("aria-pressed",+b.dataset.c===C);long();loading();}
  else say(`Speed of light: ${p.name}, ${showC(shownC(C))} m/s`,1600);}
 // the keys - and + go to the next of the three settings
 const stepC=d=>{if(demo)return;const p=PRESETS[PRESETS.findIndex(p=>p.C===keep.C)+d];if(p)setC(p.C);else say(`Speed of light: ${showC(shownC(keep.C))} m/s, there is no ${d>0?"faster":"slower"} setting`,1600);};
 const relBox=`<label class="ck"><input type="checkbox" data-r="rel" ${keep.rel?"checked":""}> Show the relativistic view</label>`;
 const wireRel=()=>{r("rel").checked=keep.rel;r("rel").onchange=e=>{keep.rel=e.target.checked;draw(0);};};
 const chrome=on=>{r("hud").hidden=!on;k.classList.toggle("watch",!!demo&&!demo.turn);k.classList.toggle("demo",!!demo);k.classList.toggle("fly",!!demo?.fly);$(".cap").hidden=!on||!demo;r("tools").hidden=!on;$(".tz").hidden=!on||!touch;k.classList.toggle("touch",touch);$(".pads").hidden=!touch;k.classList.toggle("day",!!race?.track.day);};
 const theTrack=()=>TRACKS[keep.track].track;
 function menu(){demo=null;mode="menu";pausing(false);k.dataset.mode=mode;big.textContent="";msg.classList.remove("on");sound?.engine(0,0,0,false);sound?.track(null);race=new Race({player:false,track:theTrack(),C:keep.C,seed:keep.seed++});chrome(false);view.setDrivers(race);
  panel.hidden=false;panel.innerHTML=`<div class="card"><h1>Minkowski Kart</h1><p>${touch?"Slide your left thumb to steer. Hold <b>Forward</b> to drive, <b>Back</b> to brake and then reverse. For a drift slide from Forward to <b>Drift</b> while you steer, and let go for a boost. <b>Look back</b> shows who is behind you.":"<kbd>Up</kbd> or <kbd>W</kbd> drives, <kbd>Down</kbd> or <kbd>S</kbd> brakes and then reverses, <kbd>Left Right</kbd> or <kbd>A D</kbd> steer. Hold <kbd>Space</kbd> while you steer to drift and let go for a boost. <kbd>E</kbd> uses a power-up, <kbd>B</kbd> looks back."}</p>
  <span class="lab">Track</span><div class="trk">${TRACKS.map((t,i)=>`<button data-t="${i}" aria-pressed="${i===keep.track}">${t.pic}<b>${t.name}</b><small>${t.about}</small></button>`).join("")}</div><p class="osm" data-r="osm">Map data <a href="https://www.openstreetmap.org/copyright" target="_blank" rel="noopener">© OpenStreetMap contributors</a></p>
  ${cBox(true)}
  <span class="lab">Driver</span><div class="who">${DRIVERS.map((d,i)=>`<button data-d="${i}" aria-pressed="${i===keep.driver}"><img alt="" src="${new URL(`./assets/${d.id}-icon.webp`,import.meta.url)}">${d.name}</button>`).join("")}</div>
  <span class="lab">Rivals</span><div class="row">${Object.entries(LEVELS).map(([id,l])=>`<button data-l="${id}" aria-pressed="${id===keep.level}">${l.name}</button>`).join("")}</div>
  <span class="lab">Laps: <span data-r="long"></span></span><div class="row">${[1,2,3].map(n=>`<button data-n="${n}" aria-pressed="${n===keep.laps[keep.track]}">${n}</button>`).join("")}</div>${relBox}
  <div class="row stick"><button class="go" data-a="start"></button><button data-a="demos">Power-up demos</button><button data-a="music">${tuneText()}</button></div>
  <p class="dim">A light browser version. <a href="https://rchristie95.github.io/MinkowskiKart/" target="_blank" rel="noopener">The full game</a> is free and has nine drivers, more tracks and more physics.</p>
  ${touch?"":`<details><summary>All keys</summary><p class="dim"><kbd>Up</kbd> or <kbd>W</kbd> forward, <kbd>Down</kbd> or <kbd>S</kbd> brake, then reverse, <kbd>Left Right</kbd> or <kbd>A D</kbd> steer, <kbd>Space</kbd> or <kbd>Shift</kbd> drift, <kbd>E</kbd> or <kbd>Enter</kbd> power-up (while you look back: backwards), <kbd>R</kbd> redshift and blueshift, <kbd>B</kbd> look back (hold), <kbd>V</kbd> camera, <kbd>-</kbd> <kbd>+</kbd> slower or faster light, <kbd>M</kbd> sound, <kbd>P</kbd> or <kbd>Esc</kbd> pause. Gamepad: stick steers, A or right trigger forward, B or left trigger brake and reverse, X drift, Y power-up, left bumper look back, Start pause.</p></details>`}${CREDITS}</div>`;
  for(const b of panel.querySelectorAll("[data-d]"))b.onclick=()=>{keep.driver=+b.dataset.d;for(const q of panel.querySelectorAll("[data-d]"))q.setAttribute("aria-pressed",q===b);};
  for(const b of panel.querySelectorAll("[data-l]"))b.onclick=()=>{keep.level=b.dataset.l;for(const q of panel.querySelectorAll("[data-l]"))q.setAttribute("aria-pressed",q===b);};
  const laps=()=>{for(const q of panel.querySelectorAll("[data-n]"))q.setAttribute("aria-pressed",+q.dataset.n===keep.laps[keep.track]);long();};
  for(const b of panel.querySelectorAll("[data-n]"))b.onclick=()=>{keep.laps[keep.track]=+b.dataset.n;laps();};
  for(const b of panel.querySelectorAll("[data-t]"))b.onclick=()=>{choose(+b.dataset.t);laps();};
  laps();wireC();wireRel();credit();loading();panel.scrollTop=0;}
 const credit=()=>{const e=r("osm");if(e)e.hidden=!TRACKS[keep.track].credit;};
 // about how long the race takes on the driver's clock
 function long(){const e=r("long");if(!e)return;const t=keep.laps[keep.track]*TRACKS[keep.track].lapTime[keep.C];e.textContent=`about ${t<100?Math.round(t/10)*10+" seconds":`${Math.round(t/30)/2} minutes`.replace(".5","½").replace(/^about 1 minutes/,"about 1 minute")} of driving`;}
 // The data of the second track come only when it is chosen. The loading belongs to this visit and ends with it.
 const waits=[];
 function choose(i){keep.track=i;const T=TRACKS[i],mark=()=>{for(const q of panel.querySelectorAll("[data-t]"))q.setAttribute("aria-pressed",+q.dataset.t===keep.track);credit();};mark();loading();
  const show=()=>{if(dead||mode!=="menu"||keep.track!==i)return;race=new Race({player:false,track:T.track,C:keep.C,seed:keep.seed++});chrome(false);view.setDrivers(race);draw(0);loading();};
  if(T.track)return show();
  (waits[i]||=T.load(ac.signal).then(t=>{T.track=t;}).finally(()=>waits[i]=null)).then(show).catch(e=>{if(dead)return;console.error(e);if(keep.track===i){keep.track=0;mark();for(const q of panel.querySelectorAll("[data-n]"))q.setAttribute("aria-pressed",+q.dataset.n===keep.laps[0]);long();loading();}say("This track could not be loaded. Check your connection and try again.",5000);});}
 function loading(){const all=loadedAll&&!!theTrack(),b=panel.querySelector("[data-a=start]");if(b){b.disabled=!all;b.textContent=all?`Start: ${PRESETS.find(p=>p.C===keep.C).name}, ${shownC(keep.C).toFixed(0)} m/s`:loadedAll?"Loading the track":`Loading karts ${ready} of 4`;if(all&&!b.dataset.f){b.dataset.f=1;b.focus({preventScroll:true});}}}
 // ---- the demos of the power-ups: a card with all of them, a scene to watch, and a round to try it ----
 const ringAt=TRACKS.findIndex(t=>t.id==="nurburgring");
 function demos(){demo=null;const from=mode;if(from!=="menu")menu();chrome(false);panel.innerHTML=`<div class="card"><h2>Power-ups</h2><p>Pick one and watch what it does. Then it is your turn to drive with it.</p><div class="pow">${Object.keys(DEMOS).map(id=>`<button data-p="${id}">${ITEMS[id][2]}<span><b>${ITEMS[id][0]}</b><small>${ITEMS[id][1]}</small></span></button>`).join("")}</div><p class="dim" data-r="wait"></p><div class="row stick"><button class="go" data-a="menu">Back to the race</button></div></div>`;for(const b of panel.querySelectorAll("[data-p]"))b.onclick=()=>play(b.dataset.p);panel.scrollTop=0;panel.querySelector("[data-p]").focus({preventScroll:true});}
 let asked=0;
 function play(id,turn=false){const T=TRACKS[ringAt],me=++asked,w=r("wait");if(!T.track||!loadedAll){if(w)w.textContent="Loading…";const again=()=>{if(!dead&&me===asked)play(id,turn);};
   if(!T.track)(waits[ringAt]||=T.load(ac.signal).then(t=>{T.track=t;}).finally(()=>waits[ringAt]=null)).then(again).catch(e=>{if(dead)return;console.error(e);if(w)w.textContent="The road for the demos could not be loaded. Check your connection and try again.";});else later(again,300);return;}
  if(!sound)sound=new Sound(keep.mute,keep.music);sync();fresh();doneT=0;half=-1;demo=new Demo(id,T.track,keep.driver,turn);turned.yaw=turned.pitch=0;race=demo.race;sound.track(T.id);view.setDrivers(race);mode="race";k.dataset.mode=mode;pausing(false);panel.hidden=true;panel.innerHTML="";release();chrome(true);big.textContent="";msg.classList.remove("on");
  put(r("capn"),ITEMS[id][0]);r("turn").hidden=turn;put(r("turn"),touch?"Drag to look around.":"Drag or use the arrow keys to look around.");$("[data-a=skip]").textContent=turn?"Watch again":"Skip: my turn";r("strip").hidden=!demo.fly;$("[data-a=pause]").hidden=$("[data-a=dop]").hidden=false;$("[data-a=dop]").setAttribute("aria-pressed",keep.dop);$("[data-a=mute]").textContent=keep.mute?"Sound off":"Sound on";canvas.focus({preventScroll:true});caption();hud(true);}
 function caption(){const e=r("capt"),t=demo.text===null?`Your turn to drive! ${touch?"Tap the power-up":"Fire with E"}. You get a new one after each use.`:demo.text;put(e,t);e.hidden=!t;}
 // the road from above: where the kart is now, and the places where you see it
 function strip(){const e=r("strip"),X=e.getContext("2d"),W=e.width,H=e.height,q=demo.other,M=race.M,me=race.me,f=race.track.frame(me.U,me.v,me.h+.75),L=demo.L||=[],n=race.images(q,f.p.slice(),race.cOf(me),L),at=U=>W*.56+(U-me.U)*M*W/62,y=H*.36;X.clearRect(0,0,W,H);X.fillStyle="rgba(120,140,150,.35)";X.fillRect(0,y-13,W,26);X.font="600 21px Consolas,monospace";X.textBaseline="middle";
  X.fillStyle="#39ff88";X.beginPath();X.arc(at(me.U),H*.8,8,0,TAU);X.fill();X.textAlign="left";X.fillText("you",at(me.U)+14,H*.81);X.strokeStyle="#ffc857";X.lineWidth=1.5;for(let i=0;i<n;i++){X.globalAlpha=.55;X.beginPath();X.moveTo(at(L[i].U),y);X.lineTo(at(me.U),H*.8);X.stroke();X.globalAlpha=1;X.fillStyle="#ffc857";X.beginPath();X.arc(at(L[i].U),y,8.5,0,TAU);X.fill();}
  X.strokeStyle="#fff";X.lineWidth=3;X.beginPath();X.arc(clampX(at(q.U),W),y,12,0,TAU);X.stroke();X.textAlign="left";X.fillStyle="#ffc857";X.fillText("● where you see it",8,H*.84);X.fillStyle="#fff";X.textAlign="right";X.fillText("○ where it is",W-8,H*.84);}
 const clampX=(x,W)=>Math.max(14,Math.min(W-14,x));
 function start(){demo=null;if(!loadedAll||!theTrack())return;if(!sound)sound=new Sound(keep.mute,keep.music);sync();fresh();doneT=0;half=-1;race=new Race({C:keep.C,track:theTrack(),laps:keep.laps[keep.track],level:keep.level,driver:keep.driver,seed:keep.seed++*7+(Date.now()&1023)});sound.track(TRACKS[keep.track].id);view.setDrivers(race);mode="race";k.dataset.mode=mode;pausing(false);panel.hidden=true;panel.innerHTML="";release();chrome(true);big.textContent="3";msg.classList.remove("on");sound.play({type:"beep"});$("[data-a=pause]").hidden=$("[data-a=dop]").hidden=false;canvas.focus({preventScroll:true});hud(true);
  $("[data-a=dop]").setAttribute("aria-pressed",keep.dop);$("[data-a=mute]").textContent=keep.mute?"Sound off":"Sound on";}
 // while paused the driving buttons, the power-up and the race buttons are gone (style.js)
 const pausing=on=>{paused=on;k.classList.toggle("paused",on);};
 function pauseGame(){if(mode==="menu"||paused||mode==="done")return;pausing(true);release();sync();panel.hidden=false;if(demo){panel.innerHTML=`<div class="card"><h2>${ITEMS[demo.id][0]}</h2><div class="row"><button class="go" data-a="resume">Go on</button></div><div class="row"><button data-a="watch">Watch the demo</button><button data-a="turn">My turn to drive</button></div><div class="row"><button data-a="demos">All power-ups</button><button data-a="music">${tuneText()}</button><button data-a="menu">Menu</button></div></div>`;panel.scrollTop=0;panel.querySelector(".go").focus({preventScroll:true});return;}panel.innerHTML=`<div class="card"><h2>Paused</h2><div class="row"><button class="go" data-a="resume">Go on</button></div>${cBox()}${relBox}<p class="dim">Try it: change the speed of light while you wait, then go on. With faster light the strange effects fade away.</p><div class="row"><button data-a="start">Start again</button><button data-a="music">${tuneText()}</button><button data-a="menu">Menu</button></div>${CREDITS}</div>`;panel.scrollTop=0;wireC();wireRel();panel.querySelector(".go").focus({preventScroll:true});}
 function resumeGame(){if(!paused)return;pausing(false);panel.hidden=true;panel.innerHTML="";sync();last=0;release();canvas.focus({preventScroll:true});}
 function finish(){mode="done";k.dataset.mode=mode;$(".tz").hidden=true;$(".pads").hidden=true;$(".item").hidden=true;big.textContent="";later(()=>{if(mode==="done"&&!dead)results();},2200);$("[data-a=pause]").hidden=$("[data-a=dop]").hidden=true;}
 const table=()=>{const me=race.me,first=race.results[0];return race.order.map(q=>`<tr class="${q===me?"me":""}"><td>${q.place}</td><td>${q===me?"You, ":""}${q.name}</td><td>${q.done?(q===first?clock(q.endT):"+"+(q.endT-first.endT).toFixed(2)+" s"):"on the road"}</td><td>${q.done?clock(q.endTau):""}</td></tr>`).join("");};
 function results(){const me=race.me,gap=me.endT-me.endTau,best=Math.min(...me.lapTau);panel.hidden=false;msg.classList.remove("on");r("hud").hidden=true;panel.innerHTML=`<div class="card"><h2>${["You won!","Second place","Third place","Fourth place"][me.place-1]}</h2>
  <table><thead><tr><th></th><th>Driver</th><th>Track clock</th><th>Own clock</th></tr></thead><tbody>${table()}</tbody></table>
  <p>${gap>1?`The clock at the start gate counted <b class="am">${clock(me.endT)}</b>, your own only <b class="gr">${clock(me.endTau)}</b>. You are now <b>${gap.toFixed(0)} seconds younger</b> than if you had stood at the gate.`:`Both clocks agree almost exactly: ${race.mixed?"in such fast light":`with light at ${showC(race.c)} m/s`} your kart is too slow for time dilation. Try slower light.`}</p>
  <table><thead><tr><th>Lap</th><th>Track clock</th><th>Own clock</th></tr></thead><tbody>${me.lapT.map((t,i)=>`<tr class="${me.lapTau[i]===best?"me":""}"><td>${i+1}</td><td>${clock(t)}</td><td>${clock(me.lapTau[i])}</td></tr>`).join("")}</tbody></table>
  <p class="dim">${TRACKS[keep.track].name}, ${race.laps} ${race.laps>1?"laps":"lap"}, ${race.mixed?"speed of light changed during the race, so the times do not compare with other races.":`light at ${showC(race.c)} m/s. Highest speed: ${(me.topBeta*100).toFixed(1)} % of the speed of light.`}${race.track.credits?` ${race.track.credits.short.replace("©",'<a href="'+race.track.credits.link+'" target="_blank" rel="noopener">©')}</a>`:""}</p><div class="row"><button class="go" data-a="start">Race again</button><button data-a="menu">Menu</button></div></div>`;panel.scrollTop=0;panel.querySelector(".go").focus({preventScroll:true});}
 // ---- driving -------------------------------------------------------------------------------------------
 const act={exit,start,demos,watch:()=>play(demo.id),turn:()=>play(demo.id,true),skip:()=>play(demo.id,!demo.turn),resume:resumeGame,menu,pause:()=>pauseGame(),item(){if(mode!=="race"||paused||demo&&!demo.turn)return;race.use(race.me,view.back);},
  dop(){keep.dop=!keep.dop;$("[data-a=dop]").setAttribute("aria-pressed",keep.dop);if(keep.dop&&!keep.rel){keep.rel=true;}say(keep.dop?"Colour shift on: blue ahead, red behind. Some light leaves the visible range.":"Colour shift off.",2600);if(paused)draw(0);},
  mute(){keep.mute=!keep.mute;sound?.mute(keep.mute);$("[data-a=mute]").textContent=keep.mute?"Sound off":"Sound on";},
  music(){keep.music=!keep.music;sound?.setMusic(keep.music);for(const b of root.querySelectorAll("[data-a=music]"))b.textContent=tuneText();}};
 const tuneText=()=>keep.music?"Music: on":"Music: off";
 root.addEventListener("click",e=>{const b=e.target.closest?.("[data-a]");if(!b||b.disabled)return;act[b.dataset.a]?.();if(b.closest(".bar")&&mode==="race"&&!paused)canvas.focus({preventScroll:true});},sig);
 const code=e=>({ArrowUp:"gas",KeyW:"gas",ArrowDown:"brake",KeyS:"brake",ArrowLeft:"left",KeyA:"left",ArrowRight:"right",KeyD:"right",Space:"drift",ShiftLeft:"drift",ShiftRight:"drift",KeyB:"look"})[e.code];
 addEventListener("keydown",e=>{if(e.ctrlKey||e.metaKey||e.altKey||dead)return;if(mode!=="race")return;
  if(paused){if((e.code==="KeyP"||e.code==="Escape")&&!e.repeat){e.preventDefault();resumeGame();}return;}
  const onButton=root.activeElement?.closest?.("button,a,input,summary");if(onButton&&(e.code==="Enter"||e.code==="Space"||e.code==="NumpadEnter"))return;   // these press the button
  const c=code(e);if(c&&touch){touch=false;release();chrome(true);hud(true);}   // back to the keyboard
  if(c){keys.add(c);e.preventDefault();e.stopPropagation();return;}if(e.repeat)return;const f={KeyE:act.item,Enter:act.item,KeyR:act.dop,KeyM:act.mute,KeyP:act.pause,Escape:act.pause,KeyV:()=>{if(demo&&!demo.turn)return;keep.cam=view.mode=(view.mode+1)%3;say(["Chase camera","Far camera","Driver's seat"][view.mode],1200);},Minus:()=>stepC(-1),Equal:()=>stepC(1),NumpadSubtract:()=>stepC(-1),NumpadAdd:()=>stepC(1)}[e.code];
  if(f){e.preventDefault();e.stopPropagation();f();}},{...sig,capture:true});
 addEventListener("keyup",e=>{const c=code(e);if(c)keys.delete(c);},{...sig,capture:true});
 addEventListener("blur",()=>{release();pauseGame();},sig);document.addEventListener("visibilitychange",()=>{if(document.hidden)pauseGame();sync();},sig);
 // left thumb steers, right thumb drives. Every finger has its own buttons, so steering, Forward and Drift work together. A finger that
 // slides from Forward to Drift keeps driving; one that leaves the buttons, is lifted or gets lost lets go of them.
 const fingers=new Map,B3={gas:$(".fwd"),back:$(".back"),drift:$(".drift"),look:$(".pads .look")},press=()=>{for(const n in B3){tc[n]=[...fingers.values()].some(q=>q[n]);B3[n].classList.toggle("on",tc[n]);}};let steerId=null;
 function release(){lookOn=lookPad=false;keys.clear();fingers.clear();press();tc.steer=0;steerId=null;$(".knob").hidden=true;}
 {const z=$(".tz"),kn=$(".knob"),dot=$(".knob i");let x0=0;const end=e=>{if(e.pointerId===steerId){steerId=null;tc.steer=0;kn.hidden=true;}};
  z.addEventListener("pointerdown",e=>{if(steerId!==null)return;steerId=e.pointerId;x0=e.clientX;const b=z.getBoundingClientRect();kn.hidden=false;kn.style.left=e.clientX-b.left+"px";kn.style.top=e.clientY-b.top+"px";dot.style.transform="";try{z.setPointerCapture(steerId);}catch{}e.preventDefault();},sig);
  z.addEventListener("pointermove",e=>{if(e.pointerId!==steerId)return;const d=Math.max(-44,Math.min(44,e.clientX-x0));tc.steer=d/44;dot.style.transform=`translateX(${d}px)`;},sig);for(const t of["pointerup","pointercancel","lostpointercapture"])z.addEventListener(t,end,sig);
  const box=$(".pads"),over=(e,q)=>{let best=16,n="";for(const m in B3){const b=B3[m].getBoundingClientRect(),d=Math.hypot(Math.max(b.left-e.clientX,0,e.clientX-b.right),Math.max(b.top-e.clientY,0,e.clientY-b.bottom));if(d<best){best=d;n=m;}}
   q.gas=n==="gas"||(n==="drift"||n==="look")&&q.gas;q.back=n==="back";q.drift=n==="drift";q.look=n==="look";if(!q.look)q.tap=0;press();};
  box.addEventListener("pointerdown",e=>{const q={tap:e.timeStamp};fingers.set(e.pointerId,q);try{box.setPointerCapture(e.pointerId);}catch{}over(e,q);if(q.look&&lookOn){lookOn=false;q.look=false;q.tap=0;press();}e.preventDefault();},sig);
  box.addEventListener("pointermove",e=>{const q=fingers.get(e.pointerId);if(q)over(e,q);},sig);for(const t of["pointerup","pointercancel","lostpointercapture"])box.addEventListener(t,e=>{const q=fingers.get(e.pointerId);if(!q)return;if(t==="pointerup"&&q.look&&q.tap&&e.timeStamp-q.tap<300)lookOn=true;fingers.delete(e.pointerId);press();},sig);box.addEventListener("contextmenu",e=>e.preventDefault(),sig);
  addEventListener("pointerdown",e=>{if(e.pointerType==="touch"&&!touch){touch=true;chrome(mode==="race");}},{...sig,capture:true});}
 // the button at the top: hold it to look back, or press it shortly to keep looking back until the next press
 {const b=$(".bar .look");let t0=0,id=null;b.addEventListener("pointerdown",e=>{if(e.button)return;if(lookOn){lookOn=false;t0=0;}else{lookPad=true;t0=e.timeStamp;}id=e.pointerId;try{b.setPointerCapture(id);}catch{}},sig);
  for(const t of["pointerup","pointercancel","lostpointercapture"])b.addEventListener(t,e=>{if(e.pointerId!==id)return;id=null;if(t==="pointerup"&&lookPad&&e.timeStamp-t0<300)lookOn=true;lookPad=false;},sig);
  b.addEventListener("click",e=>{if(!e.detail)lookOn=!lookOn;canvas.focus({preventScroll:true});},sig);}
 // while a demo is watched, a mouse or finger drags the view along; a double click turns it back
 {let id=null,x=0,y=0;canvas.addEventListener("pointerdown",e=>{if(id!==null||e.button||!demo||demo.turn||paused)return;id=e.pointerId;x=e.clientX;y=e.clientY;try{canvas.setPointerCapture(id);}catch{}},sig);
  canvas.addEventListener("pointermove",e=>{if(e.pointerId!==id)return;const q=view.cam.fov*Math.PI/180/Math.max(1,k.clientHeight);if(demo&&!demo.turn&&!paused)turnBy(-(e.clientX-x)*q,(e.clientY-y)*q);x=e.clientX;y=e.clientY;},sig);
  for(const t of["pointerup","pointercancel","lostpointercapture"])canvas.addEventListener(t,e=>{if(e.pointerId===id)id=null;},sig);canvas.addEventListener("dblclick",()=>{turned.yaw=turned.pitch=0;},sig);}
 const pad={};let padLook=false;
 function read(){let s=(keys.has("right")?1:0)-(keys.has("left")?1:0)+tc.steer,g=keys.has("gas")||tc.gas,b=keys.has("brake")||tc.back,d=keys.has("drift")||tc.drift;
  const p=globalThis.navigator.getGamepads?.()?.find?.(q=>q?.connected&&q.mapping==="standard");if(p){const B=i=>p.buttons[i]?.pressed||p.buttons[i]?.value>.3,x=p.axes[0]||0;if(Math.abs(x)>.14)s+=x;if(B(14))s-=1;if(B(15))s+=1;if(touch&&(Math.abs(x)>.3||p.buttons.some(q=>q.pressed))){touch=false;release();chrome(mode==="race");}g||=B(0)||B(7);b||=B(1)||B(6);d||=B(2)||B(5);if(B(4)!==padLook){padLook=!!B(4);lookPad=padLook;}const once=(i,f)=>{const v=B(i);if(v&&!pad[i])f();pad[i]=v;};if(mode==="race"&&!paused)once(3,act.item);once(9,()=>mode==="race"?paused?resumeGame():pauseGame():start());}
  input.steer=Math.max(-1,Math.min(1,s));input.gas=g;input.brake=b;input.drift=d;return input;}
 // ---- on screen -------------------------------------------------------------------------------------------
 const put=(e,v)=>{if(e.textContent!==v)e.textContent=v;};const E=Object.fromEntries(["place","lap","laps","side","order","b","v","vl","c","g","t","tau"].map(n=>[n,r(n)]));let orderKey="";
 function hud(force){const me=race.me,c=race.cOf(me);const beta=Math.abs(me.beta||0),v=Math.abs(me.speed),back=me.speed<-.005;put(E.b,beta.toFixed(beta>.95?3:2));put(E.v,c<10?v.toFixed(2):showC(v));put(E.vl,back?"Reverse":"Speed v");E.vl.classList.toggle("am",back);put(E.c,showC(c));put(E.g,me.gamma.toFixed(me.gamma<9.95?2:1));put(E.t,clock(me.time));put(E.tau,clock(me.tau));
  put(E.place,String(me.place));const{track:T}=race,{START,LAP,sides}=T;put(E.lap,String(Math.min(race.laps,me.lap+1)));put(E.laps,String(race.laps));put(E.side,sides<2?"":mod(me.U-START,LAP)<LAP/2?"First side":"Other side");const key=race.order.map(q=>q.i).join();if(key!==orderKey||force){orderKey=key;E.order.innerHTML=race.order.map(q=>`<li class="${q===me?"me":""}"><i style="background:${COLORS[q.i]}"></i>${q.name}</li>`).join("");}
  const it=$(".item");it.hidden=!me.item||mode!=="race";if(me.item&&it.dataset.i!==me.item+touch){it.dataset.i=me.item+touch;it.innerHTML=touch?`${ITEMS[me.item][2]}<span>${ITEMS[me.item][0]}</span>`:`${ITEMS[me.item][2]}<span>${ITEMS[me.item][0]} [E]<small>${ITEMS[me.item][1]}</small></span>`;}if(demo){caption();if(demo.fly)strip();}
  // how far the drift is charged: grey, blue (short boost), orange (long boost)
  const on=me.drift!==0,q=Math.min(1,me.charge/DRIFT2),hue=me.charge>=DRIFT2?"#ffa21f":me.charge>=DRIFT1?"#4db4ff":"#b9c2c9",bar2=$(".chg"),db=$(".drift");bar2.hidden=!on||touch;if(on&&!touch){bar2.style.color=hue;bar2.firstChild.style.width=q*100+"%";}db.style.setProperty("--q",on?q*360+"deg":"0deg");db.style.setProperty("--h",hue);
  // beta: full at the speed of light
  const w=bar.width,h=bar.height,n=22;barX.clearRect(0,0,w,h);for(let i=0;i<n;i++){const f=(i+.5)/n,a=f<.6?f/.6:(f-.6)/.35,p=f<.6?[90,225,255]:[150,110,255],q=f<.6?[150,110,255]:[255,60,110],m=p.map((x,j)=>Math.round(x+(q[j]-x)*Math.min(1,a))),fill=Math.max(0,Math.min(1,beta*n-i)),x=i*w/n;for(const[o,z]of[[.18,1],[1,fill]]){if(z<=0)continue;barX.globalAlpha=o;barX.fillStyle=`rgb(${m})`;barX.beginPath();const ww=(w/n-4)*z;barX.moveTo(x+6,0);barX.lineTo(x+6+ww,0);barX.lineTo(x+ww,h);barX.lineTo(x,h);barX.fill();}}barX.globalAlpha=1;
  // map: the strip as a figure of eight, one loop for each side, any other track from above
  const X=mapX,W=map.width,H=map.height,at=sides>1?U=>{const a=mod(U,LAP)/LAP*TAU;return[W/2+.46*W*Math.sin(a),H/2-.42*H*Math.sin(2*a)];}:plan(T,W,H);X.clearRect(0,0,W,H);X.lineWidth=sides>1?11:7;X.lineCap=X.lineJoin="round";
  if(sides>1)for(let i=0;i<48;i++){const a=START+i/48*LAP,o=.5-.5*Math.cos(i/48*TAU);X.strokeStyle=`rgb(${45+95*o},${165-75*o},${165+45*o})`;X.beginPath();X.lineTo(...at(a));X.lineTo(...at(a+LAP/96));X.lineTo(...at(a+LAP/48));X.stroke();}
  else{X.strokeStyle="rgb(60,175,150)";X.beginPath();for(const p of at.line)X.lineTo(...p);X.closePath();X.stroke();}
  {const p=at(START);X.fillStyle="#fff";X.fillRect(p[0]-3,p[1]-10,6,20);}for(const q of[...race.order].reverse().sort((a,b)=>(a===me)-(b===me))){const p=at(q.U);X.fillStyle=COLORS[q.i];X.strokeStyle=q===me?"#fff":"#000";X.lineWidth=4;X.beginPath();X.arc(...p,q===me?10:8,0,TAU);X.fill();X.stroke();}}
 const name=i=>race.karts[i]?.name||"";
 function events(){for(const e of race.events){const mine=e.k===0||e.k===undefined;if(mode==="menu")continue;const E2=e.type;
   if(mine||E2==="use"&&e.x==="wave"||demo&&!demo.turn&&/hit|blind|kick/.test(E2))sound?.play(e,{laps:demo?1:race.laps,place:race.me.place});
   if(demo&&(!demo.turn||/^(lap|pad|charge|drift|box|go)$/.test(E2)))continue;
   if(E2==="beep")put(big,String(e.x));else if(E2==="go"){put(big,"Go");later(()=>{if(big.textContent==="Go")big.textContent="";if(mode==="race")note("eng",touch?"Hold Forward to drive. Back brakes, then reverses. Aim for the yellow pads.":"Hold Up or W to drive. Down or S brakes, then reverses. Aim for the yellow pads.",4600);},800);}
   else if(!mine)continue;
   else if(E2==="lap")say(`Lap ${e.x}: ${clock(race.me.lapTau.at(-1))} on your clock, ${clock(race.me.lapT.at(-1))} on the track's`,3600);
   else if(E2==="finish")finish();
   else if(E2==="slow")say(race.me.beta>.35?"Hit by a time dilation wave: light is slower for you, so the others get ahead.":"Hit by a time dilation wave. Light is still so fast that you hardly notice.",3000);
   else if(E2==="absorb")say(race.me.bubble&&race.me.cfLeft>.01?"The warp bubble swallowed a wave.":"The warp bubble took the hit for you.",1800);
   else if(E2==="drift")note("dr","Drifting: steer the other way to hold it, let go when it glows blue or orange.",3400);
   else if(E2==="pad")race.me.beta>.7?note("pad","Pad! Near c your speed hardly grows, but your clock slows down and the road flies past.",4200):note("pad2","Pad! It pushes you well past the top speed of the engine.",3000);
   else if(E2==="charge"&&e.x>1)note("ch","Fully charged: let go of the drift.",1600);
   else if(E2==="box")note("box",`Power-up: ${ITEMS[e.x]?.[0]}. ${touch?"Tap it":"Press E"} to use it.`,2600);
   else if(E2==="use"&&e.x==="bubble")say(race.c<=20?"Warp bubble: light is ten times faster for you. Your clock no longer runs slow, so you gain on everyone.":"Warp bubble: light is ten times faster for you, and the engine gets a push.",race.c<=20?4600:3000);
   else if(E2==="use"&&e.x==="wave")say("The wave spreads at the speed of light.",2200);
   else if(E2==="hit")say(e.x.by===0?"Hit by your own power-up.":({rock:`Hit by ${name(e.x.by)}'s asteroid.`,hole:`${name(e.x.by)}'s black hole pulled you apart. Mama mia!`,anti:`You ran into the anti-${name(e.x.by)}.`})[e.x.what],2600);
   else if(E2==="score")say(({rock:`Your asteroid hit ${name(e.x.k)}.`,hole:`Your black hole got ${name(e.x.k)}.`,photon:`Your photon dazzled ${name(e.x.k)}.`,anti:`Your anti-self ran into ${name(e.x.k)}.`})[e.x.what],2200);
   else if(E2==="blind")say(`A photon from ${name(e.x)} dazzles you.`,2200);
   else if(E2==="cat")say("An angry cat was in the box.",2200);
   else if(E2==="heat")say(`${name(e.x)} heats you up: you are pushed around at random.`,3000);
   else if(E2==="first")say("You are in first place, so there is nobody to heat up.",2200);
   else if(E2==="worm")say(e.x>0?"Through the wormhole: 80 m further on.":"Back through the wormhole.",1800);
   else if(E2==="use"&&e.x==="super")say(race.superT>race.t?"Superposition: each box is now a gift and an angry cat.":"You looked: the boxes are gifts again.",2600);
   else if(E2==="use"&&e.x==="worm")note("wormuse","A wormhole opens 20 m ahead. Drive in and come out 80 m further on.",3000);
   else if(E2==="use"&&e.x==="anti")note("antiuse","Your anti-self drives the other way. Look back to see it.",2600);
   else if(E2==="use"&&/rock|hole|photon/.test(e.x))note("throw","Look back while you use it to send it backwards.",2600);}
  race.events.length=0;}
 // the outline of a track seen from above, turned so that it fills the map
 let planOf=null,planAt=null;function plan(T,W,H){if(planOf===T)return planAt;planOf=T;const n=400,P=[];for(let i=0;i<n;i++){const p=T.frame(T.START+i/n*T.LAP,0,0).p;P.push([p[0],p[2]]);}
  const box=k=>[Math.min(...P.map(p=>p[k])),Math.max(...P.map(p=>p[k]))],a=box(0),b=box(1),turn=b[1]-b[0]>a[1]-a[0],[x,y]=turn?[b,a]:[a,b],s=Math.min((W-26)/(x[1]-x[0]),(H-26)/(y[1]-y[0])),put=p=>{const[u,v]=turn?[p[1],-p[0]]:p,m=turn?-(y[0]+y[1])/2:(y[0]+y[1])/2;return[W/2+(u-(x[0]+x[1])/2)*s,H/2+(v-m)*s];};
  planAt=U=>{const p=T.frame(U,0,0).p;return put([p[0],p[2]]);};planAt.line=P.map(put);return planAt;}
 let half=-1;function sides(){if(race.track.sides<2)return;const h=Math.floor((race.me.U-race.track.START)/race.track.LAP*2);if(h!==half){half=h;if(h===1&&mode==="race")note("half","Half a lap: this is the start line again, from underneath. You never crossed an edge.",4600);}}
 // Sharpness follows the speed of the computer: fewer pixels when it is slow, but only if that helps, and back up when it is fast again.
 const Q={ema:16,slow:0,fast:0,wait:0,from:0,was:0,cap:1,stop:false};
 const quality=q=>{view.quality=q;size();},fresh=()=>{Object.assign(Q,{ema:16,slow:0,fast:0,wait:0,from:0,cap:1,stop:false});if(view.quality!==1)quality(1);};
 function pace(raw){if(raw>=200)return;Q.ema+=(raw-Q.ema)*.05;
  if(Q.wait>0){Q.wait-=raw;if(Q.wait<=0&&Q.from){if(Q.ema>Q.was*.92){Q.stop=true;quality(Q.from);}Q.from=0;Q.slow=0;}return;}   // no faster with fewer pixels, so the pixels are not to blame
  Q.slow=Q.ema>21?Q.slow+raw:Math.max(0,Q.slow-raw);Q.fast=Q.ema<18?Q.fast+raw:0;
  if(Q.slow>1500&&view.quality>.5&&!Q.stop){Q.from=view.quality;Q.was=Q.ema;Q.wait=1500;if(Q.up)Q.cap=Q.from*.9;Q.up=false;quality(Math.max(.5,view.quality*.8));}
  else if(Q.fast>5000&&view.quality*1.25<=Q.cap+.01){Q.fast=0;Q.up=true;quality(Math.min(1,view.quality*1.25));}}
 // the sound follows the speed on the kart's clock: 24 at the top speed of the engine, more with a boost
 const revs=k=>{const v=topSpeed(race.c,race.scale),w=v/Math.sqrt(1-(v/race.c)**2);return 24*Math.min(2.4,(Math.abs(k.w)/w)**.8);};
 // the other karts as you hear them: how far, on which side, how fast
 const near=()=>{const me=race.me,L=race.track.LAP;return race.karts.filter(q=>q!==me).map(q=>{const a=(mod(q.U-me.U+L/2,L)-L/2)*race.M,b=(q.v-me.v)*race.M,d=Math.hypot(a,b);return{d,x:b/(d+3)*(view.back?-1:1),w:revs(q)};});};
 function advance(dt,controls){if(mode==="menu")race.step(dt*Math.max(1.4,25/race.c));   // nobody drives: the track's clock, faster where light is slow
 else if(demo){if(!demo.turn)turnBy((controls.steer||0)*dt*1.5,((keys.has("gas")?1:0)-(keys.has("brake")?1:0))*dt*1.1);demo.step(dt,controls);if(demo.over){events();return play(demo.id,true);}}
 else race.step(dt,mode==="done"?{}:controls);events();if(mode!=="menu"){sides();if(mode==="race"&&race.me.grip<.68&&!race.me.air)note("grass","Grass is slow. Steer back to the road.",2600);const me=race.me;$(".blind").style.opacity=mode==="race"?Math.min(1,me.blind/4)*(calmQ.matches?.5:.74):0;sound?.engine(revs(me),me.fire,me.drift!==0,mode==="race"||(doneT+=dt)<1.5,me.air,near());}}
 function loop(now){if(dead)return;raf=requestAnimationFrame(loop);const raw=last?now-last:16;last=now;const dt=Math.min(.05,raw/1000);if(held)return;const inp=read();if(paused)return;
  advance(dt,inp);if(dead)return;draw(dt);hudT-=dt;if(mode==="race"&&hudT<=0){hudT=.066;hud();}
  if(mode==="done"&&!panel.hidden){hudT-=dt;if(hudT<=0){hudT=.5;const b=panel.querySelector("tbody");if(b)b.innerHTML=table();}}
  pace(raw);}
 canvas.addEventListener("webglcontextlost",e=>{e.preventDefault();if(!dead)say("The graphics stopped. Go back to the lab and come in again.",60000);},sig);
 const api={get state(){return{mode,paused,race,phase:race.phase,t:race.t,lap:race.me.lap,place:race.me.place,speed:race.me.speed,beta:race.me.beta,gamma:race.me.gamma,tau:race.me.tau,time:race.me.time,c:race.c,C:race.C,scale:race.scale,ready:loadedAll,quality:view.quality,touch,audio:sound?.c?.state,info:view.gl.info};},view,keep,start,menu,demos,play,get demo(){return demo;},
  /** One frame of the given length in ms, for testing how the sharpness follows the speed. */
  pace,
  step(dt=1/60,controls=read()){advance(dt,controls);},render(dt=0){draw(dt);if(mode==="race")hud(true);}};
 globalThis.kart=api;
 menu();ro=new ResizeObserver(()=>{if(!dead)size();});ro.observe(k);size();raf=requestAnimationFrame(loop);
 view.load(ac.signal,()=>{ready++;loading();}).then(()=>{if(dead)return;loadedAll=true;preload();view.setDrivers(race);draw(0);loading();}).catch(e=>{if(!dead&&e.name!=="AbortError"){console.error(e);say("The karts could not be loaded. Please reload the page.",9000);}});
 return{destroy,pause(){pauseGame();held=true;sync();},resume(){held=false;last=0;sync();}};
}
