// Minkowski Kart, light browser version. Copyright (C) 2026 Robson Christie.
// SPDX-License-Identifier: GPL-3.0-or-later. See LICENSE.txt and COPYING.
// The power-ups, after src/items/*.cpp, attachment.cpp and data/powerup.xml of the full game. No drawing in here.
// Speeds there are divided by the race's scale, like all others (see sim.js). What is thrown adds its speed to that of the kart
// by the relativistic rule, so that nothing passes c; in the full game rocks can. A photon always moves at c.
import{mod}from"./track.js";
const TAU=2*Math.PI,clamp=(x,a,b)=>x<a?a:x>b?b:x;
export const POWERS=["bubble","rock","hole","rocket","photon","super","anti","worm","wave","heat"];
// How often each comes out of a box, from the first place to the last (powerup.xml, "single")
const WEIGHTS=[[171,0,171,101,121,54,272,0,0,0],[163,102,153,117,112,49,127,0,12,70],[143,122,112,117,102,49,97,41,41,81],[122,123,82,92,87,49,82,92,80,96],[113,113,56,87,72,41,61,123,113,121]];
export function choose(place,karts,rand){const row=WEIGHTS[karts>1?Math.round((place-1)*4/(karts-1)):0];let q=rand()*row.reduce((a,b)=>a+b);for(let i=0;i<row.length;i++)if((q-=row[i])<0)return POWERS[i];return"rocket";}
export const STUN=1.5,GUARD=5.5,HEAT=10,BLIND=4.5,ANTI=10,RADIUS=3.5,BLAST=12,PULL={add:7,time:2,fade:2.5,force:300,gain:3.5};
const REACH={rock:90,hole:30,photon:30},PATH={rock:220,hole:240,photon:200},LEN=512,STILL={},OFF=q=>{q.left=-9;q.level=0;};
/** Metres along the road from U to W, by the shorter way round. */
const along=(r,U,W)=>{const L=r.track.LAP;let x=mod(W-U,L);if(x>L/2)x-=L;return x*r.M;};
/** The nearest kart ahead (dir 1) or behind (-1): {k, x} with x metres away. */
export function nearest(r,U,dir,not,most=1e9){let best=null;for(const k of r.karts){if(k.i===not||k.done)continue;const x=along(r,U,k.U)*dir;if(x>-1&&x<most&&(!best||x<best.x))best={k,x};}return best;}
export const gauss=rand=>Math.sqrt(-2*Math.log(1-rand()))*Math.cos(TAU*rand());
export const addBeta=(a,b)=>(a+b)/(1+a*b);
/** Speed of a throw as seen from the kart that throws, as a part of c. v: the kart's speed (shown m/s). */
export function throwBeta(kind,v,c,scale){if(kind==="photon")return 1;const s=Math.abs(v)*scale;return kind==="rock"?Math.min(.9,Math.max(16+50/23*s-s,16)/scale/c):Math.min(.9,(2*Math.max(s+4,16)-s)/scale/c);}
/** What was thrown keeps a record of its way like a kart does, so that it can be seen late. */
function thing(r,kind,k,dir,U,v,b){const g=r.track.ground(U,v),o={kind,by:k.i,d:k.d,dir,U,v,h:g+.9,b,sp:b*r.c,psi:dir<0?Math.PI:0,path:0,t0:r.t,dead:0,slip:0,steer:0,drift:0,fire:0,cf:1,air:false,vh:0,seg:0,lift:0,spin:0,len:LEN,hist:new Float64Array(LEN*r.HN),hn:0,ht:-1,seed:r.rand()*99};r.remember(o,true);r.things.push(o);return o;}
const pull=(r,k,time=PULL.time)=>r.boost(k,"zip",{...PULL,time,add:Math.max(PULL.add,k.zip.add*k.zip.level)});   // never less than the boost it has
const place3=(r,o)=>r.track.frame(o.U,o.v,o.h).p.slice();
const blast=(r,kind,o,k)=>r.blasts.push({kind,p:place3(r,o),n:r.track.frame(o.U,o.v,0).n.slice(),t:r.track.frame(o.U,o.v,0).t.slice(),t0:r.t,by:o.by,k:k?.i,age:0});
export function pop(r,k){if(k.bubble)k.cfLeft=Math.min(k.cfLeft,1e-6);r.say("absorb",k);}
/** A kart is thrown up and stops. A warp bubble takes one hit; after a hit a kart is safe for a while. */
export function hit(r,k,by,what){if(k.done||k.guard>0||k.stun>0)return false;if(k.bubble){pop(r,k);k.guard=1;return false;}
 k.stun=STUN;k.guard=STUN+GUARD;k.torn=what==="hole";k.heat=k.cat=k.blind=0;k.drift=k.charge=0;for(const q of[k.zip,k.skid,k.nit])OFF(q);{const m=Math.min(r.fast,r.cOf(k)*.84);r.setV(k,clamp(k.speed,-m,m));}r.say("hit",k,{what,by});if(by!==k.i)r.say("score",r.karts[by],{what,k:k.i});return true;}
export function use(r,k,it,back){const T=r.track,M=r.M,dir=back?-1:1;
 if(it==="rock"||it==="hole"||it==="photon"){const b=addBeta(k.speed/r.c,dir*throwBeta(it,k.speed,r.c,r.scale)*(it==="photon"?1-1e-9:1));
  // a photon for which there is nobody takes hold of the road ahead
  if(it==="photon"&&!back&&!nearest(r,k.U,1,k.i,REACH.photon)){const o=thing(r,it,k,dir,k.U+1.6/M,k.v,b);o.max=10;return true;}
  thing(r,it,k,dir,k.U+dir*1.7/M,k.v,it==="photon"?dir:b);return true;}
 if(it==="super"){r.superT=r.superT>r.t?0:r.t+Math.max(5,(r.superM||110)/r.fast);return true;}
 if(it==="anti"){thing(r,it,k,-1,k.U-2.4/M,k.v,0);blast(r,"pair",k);return true;}
 if(it==="worm"){const V=T.HALF-3,v=clamp(k.v,-V,V),a={U:k.U+20/M,v},b={U:k.U+100/M,v:clamp(v,-1,1)};for(const m of[a,b])m.f=(({p,n,t,s})=>({p:p.slice(),n:n.slice(),t:t.slice(),s:s.slice()}))(T.frame(m.U,m.v,T.ground(m.U,m.v)+1.5));r.worms.push({a,b,t0:r.t,t1:r.t+5+(r.wormM||130)/r.fast,by:k.i});return true;}
 if(it==="heat"){const q=r.order.find(q=>!q.done);if(!q||q===k){r.say("first",k);return false;}if(q.bubble){pop(r,q);return true;}if(q.guard>0||q.stun>0)return true;q.heat=HEAT;q.kick=.4;r.say("heat",q,k.i);return true;}
 return false;}
export function cat(r,k){if(k.bubble){pop(r,k);return;}k.cat=3;for(const q of[k.zip,k.skid,k.nit])OFF(q);r.setV(k,k.speed*.1);r.say("cat",k);}
/** What a kart suffers from, on its own clock. Returns the controls it still has. */
export function suffer(r,k,d,inp){k.guard=Math.max(0,k.guard-d);k.blind=Math.max(0,k.blind-d);k.cat=Math.max(0,k.cat-d);
 if(k.heat>0){k.heat=Math.max(0,k.heat-d);k.kick-=d;if(k.kick<=0){k.kick+=1;const g=()=>gauss(r.rand),w=k.w*Math.exp(-.22*Math.abs(g()))+g()*2.6/r.scale;r.setV(k,w/Math.sqrt(1+(w/k.cl)**2));k.psi=clamp(k.psi+clamp(g()*.3,-.6,.6),-.95,.95);const E=r.track.edge?r.track.edge(k.U,k.v):r.track.EDGE;k.v=clamp(k.v+clamp(g()*.35,-.8,.8),-E,E);r.say("kick",k);}}
 if(k.stun>0){k.stun=Math.max(0,k.stun-d);const x=1-k.stun/STUN;k.lift=k.torn?.5*Math.sin(Math.PI*x):2.6*Math.sin(Math.PI*x);k.spin=k.torn?0:TAU*2*x*x*(3-2*x);const w=k.w*Math.exp(-d*6);r.setV(k,w/Math.sqrt(1+(w/k.cl)**2));if(!k.stun){k.lift=k.spin=0;k.torn=false;}return STILL;}
 return inp;}
export function step(r,dt){const T=r.track,M=r.M;
 for(const o of r.things){if(o.dead)continue;const E=T.edge?T.edge(o.U,o.v):T.EDGE,own=r.karts[o.by];let ends=false,got=null;
  if(o.kind==="anti"){o.sp=-Math.abs(own.speed);const y=own.psi+own.slip;o.v=clamp(o.v+Math.abs(own.speed)*Math.sin(own.psi)*dt,-E,E);o.U+=o.sp*Math.cos(own.psi)*dt/T.metric(o.U,o.v).e;o.psi=Math.PI-y;o.steer=-own.steer;o.h=T.ground(o.U,o.v);o.path+=dt/own.gamma;ends=o.path>ANTI;}
  else{o.sp=o.b*r.c;o.path+=Math.abs(o.sp)*dt;const q=nearest(r,o.U,o.dir,o.by,REACH[o.kind]),l=Math.max(Math.abs(o.sp),r.c*.3)*.4*dt;if(q)o.v+=clamp(q.k.v-o.v,-l,l);o.v=clamp(o.v,-E,E);o.U+=o.sp*dt/T.metric(o.U,o.v).e;const g=T.ground(o.U,o.v);
   o.h=g+(o.kind==="rock"?.75+1.7*Math.abs(Math.sin(o.path*.16+.35))*Math.exp(-o.path/45):o.kind==="hole"?1.05:.8);ends=o.path>(o.max||PATH[o.kind])||r.t-o.t0>(o.max||PATH[o.kind])*1.3/r.c||o.kind==="photon"&&Math.abs(along(r,own.U,o.U))>50;}
  for(const k of r.karts){if(k.i===o.by||k.done)continue;const x=along(r,o.U,k.U);if(Math.abs(x)<2+Math.abs(o.sp-k.speed)*dt&&Math.abs(k.v-o.v)<1.8&&Math.abs(k.h-o.h)<2.6&&!(k.stun>0)){got=k;break;}}
  if(got||ends)o.dead=r.t;
  if(got||ends&&o.kind==="rock"){
   if(o.kind==="rock"){blast(r,"rock",o,got);r.say("boom",null,o.kind);for(const k of r.karts)if(k.i!==o.by&&Math.hypot(along(r,o.U,k.U),k.v-o.v)<BLAST)hit(r,k,o.by,"rock");}
   else if(o.kind==="photon"){if(got.bubble)pop(r,got);else{got.blind=Math.max(got.blind,BLIND);r.say("blind",got,o.by);r.say("score",own,{what:"photon",k:got.i});
     if(o.dir>0){r.setV(got,got.speed*.8);pull(r,own);r.bands.push({a:o.by,b:got.i,t0:r.t,age:0});}}}
   else{blast(r,o.kind,o,got);r.say("boom",null,o.kind);hit(r,got,o.by,o.kind);}}
  else if(ends&&o.max){pull(r,own,1);r.bands.push({a:o.by,b:-1,p:place3(r,o),t0:r.t,age:0});}
  r.remember(o,!!o.dead);}
 // through a wormhole: into the near mouth going forward, into the far one going back
 for(const w of r.worms){if(r.t>w.t1)continue;for(const[m,o,s]of[[w.a,w.b,1],[w.b,w.a,-1]])for(const k of r.karts){if(k.done||k.pU===undefined||(k.w<0?-1:1)!==s||Math.abs(k.v-m.v)>RADIUS||k.h>4)continue;const x=along(r,m.U,k.U)*s,x0=x-(k.U-k.pU)*M*s;
   if(x>=0&&x0<0&&x<6){k.U+=o.U-m.U+s*4.6/M;k.v+=o.v-m.v;k.leap=(k.leap||0)+along(r,m.U,o.U);const E=T.edge?T.edge(k.U,k.v):T.EDGE;k.v=clamp(k.v,-E,E);k.h=T.ground(k.U,k.v);k.air=false;k.vh=0;k.seg++;r.remember(k,true);r.say("worm",k,s);}}}
 for(const k of r.karts)k.pU=k.U;
 // things stay until the light of their end has passed everybody
 const old=t=>r.t-t>130/r.c+3;if(r.things.length)r.things=r.things.filter(o=>!o.dead||!old(o.dead));if(r.worms.length)r.worms=r.worms.filter(w=>!old(w.t1));if(r.blasts.length)r.blasts=r.blasts.filter(b=>!old(b.t0+3*r.me.gamma));if(r.bands.length)r.bands=r.bands.filter(b=>r.t-b.t0<1.2*Math.max(1,r.karts[b.a].gamma));}
/** Would a computer driver use its power-up now? null: wait; otherwise {back}. waited: seconds since it was ready. */
export function ready(r,k,waited){const it=k.item,front=nearest(r,k.U,1,k.i),behind=nearest(r,k.U,-1,k.i),f=front?front.x:1e9,b=behind?behind.x:1e9,go={back:false};
 if(it==="rocket"||it==="bubble"||it==="super")return go;
 if(r.t-r.t0<10*(r.hasPlayer?r.me.gamma:1))return null;
 if(it==="wave")return r.karts.some(q=>q!==k&&!q.done&&Math.abs(q.U-k.U)*r.M<55)?go:null;
 if(it==="rock"||it==="hole"||it==="photon"){const m=it==="rock"?35:24;return f<m&&f<=b?go:b<m*.6?{back:true}:f<m||waited>12?go:null;}
 if(it==="anti")return b<14||waited>12?go:null;
 if(it==="worm")return go;
 if(it==="heat"){const q=r.order.find(q=>!q.done);return q&&q!==k&&!q.heat&&!(q.guard>0)?go:null;}
 return go;}
