// Chooses the room from the address (#inflation, #tunnelling, ...) and adds the doors every room shares.
import {enter,rest,onDoor,snapshot,debug,$} from "./engine.js";
import {ROOMS} from "./rooms/list.js";
import entrance from "./rooms/entrance.js";
const load={inflation:()=>import("./rooms/inflation.js"),dimers:()=>import("./rooms/dimers.js"),lockdown:()=>import("./rooms/lockdown.js"),paths:()=>import("./rooms/paths.js"),circuit:()=>import("./rooms/circuit.js"),sound:()=>import("./rooms/sound.js"),tunnelling:()=>import("./rooms/tunnelling.js"),jumps:()=>import("./rooms/jumps.js")};
let from=null,now=null,turn=0,game=null;
const wanted=()=>{const h=location.hash.slice(1);return load[h]||h==="bar"||h==="kart"?h:"entrance";};
// The kart game is a page of its own: the lab room closes, the game fills the window, and leaving it comes back to its door.
const page=v=>{for(const e of document.body.children)if(e.id!=="kart")e.inert=v;};
function closeGame(){if(!game)return;game.g?.destroy();game.el.remove();game=null;page(false);}
async function race(t){rest("Minkowski Kart");const el=document.createElement("div"),me=game={el,g:null};el.id="kart";el.style.cssText="position:fixed;inset:0;z-index:20;background:#000600;color:#39ff88";const p=document.createElement("p");p.style.cssText="padding:20px;margin:0";p.textContent="Minkowski Kart is starting…";el.append(p);document.body.append(el);page(true);
 try{const g=await(await import("../kart/game.js")).mount(el,{onExit(){location.hash="entrance";}});if(game!==me){g.destroy();return;}me.g=g;p.remove();}
 catch(e){console.error(e);if(game===me){p.textContent="The game could not start in this browser. ";const a=document.createElement("a");a.href="#entrance";a.textContent="Back to the lab";a.style.color="inherit";p.append(a);}}}
async function open(id,data){const t=++turn;if(id===now&&!data)return;closeGame();if(id==="kart"){from=now;now=id;return race(t);}$("state").textContent="Opening…";let def=entrance;
 if(load[id])try{def=(await load[id]()).default;}catch(e){console.error(e);$("state").textContent="This room could not be loaded. Check the connection and try again.";return;}
 if(t!==turn)return;from=now;now=id;
 if(!load[id]){const r=ROOMS.findIndex(r=>r.id===from);enter({...def,start:id==="bar"?def.atBar:from==="kart"?def.atKart:r<0?def.start:def.beside(r)},data);return;}
 const i=ROOMS.findIndex(r=>r.id===id),next=ROOMS[(i+1)%ROOMS.length],build=def.build;
 enter({...def,build(c){const u=build(c),e=def.exit||{};const B=c.bounds;c.door(e.bx??0,B.z1+.5,Math.PI,"Entrance hall","entrance",{color:0xeafff2});c.door(e.x??6.2,B.z0-.6,0,"Next: "+next.short,next.id,{tw:4.4,size:34,color:0xeafff2});return u;}},data);}
onDoor(id=>{location.hash=id;});
addEventListener("hashchange",()=>open(wanted()));
const hot=window.claude?.hot,boot=d=>open(wanted(),d?.id===wanted()?d:undefined);
hot?.snapshot?.(()=>({id:now,...snapshot()}));hot?.ready?hot.ready(boot):boot(hot?.data);
window.lab=debug;
