import {THREE,GREEN,AMBER,PALE,VIOLET,basic,css,calm,openInfo} from "../engine.js";
import {ROOMS,link} from "./list.js";
import {bar,BAR} from "./bar.js";
const place=i=>({x:i%2?5.9:-5.9,z:.5-6.2*Math.floor(i/2),s:i%2?1:-1});
const curve=(f,n=60)=>new THREE.BufferGeometry().setFromPoints([...Array(n)].map((_,i)=>{const u=i/(n-1)*2-1;return new THREE.Vector3(u*.7,f(u),0);}));
const well=u=>2.2*u**4-1.8*u*u+.2;
// A small moving emblem beside each door.
const emblem={
 inflation(g){const o=[];for(let i=0;i<25;i++){const m=new THREE.Mesh(new THREE.SphereGeometry(.055,8,6),basic(i%3?GREEN:AMBER));m.position.set((i%5-2)*.26,0,(Math.floor(i/5)-2)*.26);g.add(m);o.push(m);}return t=>o.forEach((m,i)=>m.position.y=.28*Math.sin(t*.7+i*2.4)*Math.cos(t*.43+i));},
 dimers(g){for(const s of[-1,1]){const m=new THREE.Mesh(new THREE.CylinderGeometry(.27,.27,.75,14,1,true),basic(s<0?GREEN:AMBER,{wireframe:true}));m.position.x=s*.33;g.add(m);const c=new THREE.Mesh(new THREE.SphereGeometry(.09,10,8),basic(PALE));c.position.x=s*.33;g.add(c);}return t=>g.children.forEach((c,i)=>{if(i%2)c.scale.setScalar(1+.6*Math.sin(t*2+(i>1?Math.PI:0)));});},
 lockdown(g){g.add(new THREE.Line(curve(u=>well(u)+.25*u),new THREE.LineBasicMaterial({color:GREEN})));const b=new THREE.Mesh(new THREE.BoxGeometry(.05,.75,.05),basic(AMBER));b.position.y=.55;g.add(b);return()=>{};},
 paths(g){for(let i=0;i<14;i++){const a=i===6;g.add(new THREE.Line(curve(u=>a?.42*Math.tanh(4*u)+.03*Math.sin(19*u):-.42+.1*Math.sin(9*u+i*1.7)*Math.cos(5*u+i)),new THREE.LineBasicMaterial({color:a?AMBER:0x1f8a4a})));}return()=>{};},
 circuit(g){for(let i=0;i<4;i++){const l=new THREE.Mesh(new THREE.BoxGeometry(1.4,.015,.015),basic(GREEN));l.position.y=.4-i*.26;g.add(l);const b=new THREE.Mesh(new THREE.BoxGeometry(.17,.17,.17),basic(i%2?AMBER:PALE));b.position.set(-.45+i*.3,.4-i*.26,0);g.add(b);}return()=>{};},
 sound(g){const o=[];for(let i=0;i<16;i++){const m=new THREE.Mesh(new THREE.BoxGeometry(.13,1,.13),basic(i%5?VIOLET:GREEN));m.position.set((i%4-1.5)*.24,0,(Math.floor(i/4)-1.5)*.24);g.add(m);o.push(m);}return t=>o.forEach((m,i)=>{const h=i%5?.12+.25*Math.abs(Math.sin(t*1.3+i)):.65;m.scale.y=h;m.position.y=h/2-.4;});},
 tunnelling(g){g.add(new THREE.Line(curve(well),new THREE.LineBasicMaterial({color:GREEN})));const b=new THREE.Mesh(new THREE.SphereGeometry(.09,12,8),basic(AMBER));g.add(b);return t=>{const u=.64*Math.tanh(3*Math.sin(t*.8));b.position.set(u*.7,well(u)+.09,0);};},
 jumps(g){g.add(new THREE.Line(curve(u=>.3+.14*Math.round(2.6*Math.sin(5*u)),160),new THREE.LineBasicMaterial({color:GREEN})),new THREE.Line(curve(u=>-.25+.1*Math.sin(5*u)+.06*Math.sin(23*u+2)+.04*Math.sin(51*u),160),new THREE.LineBasicMaterial({color:AMBER})));return()=>{};}};
export default {name:"Entrance hall",label:"Eight papers you can walk through",hint:"Walk with W A S D or the arrow keys. On a phone, drag on the left. Step through a door to enter.",start:{z:7.4,x:0,yaw:0,pitch:-.03},tour:false,
 atBar:{x:BAR.x+Math.sin(BAR.ry)*1.5,z:BAR.z+Math.cos(BAR.ry)*1.5,yaw:BAR.ry,pitch:-.16},
 atKart:{x:0,z:-22.6,yaw:Math.PI,pitch:-.03},
 beside(i){const p=place(i);return{x:p.x*(i===1?.62:.42),z:p.z,yaw:p.s*Math.PI/2,pitch:-.03};},
 info:`<h2 id="ih" tabindex="-1" autofocus>Papers you can walk through</h2><p>Each door leads to one of Robson Christie's papers, rebuilt as a room. Turn the dials, walk up to the amber question marks, and click the wall panels for the equations, papers and code.</p>
 <ul class="rooms">${ROOMS.map(r=>`<li><a href="#${r.id}">${r.name}<span>${r.line} (${r.year})</span></a></li>`).join("")}<li><a href="#bar">Have a drink with Rob<span>The table by the entrance. Ask him about the papers.</span></a></li><li><a href="#kart">Minkowski Kart<span>Race on a Möbius strip or Nürburgring GP, where light is slow. The door on the back wall.</span></a></li></ul>
 <h3>Getting around</h3><p>Computer: W A S D or arrow keys to walk, drag to look, F to open a nearby marker.<br>Phone: drag on the left half to walk and on the right half to look.</p>
 <h3>What is real here</h3><ul><li><b>Live simulation</b>: the paper's equations are being solved in your browser now.</li><li><b>Replayed data</b>: numbers measured or calculated earlier, played back.</li></ul>
 <p>${link("https://robsonchristie.com","robsonchristie.com")}</p>`,
 build(c){c.hall({w:6,z0:-26,z1:9,h:6.4,rib:6.2});const up=[];
  ROOMS.forEach((r,i)=>{const p=place(i);c.door(p.x,p.z,-p.s*Math.PI/2,r.name,r.id,{tw:5.9,th:1,size:40,sub:`${r.year} · ${r.short==="Cosmic Lockdown"?"Live simulation":r.id==="dimers"||r.id==="circuit"?"Live and replayed data":"Live simulation"}`,color:i%2?AMBER:GREEN,ty:3.95});
   const g=new THREE.Group();c.add(g,null,p.x-p.s*.75,1.75,p.z-2.15);g.rotation.y=-p.s*Math.PI/2;up.push([g,emblem[r.id](g)]);});
  const m=c.text(4.2,4.4,[["The lab",96,css.g],["Papers you can walk through. Pick a door.",42],["Amber question marks explain what you are looking at. Click any wall panel for the paper itself.",36,css.d],["Click here for a list of all rooms.",36,css.a]],-3.6,2.9,-25.8);c.click(m,openInfo);
  // the kart game: a door in the back wall under a turning one-sided strip
  c.door(0,-25.6,0,"Minkowski Kart","kart",{tw:4.6,th:1,size:46,sub:"Two tracks to race",color:VIOLET,ty:3.85});
  const kp=c.text(4.2,4.4,[["Race near the speed of light",62,css.v],["Race on a Möbius strip, where you end up on the other side of the road, or on Nürburgring GP.",42],["Light moves at only 5 metres per second, so your clock runs slower than the track’s.",36,css.d],["Click to race.",36,css.a]],3.6,2.9,-25.8);c.click(kp,()=>{location.hash="kart";});
  const N=96,sp=[],si=[];for(let i=0;i<=N;i++){const a=i/N*2*Math.PI;for(const v of[-.2,.2]){const r=.62+v*Math.cos(a/2);sp.push(r*Math.cos(a),v*Math.sin(a/2),r*Math.sin(a));}if(i<N){const k=2*i;si.push(k,k+1,k+2,k+1,k+3,k+2);}}
  const sg=new THREE.BufferGeometry();sg.setAttribute("position",new THREE.Float32BufferAttribute(sp,3));sg.setIndex(si);const lines=new THREE.BufferGeometry(),li=[];lines.setAttribute("position",sg.attributes.position);for(let i=0;i<N;i++){const k=2*i;li.push(k,k+2,k+1,k+3);if(i%4===0)li.push(k,k+1);}lines.setIndex(li);const strip=new THREE.Group();c.add(strip,null,0,5.35,-25);strip.rotation.x=1.05;strip.scale.setScalar(1.15);const turning=new THREE.Group();strip.add(turning);turning.add(new THREE.Mesh(sg,basic(VIOLET,{transparent:true,opacity:.35,side:THREE.DoubleSide,depthWrite:false})),new THREE.LineSegments(lines,new THREE.LineBasicMaterial({color:VIOLET})));
  const dot=new THREE.Mesh(new THREE.SphereGeometry(.07,12,8),basic(AMBER));turning.add(dot);
  up.push([null,t=>{turning.rotation.y=.25*t;const a=.9*t,h=a/2;dot.position.set(.62*Math.cos(a)-.08*Math.sin(h)*Math.cos(a),.08*Math.cos(h),.62*Math.sin(a)-.08*Math.sin(h)*Math.sin(a));}]);
  const beer=bar(c);return(dt,t,me)=>{beer(dt,t,me);if(calm)t=1.3;for(const[g,f]of up)f(t);};}};
