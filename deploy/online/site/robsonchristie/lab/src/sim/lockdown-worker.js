import {run} from "./lockdown.js";
onmessage=e=>{const m=e.data;
  // A tally sends back each universe's final odds and, frame by frame, the average field value it followed.
  if(m.tally){const n=m.frames||61;for(let i=0;i<m.tally;i++){const path=new Float32Array(n);run({...m,mode:"one",frames:n,seed:m.seed+i*7919},f=>{path[f.index]=f.mean;if(f.index===n-1)postMessage({outcome:f.pFalse,path,id:m.id});});}postMessage({done:true,id:m.id});return;}
  run(m,f=>{postMessage({frame:f,id:m.id},[f.rho.buffer,f.map.buffer]);});postMessage({done:true,id:m.id});};
postMessage({ready:true});
