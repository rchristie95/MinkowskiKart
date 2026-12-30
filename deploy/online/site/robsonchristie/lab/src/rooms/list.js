// The eight exhibits, newest paper first. Published papers and public preprints only.
export const ROOMS=[
 {id:"inflation",short:"Inflation",name:"Quantum Stochastic Inflation",year:2026,line:"Walk among patches of space whose fields jitter and drift"},
 {id:"dimers",short:"Protein pair",name:"Two glowing proteins",year:2026,line:"Pull two fluorescent proteins apart and watch their link fade"},
 {id:"lockdown",short:"Cosmic Lockdown",name:"Cosmic Lockdown",year:2025,line:"Can the universe get stuck in the wrong valley?"},
 {id:"paths",short:"Rare paths",name:"Hunting rare quantum paths",year:2025,line:"Launch hundreds of trajectories and find the few that cross"},
 {id:"circuit",short:"Quantum circuit",name:"A rate on a quantum chip",year:2024,line:"Walk through a six-qubit circuit, then meet the real hardware"},
 {id:"sound",short:"Sound",name:"The Sound of Decoherence",year:2024,line:"Walk inside a density matrix you can hear"},
 {id:"tunnelling",short:"Tunnelling",name:"Through the wall or over it",year:2024,line:"Turn up the heat on a particle in two valleys"},
 {id:"jumps",short:"Jumps or noise",name:"Quantum jumps or noise",year:2022,line:"One system, two kinds of random story"}];
export const link=(u,t)=>`<a href="${u}">${t}</a>`;
export const tag=t=>`<p><span class="tag">${t}</span></p>`;
