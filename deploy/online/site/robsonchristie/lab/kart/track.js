// Minkowski Kart, light browser version. Copyright (C) 2026 Robson Christie.
// SPDX-License-Identifier: GPL-3.0-or-later. See LICENSE.txt and COPYING.
// The strip, after src/tracks/mobius_surface.cpp and generate_mobius_track.py of the full game.
// U is never wrapped: point(U + 2 pi, v) = point(U, -v) and the normal du x dv flips there, so
// U in [0, 4 pi) covers both sides of the strip once, and driving on brings you to the other side.
// The full game draws in a left-handed space, WebGL in a right-handed one. So z is turned round here, for the road and
// all its directions: that gives the same strip, with the same twist, and s (growing v) points to the right as there.
export const R=82,HALF=8,TAU=2*Math.PI,LAP=2*TAU,START=.55,EDGE=7.15;
export const LAP_M=LAP*R;
const norm=a=>{const l=Math.hypot(a[0],a[1],a[2])||1;a[0]/=l;a[1]/=l;a[2]/=l;return a;};
export const cross=(a,b,o=[0,0,0])=>{const x=a[1]*b[2]-a[2]*b[1],y=a[2]*b[0]-a[0]*b[2],z=a[0]*b[1]-a[1]*b[0];o[0]=x;o[1]=y;o[2]=z;return o;};
export const mod=(x,m)=>((x%m)+m)%m;
/** Position, unit forward t, unit right s and unit normal n (up for the kart) at (U, v), h above the surface. */
export function frame(U,v,h=0,o={p:[0,0,0],t:[0,0,0],s:[0,0,0],n:[0,0,0]}){
 const cu=Math.cos(U),su=Math.sin(U),ch=Math.cos(U/2),sh=Math.sin(U/2),r=R+v*ch,dr=-.5*v*sh,{p,t,s,n}=o;
 t[0]=dr*cu-r*su;t[1]=.5*v*ch;t[2]=dr*su+r*cu;norm(t);s[0]=ch*cu;s[1]=sh;s[2]=ch*su;norm(cross(t,s,n));
 p[0]=r*cu+n[0]*h;p[1]=v*sh+n[1]*h;p[2]=r*su+n[2]*h;p[2]=-p[2];t[2]=-t[2];s[2]=-s[2];n[2]=-n[2];return o;}
/** Metres per radian of U, and how that grows with v (it makes a straight line leave the lane). */
export function metric(U,v){const ch=Math.cos(U/2),r=R+v*ch,e=Math.hypot(r,v/2);return{e,bend:(r*ch+v/4)/e};}
// Ramps before the seam, on both sides (make_seam_jump_ramp_mesh; here the lip is steeper, for a real jump)
export const RAMP={from:TAU-.58,span:.46,height:1.58,half:7.5};
export function ground(U,v){const s=(mod(U,TAU)-RAMP.from)/RAMP.span;if(s<0||s>1||Math.abs(v)>RAMP.half)return 0;return .06+RAMP.height*s*s*(1-.18*Math.abs(v)/RAMP.half);}
// Ten zipper pads, on the first side only. Same places round the strip as in the full game; there all are in the middle.
const WEAVE=[0,2.7,0,-2.7,0,2.7,-2.7,0,-2.7,2.7];
export const PADS=WEAVE.map((v,i)=>({U:mod(.78+i*TAU/10,TAU),v,len:7.2,wide:4.2}));
export const BOXES=[[1.18,-2.6],[5.15,-2.7],[6.70,-2.8],[7.46,-2.6],[8.33,-2.7],[9.30,-2.8],[10.48,-2.6],[10.54,2.6],[11.43,-2.7],[11.49,2.7]].map(([U,v])=>({U,v}));
export const NITRO=[[1.55,1.8,0],[7.13,-1.8,0],[8.98,-1.8,0],[11.03,-1.8,0],[12.03,1.8,0],[8.23,0,1]].map(([U,v,big])=>({U,v,big}));
/** Where the full game puts its planets and black hole: evenly spaced along a lap, above the road (planet_scene_position). */
export function skyPlace(i,lift){const q=i/9,U=mod(START+q*LAP,TAU),lat=Math.floor(q*16)%2===0?3.8:-3.8,f=frame(U,lat),k=q>=.5?-1:1;return f.p.map((x,a)=>x+f.n[a]*k*lift+f.s[a]*lat*.7);}
/** Every track is such an object, and the race and the view know nothing else about it. sides is 2 where one lap covers both sides of the
 * road; open means there is nothing at the edge that stops a kart.
 * A track may also have: edge(U,v), a limit for |v| that changes along the road; curvature(U), and then karts and rivals have to steer
 * through its bends; line(U), the way a good driver takes; GRID, start places; look and day, for the light; and for the view scene(view) and
 * tour(camera,time,calm,wide,race), see View.setTrack and View.camera in view.js. The menu's list is in tracks.js. */
export const MOBIUS={id:"mobius",name:"Möbius Trip",open:false,sides:2,LAPS:3,LAP,START,HALF,EDGE,mPerU:R,PADS,BOXES,NITRO,frame,metric,ground,
 grip:()=>GRIP};
const GRIP={top:1,drag:0};
