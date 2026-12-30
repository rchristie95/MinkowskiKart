// Minkowski Kart, light browser version. Copyright (C) 2026 Robson Christie.
// SPDX-License-Identifier: GPL-3.0-or-later. See LICENSE.txt and COPYING.
// What the driver sees: the formulas of the full game, from data/shaders/utils/relativity_visual.vert
// (emission time, aberration, contraction) and relativity_color.frag (colour shift for a broad spectrum).
export const REL=`
uniform vec3 uBeta,uObs;uniform vec4 uSun;uniform float uC,uRel,uBack;varying vec3 vApp;varying float vSrc;
float gam(){return 1./sqrt(max(1.-dot(uBeta,uBeta),1e-5));}
vec3 toObserver(vec3 d){if(uRel<.5||dot(uBeta,uBeta)<1e-6)return d;float g=gam(),b=dot(uBeta,d);return normalize((d/g+(g/(g+1.)*b+1.)*uBeta)/(1.+b));}
vec3 toWorld(vec3 d){if(uRel<.5||dot(uBeta,uBeta)<1e-6)return d;float g=gam(),b=dot(uBeta,d);return normalize((d/g+(g/(g+1.)*b-1.)*uBeta)/(1.-b));}
vec3 emitted(vec3 rel,vec3 vel){float s2=dot(vel,vel),a=s2-uC*uC;if(uRel<.5||s2<1e-6||a>-1e-4)return rel;float b=dot(rel,vel),q=b*b-a*dot(rel,rel);return q<0.?rel:rel+vel*((-b+sqrt(q))/a);}
vec3 contracted(vec3 p,vec3 o,vec3 vel){float s2=dot(vel,vel);if(uRel<.5||s2<1e-6)return p;float b2=min(s2/(uC*uC),.998);return p-vel*(dot(vel,p-o)*(1.-sqrt(1.-b2))/s2);}
// How far the image of a point at r (from the driver, on the past light cone) lies from r: the Lorentz transformation.
// The image lies in exactly the direction of toObserver(r), at the distance the light has come for the driver. Only the
// part along the motion changes, so a straight rail stays straight and the road stays under the wheels.
vec3 shift(vec3 r){float g=gam();return uBeta*(g*g/(g+1.)*dot(uBeta,r)+g*length(r));}
// The view is from behind the kart, not from the driver's eye. So close to the kart and just behind it the shift fades
// out (not when you look back: that view is from the eye itself, uBack). It fades along the road only, and the image never runs backwards: road, rails and walls cannot fold.
float fade(vec3 r){float b=length(uBeta),d=length(r);if(uRel<.5||b<1e-3)return 0.;if(uBack>.5)return 1.;float x=dot(r,uBeta)/b,k=smoothstep(-10.,10.,x),f=smoothstep(mix(25.,3.,k),mix(70.,30.,k),d);
 // On a road with bends, trees and hills can stand straight behind the kart. Near c their image comes to lie between the camera and
 // the kart, which the driver's own eyes would see only by looking back. There they stay where they are.
 if(uSun.w>.5)f*=1.-(1.-smoothstep(6.,12.,length(r-uBeta*(x/b))))*(1.-smoothstep(-14.,0.,x))*smoothstep(.6,.85,b);return f;}
// vSrc is the received / emitted frequency (source and driver both moving)
void colourOf(vec3 r,vec3 vel){vec3 w=r/max(length(r),1e-4);vSrc=gam()*(1.+dot(uBeta,w));
 float s2=dot(vel,vel);if(uRel>.5&&s2>1e-6){float bb=min(s2/(uC*uC),.998);vSrc*=sqrt(1.-bb)/(1.+dot(vel,w)/uC);}}
vec3 seen(vec3 p){vec3 r=p-uObs;colourOf(r,vec3(0.));vApp=p+fade(r)*shift(r);return vApp;}
// A rival with its middle at o: the middle goes where the road below it goes. Close by it keeps its shape, far away
// each of its points is placed by the time its own light left (part: how much of the light's delay is drawn, 0 beside you).
uniform float uPart,uMine;
vec3 seenKart(vec3 p,vec3 o,vec3 vel){if(uMine>.5||uRel<.5){vSrc=uMine>.5?1.:gam()*(1.+dot(uBeta,normalize(p-uObs)));vApp=p;return p;}
 vec3 u=vel*uPart,m=emitted(o-uObs,u),r=emitted(contracted(p,o,u)-uObs,u);float f=fade(m);colourOf(r,vel);
 vApp=uObs+m+f*shift(m)+mix(p-o,r+shift(r)-m-shift(m),f);return vApp;}
vec4 project(vec3 p){return projectionMatrix*viewMatrix*vec4(p,1.);}
`;
export const COL=`
uniform vec3 uBeta,uObs;uniform float uRel,uDop;varying vec3 vApp;varying float vSrc;
float refl(vec3 c,float w){float bl=max(c.b-max(c.r,c.g),0.)/max(c.b,1e-4),ir=c.r*(1.-.7*bl)+1.5*max(c.g-max(c.r,c.b),0.);
 if(w<465.)return c.b*mix(mix(.5,1.1,bl),1.,clamp((w-300.)/165.,0.,1.));if(w<550.)return mix(c.b,c.g,(w-465.)/85.);if(w<610.)return mix(c.g,c.r,(w-550.)/60.);return mix(c.r,ir,clamp((w-610.)/290.,0.,1.));}
vec3 thermal(float D){vec3 x=vec3(14387769./5800.)/vec3(610.,550.,465.);return(exp(x)-1.)/(exp(x/D)-1.);}
vec3 broad(vec3 c,float D){const vec3 L=vec3(610.,550.,465.);vec3 s=vec3(refl(c,L.r*D),refl(c,L.g*D),refl(c,L.b*D)),l=thermal(D);float b=dot(l,vec3(.2126,.7152,.0722));return s*(l/max(b,1e-6))*clamp(pow(b,.2),.4,1.);}
// the same for a surface whose brightness in the infrared (ir) is known: road, ramps and pads keep their pattern when their infrared light becomes visible
vec3 shiftedIR(vec3 c,float ir){if(uDop<.01||uRel<.5)return c;float D=clamp(vSrc,.2,5.);vec3 k=smoothstep(610.,900.,vec3(610.,550.,465.)*D),L=vec3(610.,550.,465.);c=clamp(c,0.,1.5);
 vec3 s=mix(vec3(refl(c,L.r*D),refl(c,L.g*D),refl(c,L.b*D)),vec3(ir),k),l=thermal(D);float b=dot(l,vec3(.2126,.7152,.0722));return mix(c,s*(l/max(b,1e-6))*clamp(pow(b,.2),.4,1.),uDop);}
vec3 shifted(vec3 c){if(uDop<.01||uRel<.5)return c;return mix(c,broad(clamp(c,0.,1.5),clamp(vSrc,.2,5.)),uDop);}
`;
export const NOISE=`
float h3(vec3 p){p=fract(p*.3183099+.1);p*=17.;return fract(p.x*p.y*p.z*(p.x+p.y+p.z));}
float ns(vec3 x){vec3 i=floor(x),f=fract(x);f=f*f*(3.-2.*f);return mix(mix(mix(h3(i),h3(i+vec3(1,0,0)),f.x),mix(h3(i+vec3(0,1,0)),h3(i+vec3(1,1,0)),f.x),f.y),mix(mix(h3(i+vec3(0,0,1)),h3(i+vec3(1,0,1)),f.x),mix(h3(i+vec3(0,1,1)),h3(i+vec3(1,1,1)),f.x),f.y),f.z);}
float fbm(vec3 p){return ns(p)*.55+ns(p*2.1)*.29+ns(p*4.3)*.16;}
`;
// a point of the scenery at rest
const still=(more="",body="")=>`${REL}attribute vec2 aUV;varying vec2 vUV;varying vec3 vW,vN;${more}
void main(){vUV=aUV;vW=(modelMatrix*vec4(position,1.)).xyz;vN=mat3(modelMatrix)*normal;${body}gl_Position=project(seen(vW));}`;
const LIGHT=`vec3 sunlit(vec3 c,vec3 n,vec3 w,float amb){float l=max(dot(n,normalize(-w)),0.);return c*(amb+vec3(1.12,1.,.72)*l*.95);}`;
export const road={vs:still(),fs:`${COL}${LIGHT}varying vec2 vUV;varying vec3 vW,vN;uniform vec4 uWave[3];uniform float uWaveK[3],uCalm;
float line(float x,float w){float f=fwidth(x)+1e-4;return smoothstep(w+f,w-f,abs(x));}
void main(){bool A=!gl_FrontFacing;vec3 n=normalize(vN)*(A?1.:-1.);float m=vUV.x*82.,v=vUV.y,av=abs(v),fw=fwidth(m);
 // bright bands across the road show the speed; far away they melt into their mean
 float band=mix(.5+.5*sin(m*1.5708),.5,smoothstep(1.,3.,fw));
 // close by they are faint, so that nothing large flickers
 band=mix(.62,band,mix(.2,1.,smoothstep(5.,17.,distance(vW,uObs)))*(1.-.6*uCalm));
 // teal at the start, violet half a lap later on the other side, changing without a step: it is one side
 float o=.5-.5*cos((vUV.x+(A?0.:6.2831853)-.55)*.5);o=smoothstep(.15,.85,o);vec3 lo=mix(vec3(.035,.13,.17),vec3(.11,.06,.22),o),hi=mix(vec3(.07,.43,.42),vec3(.36,.19,.58),o),c=mix(lo,hi,band*band*.85);
 c=mix(c,vec3(.98,.68,.25),line(av-6.95,.42)*(.62+.38*band));
 float dash=mix(step(.4,fract(m/8.)),.6,smoothstep(2.,5.,fw));c=mix(c,vec3(.95,.25,.24),line(v,.13)*dash);
 float g=(vUV.x-.55)*82.;if(abs(g)<1.3){float k=mod(floor(g/.65)+floor(v/.65),2.);c=mix(vec3(.02),vec3(1.),k);}
 c=sunlit(c,n,vW,.95);
 for(int i=0;i<3;i++)if(uWave[i].w>0.){float q=distance(vW,uWave[i].xyz),r=q+uRel*uWaveK[i]*distance(vW,uObs)-uWave[i].w;if(q<75.)c+=vec3(.75,.35,1.)*(smoothstep(3.,0.,abs(r))*1.3+smoothstep(-22.,0.,r)*step(r,0.)*.28);}
 gl_FragColor=vec4(shiftedIR(c,.1+.3*band+.5*line(av-6.95,.42)+.4*line(v,.13)*dash),1.);}`};
export const ramp={vs:still(),fs:`${COL}${LIGHT}varying vec2 vUV;varying vec3 vW,vN;void main(){float s=vUV.x,x=abs(vUV.y);float ch=fract(s*6.-x*1.1);float w=fwidth(s*6.)+.02;float k=smoothstep(.5-w,.5+w,ch)*smoothstep(1.,1.-w,ch);k=mix(.6,k,mix(.3,1.,smoothstep(4.,14.,distance(vW,uObs))));vec3 c=mix(vec3(.05,.3,.36),vec3(.13,.74,.74),k);c=mix(c,vec3(1.,.55,.2),step(.93,s)+step(.93,x));gl_FragColor=vec4(shiftedIR(sunlit(c,normalize(vN),vW,.9),.35+.65*max(k,step(.93,max(s,x)))),1.);}`};
export const pad={vs:still(),fs:`${COL}varying vec2 vUV;varying vec3 vW,vN;uniform float uTime;void main(){float x=abs(vUV.y),a=fract(vUV.x*3.-x*.9-uTime*.9),w=fwidth(vUV.x*3.)+.03;float k=smoothstep(.38,.38+w,a)*smoothstep(1.,1.-w,a);float e=max(step(.88,x),step(.94,abs(vUV.x*2.-1.)));vec3 c=mix(vec3(.02,.2,.42),vec3(1.,1.,.3),max(k*step(x,.8),e*.8));gl_FragColor=vec4(shiftedIR(c,max(k*step(x,.8),e*.8)*1.2+.06),1.);}`};
export const rail={vs:still(),fs:`${COL}varying vec2 vUV;varying vec3 vW,vN;void main(){float m=vUV.x*82.,p=.5+.5*sin(m*.3927);p=mix(p,.5,smoothstep(3.,8.,fwidth(m)));float l=.72+.28*dot(normalize(vN),normalize(vec3(.3,1.,.2)));gl_FragColor=vec4(shifted(mix(vec3(.05,.55,.8),vec3(.35,1.,1.),p)*l),1.);}`};
export const wall={vs:still(),fs:`${COL}varying vec2 vUV;varying vec3 vW,vN;void main(){float m=vUV.x*82.,h=vUV.y,f=fwidth(m);float b=smoothstep(.55+f*.5,.35,abs(fract(m/10.)*10.-5.));b=mix(b,.09,smoothstep(3.,8.,f));b=mix(.12,b,smoothstep(3.,13.,distance(vW,uObs)));vec3 c=mix(vec3(.2,.42,.5),vec3(1.,.42,.4),b);c=mix(c,vec3(.6,.95,.65),smoothstep(.76,.8,h));float a=.13+b*.3+smoothstep(.76,.8,h)*.4;gl_FragColor=vec4(shifted(c),a);}`};
export const gate={vs:still(),fs:`${COL}varying vec2 vUV;varying vec3 vW,vN;void main(){float s=step(.5,fract(vUV.x*18.));vec3 c=mix(vec3(.1,.55,.8),vec3(.95,1.,1.),s);c*=.75+.25*dot(normalize(vN),vec3(.4,.8,.44));gl_FragColor=vec4(shifted(c),1.);}`};
export const thing={vs:`${REL}attribute vec2 aUV;varying vec2 vUV;varying vec3 vP,vN;varying vec3 vC;attribute vec3 aCol;varying float vS;void main(){vUV=aUV;vP=position;vC=aCol;vS=instanceMatrix[3].x+instanceMatrix[3].z*1.7;vec4 w=modelMatrix*instanceMatrix*vec4(position,1.);vN=mat3(instanceMatrix)*normal;gl_Position=project(seen(w.xyz));}`,
 fs:`${COL}varying vec2 vUV;varying vec3 vP,vN,vC;varying float vS;uniform float uCat,uBox,uTime,uCalm;uniform sampler2D uFace;void main(){vec2 q=abs(vUV*2.-1.);float e=smoothstep(.72,.8,max(q.x,q.y));vec2 u=vUV*2.-1.;float ring=smoothstep(.1,.0,abs(length(u)-.42)-.03);vec3 c=mix(vC*.42,vC*1.15+.12,max(e,ring));/* in superposition: a gift and a cat at once */if(uCat*uBox>.02){vec2 t=vec2(clamp(vUV.x,.01,.99)*.5,vUV.y);float w=smoothstep(-.35,.35,sin(uTime*mix(5.,1.5,uCalm)+vS));c=mix(c,mix(texture2D(uFace,t).rgb,texture2D(uFace,t+vec2(.5,0.)).rgb,w),uCat);}c*=.8+.2*normalize(vN).y;gl_FragColor=vec4(shifted(c),1.);}`};
// karts: positions in the model, two steering poses, one cheering pose and four turning wheels, in one draw call
export const kart={vs:`${REL}attribute vec4 aPos;attribute vec3 aNor,aL,aR,aWin;attribute vec2 aUV;uniform vec3 uK,uVel,uPivot[4];uniform float uSteer,uCheer,uRoll[4];varying vec2 vUV;varying vec3 vN,vW;
void main(){vUV=aUV;vec3 p=aPos.xyz*uK.x,n=aNor;float s=uSteer;p+=(s>0.?aR*s:-aL*s)*uK.y+aWin*uCheer*uK.z;int w=int(aPos.w+.5);
 if(w>0){vec3 o=uPivot[w-1],q=p-o;float a=uRoll[w-1],c=cos(a),d=sin(a);q=vec3(q.x,c*q.y-d*q.z,d*q.y+c*q.z);n=vec3(n.x,c*n.y-d*n.z,d*n.y+c*n.z);
  if(w<3){float t=uSteer*.38;c=cos(t);d=sin(t);q=vec3(c*q.x+d*q.z,q.y,-d*q.x+c*q.z);n=vec3(c*n.x+d*n.z,n.y,-d*n.x+c*n.z);}p=o+q;}
 vW=(modelMatrix*vec4(p,1.)).xyz;vN=normalize(mat3(modelMatrix)*n);gl_Position=project(seenKart(vW,modelMatrix[3].xyz,uVel));}`,
 fs:`${COL}varying vec2 vUV;varying vec3 vN,vW;uniform sampler2D uMap;uniform vec3 uUp,uTint;uniform vec4 uSun;uniform float uGlow,uHeat,uAnti;/* the sun stands in the middle of the strip, or far away */void main(){vec3 n=normalize(vN),c=texture2D(uMap,vUV).rgb;float s=max(dot(n,uSun.w>.5?uSun.xyz:normalize(-vW)),0.),k=.5+.5*dot(n,uUp);vec3 e=normalize(cameraPosition-vApp);float rim=pow(1.-max(dot(n,e),0.),3.);
 c=c*(vec3(.34,.38,.48)+.42*k+vec3(1.05,.9,.6)*s)+rim*vec3(.12,.28,.36)*k+uTint*uGlow*(.12+rim*.8);c=mix(c,1.-min(c*1.15,1.),uAnti)+uAnti*rim*vec3(.2,.7,1.);c=mix(c,c*.55+vec3(1.,.27,.05)*(.3+rim),uHeat);gl_FragColor=vec4(shifted(c),1.);}`};
export const shade={vs:`${REL}attribute vec2 aUV;varying vec2 vUV;uniform vec3 uVel;void main(){vUV=aUV;vec3 w=(modelMatrix*vec4(position,1.)).xyz;gl_Position=project(seenKart(w,modelMatrix[3].xyz,uVel));}`,
 fs:`varying vec2 vUV;uniform float uA;void main(){float d=length((vUV*2.-1.)*vec2(1.,1.));gl_FragColor=vec4(0.,0.,.02,smoothstep(1.,.35,d)*.62*uA);}`};
export const flame={vs:`${REL}attribute vec2 aUV;varying vec2 vUV;uniform vec3 uVel;uniform float uTime;void main(){vUV=aUV;vec3 p=position;p.z*=1.+.14*sin(uTime*21.+position.x*9.);vec3 w=(modelMatrix*vec4(p,1.)).xyz;gl_Position=project(seenKart(w,modelMatrix[3].xyz,uVel));}`,
 fs:`${COL}varying vec2 vUV;uniform vec3 uTint;uniform float uA;void main(){float t=1.-vUV.y;vec3 c=mix(uTint,vec3(1.,.97,.85),pow(t,2.5));gl_FragColor=vec4(shifted(c)*t*t*uA*.8,1.);}`};
export const shell={vs:`${REL}varying vec3 vN;varying vec3 vP;void main(){vP=position;vN=normalize(mat3(modelMatrix)*normal);gl_Position=project(seen((modelMatrix*vec4(position,1.)).xyz));}`,
 fs:`varying vec3 vN,vP;varying vec3 vApp;uniform float uTime,uA;void main(){vec3 e=normalize(cameraPosition-vApp);float f=1.-abs(dot(normalize(vN),e));float w=.5+.5*sin(vP.y*7.+vP.z*4.-uTime*2.5);vec3 c=mix(vec3(.25,.65,1.),vec3(.75,.4,1.),w);gl_FragColor=vec4(c*(pow(f,2.2)*1.1+.05+.06*w)*uA,1.);}`};
// The clouds of light behind everything stand still, so they are drawn once into the six sides of a cube (view.js) and then only looked up.
export const haze={vs:`varying vec2 vQ;void main(){vQ=position.xy;gl_Position=vec4(position.xy,0.,1.);}`,
 fs:`varying vec2 vQ;uniform mat3 uSide;${NOISE}void main(){vec3 d=normalize(uSide*vec3(vQ,1.));float band=exp(-pow(dot(d,normalize(vec3(.35,.86,-.36)))*2.6,2.)),f=fbm(d*3.+4.),q=fbm(d*6.5-3.);gl_FragColor=vec4(vec3(.006,.009,.024)+band*(vec3(.16,.13,.3)*f*f*1.5+vec3(.04,.16,.2)*q*q)+vec3(.2,.04,.17)*pow(max(f-.45,0.)*2.,2.)*(1.-band)*.5,1.);}`};
export const sky={vs:`varying vec3 vD;void main(){vD=position;gl_Position=projectionMatrix*vec4(mat3(viewMatrix)*position,1.);gl_Position.z=gl_Position.w*.99999;}`,
 fs:`${REL.replace("varying vec3 vApp;varying float vSrc;","").split("vec3 emitted")[0]}varying vec3 vD;uniform float uDop;uniform samplerCube uHaze;${COL.replace("uniform vec3 uBeta,uObs;uniform float uRel,uDop;varying vec3 vApp;varying float vSrc;","").split("vec3 shifted")[0]}
 void main(){vec3 n=normalize(vD),d=toWorld(n);vec3 c=textureCube(uHaze,d).rgb;
 if(uDop>.01&&uRel>.5)c=mix(c,broad(c,clamp(gam()*(1.+dot(uBeta,d)),.2,5.)),uDop);gl_FragColor=vec4(c,1.);}`};
export const stars={vs:`${REL}attribute vec3 aCol;attribute float aSize;varying vec3 vC;uniform float uPix;void main(){vec3 d=toObserver(position);vSrc=gam()*(1.+dot(uBeta,position));vApp=uObs+d;vC=aCol;vec4 p=projectionMatrix*vec4(mat3(viewMatrix)*d,1.);p.z=p.w*.9999;gl_Position=p;gl_PointSize=aSize*uPix;}`,
 fs:`${COL}varying vec3 vC;void main(){float d=length(gl_PointCoord-.5)*2.;gl_FragColor=vec4(shifted(vC)*smoothstep(1.,.1,d),1.);}`};
export const sun={vs:`${REL}varying vec3 vP,vN;void main(){vP=position;vN=normal;gl_Position=project(seen((modelMatrix*vec4(position,1.)).xyz));}`,
 fs:`${COL}${NOISE}varying vec3 vP,vN;uniform float uTime;void main(){vec3 p=normalize(vP);float a=fbm(p*9.+uTime*.05),b=fbm(p*22.-uTime*.08);float h=a*.75+b*.45;vec3 c=mix(vec3(1.,.5,.1),vec3(1.,.97,.62),smoothstep(.3,.75,h));c+=vec3(.25,.2,.08)*smoothstep(.68,.85,h);gl_FragColor=vec4(shifted(c),1.);}`};
const BILL=`uniform vec3 uAt;uniform float uSize;attribute vec2 aUV;varying vec2 vQ;
void main(){vQ=position.xy;vec3 p=seen(uAt),r=uAt-uObs;float d=length(r);// as large as the image of a ball there
 float k=uRel>.5?length(p-uObs)/(d*gam()*(1.+dot(uBeta,r/d))):1.;vec4 m=viewMatrix*vec4(p,1.);m.xy+=position.xy*uSize*k;gl_Position=projectionMatrix*m;}`;
export const corona={vs:REL+BILL,fs:`${COL}${NOISE}varying vec2 vQ;uniform float uTime;void main(){float r=length(vQ);vec3 u=vec3(vQ/max(r,.01)*2.6,r*2.-uTime*.05);float ray=fbm(u*1.5);float a=smoothstep(1.,.28,r);a=a*a*a*(.55+.8*ray)+.25*exp(-pow((r-.3)*9.,2.));gl_FragColor=vec4(shifted(vec3(1.,.62,.24)*a*1.15),1.);}`};
export const hole={vs:REL+BILL,fs:`${COL}varying vec2 vQ;uniform float uTime,uCore;void main(){float r=length(vQ)*3.2,an=atan(vQ.y,vQ.x);if(uCore>.5){if(r>1.02)discard;gl_FragColor=vec4(0.,0.,0.,1.);return;}if(r<1.)discard;
 // the far side of the disc, bent over and under the hole, and the thin photon ring
 float ring=exp(-pow((r-1.05)*17.,2.)),arc=smoothstep(1.02,1.2,r)*smoothstep(1.75,1.2,r),sw=.75+.25*sin(an*9.+r*14.-uTime*1.3),halo=exp(-(r-1.)*2.4)*.22;
 vec3 c=vec3(.85,.95,1.)*ring+vec3(1.,.55,.2)*arc*sw*(.75+.4*cos(an))+vec3(.5,.35,.95)*halo*smoothstep(3.2,2.,r);gl_FragColor=vec4(shifted(c),min(1.,ring+arc*.85));}`};
export const disc={vs:still(),fs:`${COL}varying vec2 vUV;varying vec3 vW,vN;uniform float uTime;void main(){float v=vUV.y,a=vUV.x*6.28318;float s=.5+.5*sin(a*5.-v*16.+uTime*1.1+2.*sin(a*3.+uTime*.3)),t=.5+.5*sin(a*19.+v*33.+uTime*2.);float i=pow(1.-v,1.35),h=clamp(i*1.15+s*.5+t*.16,0.,1.);float al=pow(sin(3.14159*clamp(v,0.,1.)),.75)*(.45+.55*h);gl_FragColor=vec4(shifted(vec3(1.,.2+.62*h,.05+.5*h*h)),al);}`};
export const planet={vs:`${REL}varying vec3 vP,vN,vW;uniform float uTime;void main(){float a=uTime*.12,c=cos(a),s=sin(a);vP=position;vec3 q=vec3(c*position.x+s*position.z,position.y,c*position.z-s*position.x);vW=(modelMatrix*vec4(q,1.)).xyz;vN=normalize(mat3(modelMatrix)*q);gl_Position=project(seen(vW));}`,
 fs:`${COL}${NOISE}varying vec3 vP,vN,vW;uniform vec3 uA1,uB1;uniform float uKind;void main(){vec3 p=normalize(vP),c;float f=fbm(p*3.3+uKind*7.);
 if(uKind<2.5){float g=fbm(p*8.+3.);c=mix(uA1,uB1,smoothstep(.3,.7,f*.6+g*.4));if(uKind<.5)c*=.75+.5*smoothstep(.4,.6,ns(p*11.));if(uKind>1.5)c=mix(c,vec3(.95),smoothstep(.88,.94,abs(p.y)+.06*f));}
 else if(uKind<3.5){float l=smoothstep(.5,.55,f);c=mix(vec3(.03,.16,.5),mix(vec3(.12,.42,.14),vec3(.55,.45,.25),smoothstep(.55,.7,f)),l);c=mix(c,vec3(.96),max(smoothstep(.8,.9,abs(p.y)+.1*f),smoothstep(.54,.7,fbm(p*4.+vec3(0.,uTimeC,9.)))*.85));}
 else{float y=p.y*9.+f*1.8,b=.5+.5*sin(y*2.1)+.25*sin(y*5.);c=mix(uA1,uB1,clamp(b*.8,0.,1.));if(uKind<4.5){vec2 q=vec2(atan(p.z,p.x)-1.,(p.y+.3)*2.4);c=mix(c,vec3(.78,.27,.13),smoothstep(.36,.22,length(q)));}}
 float l=max(dot(normalize(vN),normalize(-vW)),0.);c*=.34+vec3(1.15,1.02,.8)*l;gl_FragColor=vec4(shifted(c),1.);}`.replace("uTimeC","1.")};
export const rings={vs:still(),fs:`${COL}varying vec2 vUV;varying vec3 vW,vN;void main(){float r=vUV.y,b=.5+.5*sin(r*46.)*sin(r*17.+1.);float a=(.35+.55*b)*smoothstep(0.,.05,r)*smoothstep(1.,.95,r)*(1.-.85*smoothstep(.03,.0,abs(r-.66)-.02));gl_FragColor=vec4(shifted(mix(vec3(.62,.5,.34),vec3(.98,.88,.68),b)),a);}`};
export const dust={vs:`${REL}attribute vec4 aCol;varying vec4 vC;uniform float uPix;attribute float aSize;void main(){vC=aCol;vec4 p=project(seen(position));gl_Position=p;gl_PointSize=aCol.a>0.?min(aSize*uPix*300./max(p.w,.3),40.):0.;}`,
 fs:`${COL}varying vec4 vC;void main(){float d=length(gl_PointCoord-.5)*2.;gl_FragColor=vec4(shifted(vC.rgb)*smoothstep(1.,.35,d)*vC.a,1.);}`};

// ---- power-ups (powers-view.js) ---------------------------------------------------------------------------
export const solid={vs:`${REL}attribute vec2 aUV;varying vec3 vN,vP,vW;void main(){vP=position;vW=(modelMatrix*vec4(position,1.)).xyz;vN=normalize(mat3(modelMatrix)*normal);gl_Position=project(seen(vW));}`,
 fs:`${COL}${NOISE}varying vec3 vN,vP,vW;uniform vec3 uCol;uniform vec4 uSun;uniform float uHot;void main(){vec3 n=normalize(vN),e=normalize(cameraPosition-vApp);float f=fbm(vP*4.),l=max(dot(n,uSun.w>.5?uSun.xyz:normalize(-vW)),0.);vec3 c=uCol*(.55+.9*f)*(.5+1.1*l);c+=uHot*(vec3(1.,.35,.05)*smoothstep(.58,.72,fbm(vP*5.5+3.))*1.2+vec3(1.,.4,.1)*pow(1.-max(dot(n,e),0.),3.)*.8);gl_FragColor=vec4(shifted(c),1.);}`};
// electric field upright in blue, magnetic field across in gold. uLen: length in metres, negative for the band between two karts, which has no soft ends
export const photon={vs:`${REL}attribute vec2 aUV;varying vec2 vQ;varying float vK;uniform float uTime,uLen;void main(){float l=abs(uLen),z=position.z*l,e=uLen>0.?exp(-pow(position.z*4.2,2.)):smoothstep(.5,.42,abs(position.z)),a=.95*e*sin(z*2.86-uTime*(uLen>0.?0.:22.));vQ=vec2(position.y,e);vK=position.x;float y=a*(.5+.5*position.y);vec3 p=vK<.5?vec3(0.,y,z):vec3(y,0.,z);gl_Position=project(seen((modelMatrix*vec4(p,1.)).xyz));}`,
 fs:`${COL}varying vec2 vQ;varying float vK;uniform float uA;void main(){float h=.5+.5*vQ.x;vec3 c=mix(vec3(.25,.62,1.),vec3(1.,.72,.2),step(.5,vK));gl_FragColor=vec4(shifted(c)*(.28*h+pow(h,9.)*1.5)*vQ.y*uA+vec3(.9)*pow(1.-h,14.)*vQ.y*uA,1.);}`};
export const boom={vs:`${REL}varying vec3 vN,vP;void main(){vP=position;vN=normalize(mat3(modelMatrix)*normal);gl_Position=project(seen((modelMatrix*vec4(position,1.)).xyz));}`,
 fs:`${COL}${NOISE}varying vec3 vN,vP;uniform float uA,uTime;uniform vec3 uTint;void main(){float f=fbm(vP*3.5+uTime*.6),n=abs(dot(normalize(vN),normalize(cameraPosition-vApp)));vec3 c=mix(uTint,vec3(1.,.96,.8),smoothstep(.45,.7,f));gl_FragColor=vec4(shifted(c)*smoothstep(1.-uA,1.25-uA,f+.25)*(.35+.65*n)*uA*1.3,1.);}`};
export const sprite={vs:REL+BILL,fs:`${COL}varying vec2 vQ;uniform sampler2D uFace;uniform float uA;void main(){vec2 q=vQ*.5+.5;if(max(abs(vQ.x),abs(vQ.y))>.98)discard;gl_FragColor=vec4(shifted(texture2D(uFace,vec2(q.x*.5,q.y)).rgb),uA);}`};
// A lens in front of the picture (uShot). A ray that passes at b radii comes from b - E*E/b, the formula of a point lens: the picture
// outside the ring E is pushed outwards, inside it stands upside down. kind 0: black hole, dark inside its radius. kind 1: a mouth of a wormhole, with the view out of the other one (uDoor) inside.
export const lens={vs:REL+BILL.replace("varying vec2 vQ;","varying vec2 vQ;varying vec4 vMid;varying vec2 vPer;").replace("gl_Position=projectionMatrix*m;","vMid=projectionMatrix*viewMatrix*vec4(p,1.);vPer=vec2(projectionMatrix[0][0],projectionMatrix[1][1])*uSize*k*.5;gl_Position=projectionMatrix*m;/* for the depth it stands a little nearer, so that the road in front does not cut it off, but never before your own kart */vec4 near=projectionMatrix*(m+vec4(0.,0.,clamp(-m.z-6.5,0.,5.),0.));gl_Position.z=near.z/near.w*gl_Position.w;"),
 fs:`${COL}varying vec2 vQ,vPer;varying vec4 vMid;uniform sampler2D uShot,uDoor;uniform vec2 uRes;uniform float uSize,uR,uKind,uTime;uniform vec3 uTint;void main(){float r=length(vQ)*uSize,R=max(uR,.02),x=r/R;if(length(vQ)>1.)discard;vec2 mid=vMid.xy/vMid.w*.5+.5,per=vPer/vMid.w;
 float E=uKind<.5?2.3*R:1.32*R,fall=smoothstep(1.,.55,length(vQ)),b=r-E*E/max(r,.01)*fall;vec2 dir=vQ/max(length(vQ),1e-4);vec3 c;
 if(x<1.){if(uKind<.5)c=vec3(0.);else{vec2 q=dir*x*(.72+.26*x*x);c=texture2D(uDoor,.5+.5*q).rgb*mix(1.,.75,x*x);}}
 else{vec2 q=mid+dir*b/uSize*per;q=abs(q);q=1.-abs(1.-q);c=texture2D(uShot,clamp(q,.002,.998)).rgb;}
 float w=fwidth(x)+.02;if(uKind<.5)c+=vec3(1.,.93,.8)*exp(-pow((x-1.06)/max(.035,w),2.))*.9+uTint*.5*exp(-pow((x-1.25)*6.,2.))*(.7+.3*sin(atan(vQ.y,vQ.x)*3.-uTime*3.));
 else{float a=atan(vQ.y,vQ.x);c=mix(c,uTint*1.1+.12,exp(-pow((x-1.)/max(.055,w),2.))*(.8+.2*sin(a*7.+uTime*4.)));c+=uTint*.35*exp(-max(x-1.,0.)*7.)*step(1.,x);}
 gl_FragColor=vec4(c,smoothstep(1.,.93,length(vQ)));}`};
