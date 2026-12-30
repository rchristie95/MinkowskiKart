// What the visitor's beers do to them. n is beers in the body: it rises sip by sip, wears off slowly, and a glass of water clears it.
// All movement is slow and smooth (no flashing). With reduced motion the view only softens and doubles a little, and nothing sways.
import * as THREE from "three";
export const FULL=7,STAGES=[[.2,"sober"],[1.2,"cheerful"],[2.2,"tipsy"],[3.4,"wobbly"],[4.6,"drunk"],[6,"very drunk"],[99,"seeing double"]];
const calm=matchMedia("(prefers-reduced-motion: reduce)").matches,ease=(x,a,b)=>{x=Math.min(1,Math.max(0,(x-a)/(b-a)));return x*x*(3-2*x);};
let n=0,felt=0,sober=false,T=0;
export const drunk={get n(){return n;},get felt(){return felt;},get stage(){return STAGES.find(s=>n<s[0])[1];},add(b){n=Math.min(FULL+.5,n+b);sober=false;},water(){sober=true;}};
// slurred speech for messages at the table: a few letters stretch or soften, never so many that it can't be read
export function slur(s){if(n<2.2)return s;const p=ease(n,2,6)*.38;let i=7;const r=()=>(i=(i*137+59)%1009)/1009;return s.replace(/s(?=[a-gi-z])|[aeo](?=[a-z])/g,c=>r()>p?c:c==="s"?"sh":c+c)+(n>4.6?" *hic*":"");}
// before walking: feet that wander off the line
export function stagger(f,s){if(calm||!(f||s)||felt<1)return[f,s];const a=ease(felt,1,6)*.75*(.6*Math.sin(T*1.1)+.4*Math.sin(T*.47+2));return[f*Math.cos(a)-s*Math.sin(a),f*Math.sin(a)+s*Math.cos(a)];}
// after the camera is placed: a slow sway
export function sway(cam,dt,hall){T+=dt;if(sober){n=Math.max(0,n-dt*3.2);if(!n)sober=false;}else n=Math.max(0,n-dt/240);const goal=hall?n:n*.5;felt+=(goal-felt)*Math.min(1,dt*1.2);if(goal===0&&felt<.01)felt=0;
 if(calm||felt<.3)return;const k=ease(felt,.2,6.5);cam.rotation.z+=k*(.085*Math.sin(T*.62)+.03*Math.sin(T*1.13+1));cam.rotation.y+=k*.05*Math.sin(T*.43+.5);cam.rotation.x+=k*.035*Math.sin(T*.71+2);cam.position.x+=k*.07*Math.sin(T*.62+.4)*Math.cos(cam.rotation.y);cam.position.z-=k*.07*Math.sin(T*.62+.4)*Math.sin(cam.rotation.y);}
// the picture: warm glow, soft focus, slow ripple, then two of everything
let rt=null,quad=null,flat=null;const size=new THREE.Vector2();
export function paint(gl,scene,cam){gl.render(scene,cam);if(felt<.35){if(rt){rt.dispose();rt=null;}return;}
 gl.getDrawingBufferSize(size);if(!quad){flat=new THREE.OrthographicCamera(-1,1,1,-1,0,1);quad=new THREE.Mesh(new THREE.PlaneGeometry(2,2),new THREE.ShaderMaterial({depthTest:false,depthWrite:false,uniforms:{map:{value:null},px:{value:new THREE.Vector2()},t:{value:0},blur:{value:0},two:{value:new THREE.Vector2()},rip:{value:0},warm:{value:0}},
  vertexShader:"varying vec2 u;void main(){u=uv;gl_Position=vec4(position.xy,0.,1.);}",
  fragmentShader:`varying vec2 u;uniform sampler2D map;uniform vec2 px,two;uniform float t,blur,rip,warm;
vec3 soft(vec2 p){vec3 c=texture2D(map,p).rgb*2.;for(int i=0;i<8;i++){float a=float(i)*.7854;c+=texture2D(map,p+vec2(cos(a),sin(a))*px*blur).rgb;}return c/10.;}
void main(){vec2 p=(u-.5)*(1.-.02*rip)+.5;p+=rip*.006*vec2(sin(p.y*9.+t*.9),cos(p.x*7.+t*.7));vec3 c=mix(soft(p+two),soft(p-two),.42);
float d=length(u-.5);c*=mix(vec3(1.),vec3(1.12,1.02,.86),warm);c*=1.-warm*.75*smoothstep(.38,.8,d);gl_FragColor=vec4(c,1.);}`}));quad.frustumCulled=false;}
 // the finished picture is copied, not re-rendered, so colours match the sober view exactly
 if(rt&&(rt.image.width!==size.x||rt.image.height!==size.y)){rt.dispose();rt=null;}
 if(!rt){rt=new THREE.FramebufferTexture(size.x,size.y);rt.minFilter=rt.magFilter=THREE.LinearFilter;}gl.copyFramebufferToTexture(rt);
 const v=quad.material.uniforms,f=felt,d=ease(f,2.6,6.8)*(calm?.5:1),m=calm?.8:1+.35*Math.sin(T*.5);v.map.value=rt;v.px.value.set(1/size.x,1/size.y);v.t.value=T;v.blur.value=ease(f,1.4,7)*size.y/320;v.rip.value=calm?0:ease(f,2,6.5);v.warm.value=ease(f,.3,3.5);v.two.value.set(.016*d*m*Math.min(1.6,size.y/size.x),calm?0:.004*d*Math.sin(T*.37));
 gl.render(quad,flat);}
