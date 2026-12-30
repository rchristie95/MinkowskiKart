// The conversation panel: Rob's line, and numbered replies to choose from. It knows nothing about the 3D room; bar.js moves the camera and holds the visitor still.
// The conversation is a tree (rooms/talk-script.js). An answer opens its own branch; when that branch is used up, the talk drops back to where it forked.
import {HELLO,AGAIN,WHICH,LAST,BYE,PITCH,GENERAL,PAPERS} from "./rooms/talk-script.js";
import {ROOMS} from "./rooms/list.js";
const box=document.getElementById("talk"),line=document.getElementById("talkline"),list=document.getElementById("replies");
const asked=new Set(),seen=new Set();let tech=null,on=null,last=null;
const paper=id=>PAPERS.find(p=>p.id===id),room=id=>ROOMS.find(r=>r.id===id).name;
const offered=qs=>(qs||[]).filter(q=>(!q.tech||tech)&&(!q.met||seen.has(q.met)));
// used up: asked, and nothing new behind it. Of the replies to one of Rob's own questions, one is enough.
const done=q=>{if(!asked.has(q))return false;const o=offered(q.then);return q.pose?o.some(done):o.every(done);};
function show(text,replies,wide=false){line.textContent=text;list.textContent="";list.classList.toggle("two",wide);on.spoke();
 replies.forEach((r,i)=>{const li=document.createElement("li"),b=document.createElement(r.href?"a":"button");if(r.href){b.href=r.href;b.target="_blank";b.rel="noopener";}else b.onclick=r.f;
  if(r.old)b.className="old";const n=document.createElement("span");n.className="n";n.textContent=i+1;n.setAttribute("aria-hidden","true");b.append(n,document.createTextNode(r.t));if(r.old){const s=document.createElement("span");s.className="sr";s.textContent=" (already covered)";b.append(s);}li.append(b);list.append(li);});
 list.scrollTop=0;(list.querySelector("button:not(.old)")||list.querySelector("button"))?.focus({preventScroll:true});}
// say the parts of an answer one at a time, then go on with the last one still on screen
function say(parts,then,i=0){if(i<parts.length-1)show(parts[i],[{t:"Go on.",f:()=>say(parts,then,i+1)}]);else then(parts[i]);}
const visit=(id,t=room(id))=>({t,f(){end();location.hash=id;}});
// A place in the conversation: a set of questions, the way back up, and other replies. Calling it shows Rob's last line with what can be said there, or drops back up when it is used up; enter() shows it regardless, so asking again reopens a branch.
function level(qs,up,name,extra=()=>[],before=[]){const enter=t=>{const o=offered(qs());last={here,name};show(t,[...before,...o.map(q=>ask(q,here,name)),...extra(),...(up?[{t:name?`Back to ${name}.`:"Back to the other questions.",f:()=>(up.top||up)(AGAIN)}]:[])]);};const here=t=>up&&offered(qs()).every(done)?up(t):enter(t);here.top=up?.top||(up?up:null);here.enter=enter;return here;}
function ask(q,here,name){return{t:q.q,old:done(q),f(){asked.add(q);say(q.a,t=>{const branch=offered(q.then);
  if(q.pose)return show(t,branch.map(r=>ask(r,here,name)));
  if(q.to){const p=paper(q.to);return show(t,[{t:`Let's talk about ${p.short}.`,f:()=>open(p)},{t:"Let's stay with this first.",f:()=>here(AGAIN)}]);}
  if(q.go)return level(()=>q.then||[],null,name,()=>[...q.go.map(id=>visit(id,q.go.length>1?`Take me to ${room(id)}.`:"Take me there.")),{t:"Something else.",f:()=>here(AGAIN)}])(t);
  if(branch.length)return level(()=>q.then,here,name).enter(t);here(t);});}};}
const root=level(()=>GENERAL,null,"",()=>[{t:tech?"Can you keep it simpler?":"You can be more technical.",f(){tech=!tech;root(tech?PITCH.up:PITCH.down);}},{t:"That's all for now.",f(){show(BYE,[{t:"Leave.",f:end}]);}}],[{t:"I'd like to ask about a paper.",f:()=>papers(WHICH)}]);
function papers(t){last=null;show(t,[...PAPERS.map(p=>({t:p.q,old:asked.has(p)&&offered(p.more).every(done),f:()=>open(p)})),{t:"Something more general.",f:()=>root(AGAIN)}],true);}
const topics=new Map();
function open(p){seen.add(p.id);if(!topics.has(p))topics.set(p,level(()=>p.more,null,p.short,()=>[visit(p.id,"Take me to that room."),{t:"Open the paper on arXiv.",href:p.url},{t:"Something else.",f:()=>papers(AGAIN)}]));const here=topics.get(p);
 if(asked.has(p))return show(`We've talked about ${p.short} before. Do you want to carry on, or hear the start again?`,[{t:"Carry on.",f:()=>here(AGAIN)},{t:"The start again.",f:()=>intro(p,here)}]);intro(p,here);}
function intro(p,here){asked.add(p);say(p.a,t=>p.pose?show(t,p.then.map(r=>ask(r,here,p.short))):here(t));}
const key=e=>{if(!on||e.ctrlKey||e.metaKey||e.altKey||document.getElementById("info").open)return;const b=[...list.querySelectorAll("button,a")];
 if(e.key==="Escape")end();else if(/^[1-9]$/.test(e.key)){if(e.repeat)return;b[e.key-1]?.click();}
 else if(e.key==="ArrowDown"||e.key==="ArrowUp"){const i=b.indexOf(document.activeElement),d=e.key==="ArrowDown"?1:-1;b[i<0?0:(i+d+b.length)%b.length]?.focus();}else return;e.preventDefault();};
addEventListener("keydown",key);document.getElementById("leave").onclick=()=>end();
// hooks: spoke() runs at every new line, done() when the conversation ends
export function start(hooks){if(on)return;on=hooks;box.hidden=false;
 if(tech===null)say(HELLO.a,t=>show(t,HELLO.replies.map(r=>({t:r.q,f(){tech=r.tech;root(r.a);}}))));
 else if(last?.name){const l=last;show(LAST(l.name),[{t:"Let's carry on.",f:()=>l.here(AGAIN)},{t:"Something else.",f:()=>root(AGAIN)}]);}else root(AGAIN);}
export function end(){if(!on)return;const h=on;on=null;box.hidden=true;list.textContent="";h.done();}
export const everything={GENERAL,PAPERS,HELLO};
