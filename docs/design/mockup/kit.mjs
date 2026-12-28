// ST Synth mockups: the silk controls of st-shell (docs/DESIGN.md), drawn as SVG.
export const OR='#f09a3d',PU='#a66ff2',BL='#5a9cf0',CY='#4fd6e0',YE='#d8d04f',GR='#4cd07d',PK='#e06fc8',IV='#eee6d6',WH='#f4f1f8',INK='#dddce2',Q='#a5a2ae',DIM='#8d8a96';
export const n=(v,d=1)=>+v.toFixed(d),lerp=(a,b,t)=>a+(b-a)*t,clamp=(v,a=0,b=1)=>Math.max(a,Math.min(b,v)),TAU=Math.PI*2;
export const rng=s=>()=>{s|=0;s=s+0x6D2B79F5|0;let t=Math.imul(s^s>>>15,1|s);t=t+Math.imul(t^t>>>7,61|t)^t;return((t^t>>>14)>>>0)/4294967296};
export const gauss=(x,c,w)=>Math.exp(-(((x-c)/w)**2));
// rough advance width of Inter Semi Bold
export const tw=(s,z)=>{let w=0;for(const c of String(s).replace(/<[^>]*>/g,''))w+=/[ilj.,:;|'’I]/.test(c)?.27:/[ftr()\/ ]/.test(c)?.36:/[mwMW%]/.test(c)?.88:/[A-Z]/.test(c)?.69:/[0-9+−±]/.test(c)?.63:.585;return w*z};
let defs='',uid=0,px='';
export const reset=p=>{defs='';uid=0;px=p};
export const def=f=>{const id=px+(uid++);defs+=f(id);return id};
const st=s=>s.map(([o,c,a=1])=>`<stop offset="${o}" stop-color="${c}" stop-opacity="${a}"/>`).join('');
export const lgU=(x1,y1,x2,y2,s)=>`url(#${def(i=>`<linearGradient id="${i}" gradientUnits="userSpaceOnUse" x1="${n(x1)}" y1="${n(y1)}" x2="${n(x2)}" y2="${n(y2)}">${st(s)}</linearGradient>`)})`;
export const rgU=(cx,cy,r,s)=>`url(#${def(i=>`<radialGradient id="${i}" gradientUnits="userSpaceOnUse" cx="${n(cx)}" cy="${n(cy)}" r="${n(r)}">${st(s)}</radialGradient>`)})`;
export const T=(x,y,s,z=12,f=INK,o={})=>`<text x="${n(x)}" y="${n(y)}" font-size="${z}" fill="${f}" font-weight="${o.w||600}" text-anchor="${o.a||'start'}"${o.ls?` letter-spacing="${o.ls}"`:''}${o.x?' '+o.x:''}>${String(s).replace(/&/g,'&amp;')}</text>`;
export const TC=(x,y,s,z,f,o={})=>T(x,y,s,z,f,{a:'middle',...o}),TR=(x,y,s,z,f,o={})=>T(x,y,s,z,f,{a:'end',...o});
export const R=(x,y,w,h,r,f,e='')=>`<rect x="${n(x,2)}" y="${n(y,2)}" width="${n(w,2)}" height="${n(h,2)}" rx="${r}" fill="${f}" ${e}/>`;
export const C=(x,y,r,f,e='')=>`<circle cx="${n(x,2)}" cy="${n(y,2)}" r="${n(r,2)}" fill="${f}" ${e}/>`;
export const P=(d,c,w=1.5,e='')=>`<path d="${d}" fill="none" stroke="${c}" stroke-width="${w}" stroke-linecap="round" stroke-linejoin="round" ${e}/>`;
export const F=(d,f,e='')=>`<path d="${d}" fill="${f}" ${e}/>`;
export const O=o=>`opacity="${n(o,3)}"`;
export const G=(s,e='')=>`<g ${e}>${s}</g>`;
export const ln=(p,k=1)=>p.map((q,i)=>(i?'L':'M')+n(q[0],k)+' '+n(q[1],k)).join('');
export const sm=(p,k=.5)=>{let d='M'+n(p[0][0])+' '+n(p[0][1]);for(let i=0;i<p.length-1;i++){const a=p[i-1]||p[i],b=p[i],c=p[i+1],e=p[i+2]||c;d+=`C${n(b[0]+(c[0]-a[0])*k/3)} ${n(b[1]+(c[1]-a[1])*k/3)} ${n(c[0]-(e[0]-b[0])*k/3)} ${n(c[1]-(e[1]-b[1])*k/3)} ${n(c[0])} ${n(c[1])}`}return d};
// lines fade at their ends (DESIGN.md 5)
export const fade=(x1,y1,x2,y2,c='#fff',o=.16,w=1)=>P(`M${n(x1,2)} ${n(y1,2)}L${n(x2+.01,2)} ${n(y2+.01,2)}`,lgU(x1,y1,x2,y2,[[0,c,0],[.18,c,o],[.82,c,o],[1,c,0]]),w);
export const po=(x,y,r,a)=>{const t=(a-90)*Math.PI/180;return[x+r*Math.cos(t),y+r*Math.sin(t)]};
export const arc=(x,y,r,a0,a1)=>{if(a1<a0)[a0,a1]=[a1,a0];const[p,q]=po(x,y,r,a0),[s,t]=po(x,y,r,a1);return`M${n(p,2)} ${n(q,2)}A${n(r,2)} ${n(r,2)} 0 ${a1-a0>180?1:0} 1 ${n(s,2)} ${n(t,2)}`};
export const A=v=>-140+280*v;
const IC={undo:'M4 8h8a4 4 0 0 1 0 8H8M4 8l3.5-3.5M4 8l3.5 3.5',redo:'M16 8H8a4 4 0 0 0 0 8h4M16 8l-3.5-3.5M16 8l-3.5 3.5',left:'M12 5l-5 5 5 5',right:'M8 5l5 5-5 5',power:'M10 3v6M6 5.6a6 6 0 1 0 8 0',sliders:'M4 7h7M15 7h2M3 13h3M10 13h7M13 4.5v5M8 10.5v5',rows:'M4 4.5h12v4.5H4zM4 11.5h12v4.5H4z',plus:'M10 4v12M4 10h12',close:'M5.5 5.5l9 9M14.5 5.5l-9 9',expand:'M12 4h4v4M16 4l-5 5M8 16H4v-4M4 16l5-5',link:'M8.5 11.5l3-3M7 10l-1.500 1.500a2.500 2.500 0 0 0 3.500 3.500L11 13M9 7l1.500-1.500a2.500 2.500 0 0 1 3.500 3.500L13 10',play:'M7 4.500l8.500 5.500L7 15.500z',stop:'M6 6h8v8H6z',
 wt:'M2 12c2-8 4-8 5.500-1s3.500 7 5 0 3-6 5.500-1',grain:'M4 7v6M7 5v10M10 8v4M13 4v12M16 7v6',sample:'M3 10h2l1.500-5 2.500 10 2.500-8 1.500 5 1.500-2H17',spec:'M4 16V6M7 16V9M10 16V4M13 16v-5M16 16v-3',lp:'M2 7h7c3 0 3.500 2 5 8',bp:'M3 16c4 0 4-10 7-10s3 10 7 10',mic:'M8 4h4v7H8zM5 9a5 5 0 0 0 10 0M10 14v3',pen:'M4 16l1-4 8-8 3 3-8 8zM11.500 5.500l3 3',home:'M3.500 10L10 4l6.500 6M5.500 8.500V16h9V8.500',chord:'M10 3.500L16.500 9 14 16.500H6L3.500 9z',blend:'M10 3a7 7 0 1 0 0 14a7 7 0 1 0 0-14M10 6.500a3.500 3.500 0 1 0 0 7a3.500 3.500 0 1 0 0-7',lock:'M6 9V7a4 4 0 0 1 8 0v2M5 9h10v7H5z',ear:'M4 12v-2a6 6 0 0 1 12 0v2M4 12h2v4H4zM14 12h2v4h-2z'};
export const ic=(k,x,y,c=Q,s=1,w=1.5)=>`<g transform="translate(${n(x-10*s,2)} ${n(y-10*s,2)}) scale(${s})"><path d="${IC[k]}" fill="none" stroke="${c}" stroke-width="${n(w/s,2)}" stroke-linecap="round" stroke-linejoin="round"/></g>`;
export const tri=(x,y,c=Q)=>F(`M${x-4} ${y-2.2}h8l-4 4.800z`,c);
export const dots=(x,y)=>[-5,0,5].map(d=>C(x+d,y,1.4,Q)).join('');
// smoked glass panel, lit along its top edge
export function panel(x,y,w,h,o={}){const c=o.c,r=o.r??13;
 return R(x,y+5,w,h,r,'#000',`opacity=".42" filter="url(#sh)"`)+R(x,y,w,h,r,lgU(0,y,0,y+h,[[0,o.solid?'#26242b':'#2b2931',o.solid?1:.94],[1,'#1a191e',o.solid?1:.95]]))+(c?R(x,y,w,h,r,lgU(0,y,0,y+h,[[0,c,.17],[1,c,.03]])):'')+
 R(x+.5,y+.5,w-1,h-1,r-.5,'none',`stroke="${lgU(0,y,0,y+h,[[0,c||'#8a8794',c?.8:.6],[.4,c||'#6a6773',c?.32:.34],[1,c||'#55525c',c?.25:.3]])}"`)}
export const well=(x,y,w,h,r=8)=>R(x,y,w,h,r,'#0f0e11')+R(x+.5,y+.5,w-1,h-1,r-.5,'none','stroke="#fff" stroke-opacity=".05"');
// dark dial with an open outline and a value arc
export function knob(x,y,r,v,c,l,o={}){const a=A(v),z=o.bip?0:-140;let s=C(x,y+3,r,'#000','opacity=".45" filter="url(#sh4)"')+C(x,y,r-1,lgU(0,y-r,0,y+r,[[0,'#2e2c33'],[1,'#17161a']]));
 s+=P(arc(x,y,r,-140,140),'#5f5d67',1.1);
 s+=(o.bip&&Math.abs(v-.5)<.01)?P(arc(x,y,r-3,-3,3),c,2.4):P(arc(x,y,r-3,z,a),c,2.4);
 if(o.mod){const[m0,m1]=o.mod,mc=o.mc||CY;s+=P(arc(x,y,r+4,A(m0),A(m1)),mc,1.8);const[e,f]=po(x,y,r+4,A(o.live??m1));s+=C(e,f,2.4,WH)}
 if(o.val)s+=TC(x,y+4,o.val,o.vz||11,WH);
 if(l)s+=TC(x+(o.mod?-2:0),y+r+(o.ly||15),l,o.lz||11,INK)+(o.mod?C(x+tw(l,o.lz||11)/2+3,y+r+(o.ly||15)-4,2.4,o.mc||CY):'');
 return s}
export function hero(x,y,r,v,c,val,unit,l,o={}){let s=C(x,y+6,r,'#000','opacity=".5" filter="url(#sh)"')+C(x,y,r,'#111014')+C(x,y,r-.5,'none','stroke="#fff" stroke-opacity=".09"');
 const N=o.ticks||49;for(let i=0;i<N;i++){const t=i/(N-1),on=o.bip?(v>.5?t>=.5&&t<=v:t<=.5&&t>=v):t<=v,[a,b]=po(x,y,r-5,A(t)),[d,e]=po(x,y,r-(i%12?10.5:13),A(t));s+=P(`M${n(a)} ${n(b)}L${n(d)} ${n(e)}`,on?c:'#55535c',1.5)}
 const q=r*.7;s+=C(x,y,q,lgU(0,y-q,0,y+q,[[0,'#2e2c33'],[1,'#17161a']]))+P(arc(x,y,q,-140,140),'#5f5d67',1);
 s+=P(arc(x,y,q-3.5,o.bip?0:-140,A(v)),c,3);const[a,b]=po(x,y,q+2,A(v)),[d,e]=po(x,y,r-4,A(v));s+=P(`M${n(a)} ${n(b)}L${n(d)} ${n(e)}`,WH,2.6);
 if(o.mod){const[m0,m1]=o.mod,mc=o.mc||CY;s+=P(arc(x,y,r+5,-140,140),'#fff',1,'opacity=".07"')+P(arc(x,y,r+5,A(m0),A(m1)),mc,2.2);const[g,h]=po(x,y,r+5,A(o.live??m1));s+=C(g,h,3,WH)}
 s+=TC(x,y+r*.09,val,r*.36,WH,{w:700})+(unit?TC(x,y+r*.32,unit,Math.max(9,r*.17),Q):'')+(l?TC(x,y+r*.63,l,Math.max(9.5,r*.18),c):'');return s}
export function drop(x,y,w,t,o={}){const h=o.h||25;return R(x,y,w,h,6.5,lgU(0,y,0,y+h,[[0,'#302e36'],[1,'#242229']]))+R(x+.5,y+.5,w-1,h-1,6,'none','stroke="#fff" stroke-opacity=".1"')+(o.i?ic(o.i,x+15,y+h/2,o.c||Q,.78,1.6):'')+(o.k?T(x+10,y+h/2+4.2,o.k,11.5,o.c,{w:700}):'')+T(x+(o.i?28:o.k?25:10),y+h/2+4.200,t,11.5,INK)+(o.no?'':tri(x+w-13,y+h/2,Q))}
export function btn(x,y,w,t,o={}){const h=o.h||25,on=o.on,c=o.c||IV;return R(x,y,w,h,6.500,on?c:'#29272e',on?'fill-opacity=".26"':'')+R(x+.5,y+.5,w-1,h-1,6,'none',`stroke="${on?c:'#fff'}" stroke-opacity="${on?.85:.1}"`)+(o.i?ic(o.i,x+w/2,y+h/2,on?(o.ic||c):Q,.78,1.6):TC(x+w/2,y+h/2+4,t,o.z||11,on?WH:INK))}
export const tog=(x,y,on,c=IV)=>R(x,y,22,12,6,on?c:'#121115',on?'fill-opacity=".45"':'')+R(x+.5,y+.5,21,11,5.5,'none',`stroke="${on?c:'#55535c'}"`)+C(x+(on?16:6),y+6,3.900,on?WH:'#77747f');
// value slot with a filled ground (ST Guitar, ST Bass)
export function field(x,y,w,l,v,u,t,c,o={}){const h=o.h||24;const cp=def(i=>`<clipPath id="${i}"><rect x="${n(x)}" y="${n(y)}" width="${n(w)}" height="${h}" rx="6.5"/></clipPath>`),x0=o.bip?x+w/2:x,x1=x+w*t,a=Math.min(x0,x1),b=Math.max(x0,x1);
 return(l?T(x+1,y-7,l,o.lz||11,Q):'')+R(x,y,w,h,6.5,'#0f0e11')+G(R(a,y,Math.max(b-a,2),h,0,c,'fill-opacity=".24"')+R(a,y+h-2,Math.max(b-a,2),2,0,c),`clip-path="url(#${cp})"`)+R(x+.5,y+.5,w-1,h-1,6,'none','stroke="#fff" stroke-opacity=".09"')+T(x+9,y+h/2+4,`${v}${u?`<tspan fill="${Q}"> ${u}</tspan>`:''}`,11.5,WH)}
// contour copies of a curve towards its base: the family's signature
export function layers(p,by,c,o={}){const N=o.n||5;let s=F(ln(p)+`L${n(p[p.length-1][0])} ${n(by)}L${n(p[0][0])} ${n(by)}Z`,o.g||lgU(0,Math.min(...p.map(q=>q[1])),0,by+.1,[[0,c,o.f??.3],[1,c,.03]]));
 for(let i=1;i<=N;i++){const k=1-i/(N+1);s+=P(ln(p.map(q=>[q[0],by+(q[1]-by)*k])),c,.8,O(.42*k+.06))}return s+P(ln(p),o.lc||c,o.w||2)}
// ---- sources
export const TB={
 vowel:(p,t)=>{let s=0;for(let k=1;k<22;k++)s-=Math.sin(TAU*k*(p+.5))/k*(.5+2.1*gauss(k,2.5+11*t,2.6));return Math.tanh(s*.75)},
 glass:(p,t)=>Math.sin(TAU*p+(.2+3.300*t)*Math.sin(TAU*2*p+t*1.2))*.95,
 fold:(p,t)=>{const g=(Math.sin(TAU*p)+.55*t*Math.sin(TAU*3*p+t*2))*(1+2.6*t);return Math.sin(g*1.35)*.95},
 saw:(p,t)=>{let s=0;for(let k=1;k<18;k++)s+=Math.sin(TAU*k*p)/k*Math.exp(-k*(1-t)*.5)*(k%2||t<.5?1:1.2-t*.4);return s*.72}};
// a wavetable in relief: frames stacked back to front, the one being read lit
export function table(x,y,w,h,fn,c,pos,o={}){const N=o.n||17,sx=w*(o.sx||.2),sy=h*(o.sy||.5),a=(h-sy)*(o.amp||.4),S=o.s||90;let s='';
 for(let i=N-1;i>=0;i--){const t=i/(N-1),k=1-t*.14,x0=x+sx*t+(w-sx)*(1-k)*.5,y0=y+h-a*1.25-sy*t,p=[];for(let j=0;j<=S;j++)p.push([x0+(w-sx)*k*j/S,y0-fn(j/S,t)*a*k]);
  const cur=i===Math.round(pos*(N-1));s+=F(ln(p)+`L${n(p[S][0])} ${n(y0+a*1.1)}L${n(p[0][0])} ${n(y0+a*1.1)}Z`,o.bg||'#0f0e11','opacity=".62"');
  if(cur)s+=F(ln(p)+`L${n(p[S][0])} ${n(y0)}L${n(p[0][0])} ${n(y0)}Z`,c,'opacity=".28"')+P(ln(p),c,5,'opacity=".25"');s+=P(ln(p),cur?(o.hot||WH):c,cur?1.9:.9,O(cur?1:.62-.4*t))}
 return s}
export const wave=(x,y,w,h,fn,t,c,o={})=>{let s='';const S=100,cy=o.cyc||1;for(let i=o.n||4;i>=0;i--){const p=[],k=1-i*.2;for(let j=0;j<=S;j++)p.push([x+w*j/S,y+h/2-fn((j/S*cy)%1,clamp(t-i*.08))*h*.44*k]);s+=P(ln(p),c,i?.8:o.w||1.9,O(i?.4-.07*i:1))}return s};
export function env(x,y,w,h,[a,d,su,r],c,o={}){const hold=o.hold??.2,tw=a+d+hold+r,X=t=>x+w*t/tw,p=[],e=(t,q)=>(1-Math.exp(-q*t))/(1-Math.exp(-q)),by=y+h,N=16;
 for(let i=0;i<=N;i++)p.push([X(a*i/N),by-h*e(i/N,1.8)]);for(let i=1;i<=N;i++)p.push([X(a+d*i/N),by-h*(1-(1-su)*e(i/N,3))]);p.push([X(a+d+hold),by-h*su]);for(let i=1;i<=N;i++)p.push([X(a+d+hold+r*i/N),by-h*su*(1-e(i/N,3))]);
 let s=layers(p,by,c,{n:o.n||4,w:o.w});if(o.nodes!==false)[[X(a),y],[X(a+d),by-h*su],[X(a+d+hold),by-h*su],[X(tw),by]].forEach(q=>s+=C(q[0],q[1],3.6,'#19181c',`stroke="${c}" stroke-width="1.6"`));
 if(o.at){const q=p[Math.round(o.at*(p.length-1))];s+=C(q[0],q[1],8,c,'opacity=".25"')+C(q[0],q[1],3.6,WH)}return s}
export function lfo(x,y,w,h,k,c,o={}){const f={sine:p=>Math.sin(TAU*p),tri:p=>1-4*Math.abs(((p+.25)%1)-.5),ramp:p=>1-2*p,step:p=>[.9,.2,.6,-.5,.3,-.9,-.2,.7][Math.floor(p*7.999)],drift:p=>.55*Math.sin(TAU*p)+.3*Math.sin(TAU*2.7*p+1)+.2*Math.sin(TAU*5.300*p)}[k],my=y+h/2,S=72,p=[];for(let i=0;i<=S;i++)p.push([x+w*i/S,my-f(i/S)*h*.46]);
 let s='';for(let i=1;i<=3;i++)s+=P(ln(p.map(q=>[q[0],my+(q[1]-my)*(1-i*.25)])),c,.8,O(.4-.08*i));s+=F(ln(p)+`L${n(x+w)} ${n(my)}L${n(x)} ${n(my)}Z`,c,'opacity=".14"')+P(ln(p),c,o.w||1.9);const q=p[Math.round((o.at??.3)*S)];return s+C(q[0],q[1],7,c,'opacity=".28"')+C(q[0],q[1],3.4,WH)}
export const sock=(x,y,c)=>C(x,y,8.2,'#131216')+C(x,y,6,'none',`stroke="${c}" stroke-width="1.7"`)+C(x,y,2.500,c);
// modulation tile with its socket above and name below (ModulationStrip, silk)
export function tile(x,y,k,c,l,o={}){const w=o.w||76,h=o.h||60;let s=R(x,y,w,h,8,'#1f1d23','fill-opacity=".95"')+R(x+.5,y+.5,w-1,h-1,7.5,'none','stroke="#fff" stroke-opacity=".12"');
 if(k==='env')s+=env(x+9,y+11,w-18,h-21,o.e||[.12,.3,.55,.35],c,{nodes:false,n:3,w:1.8,at:o.at??.5});else if(k==='macro'){const yy=y+h-9-(h-18)*o.v;s+=P(`M${x+w/2} ${y+9}V${y+h-9}`,'#0c0b0e',4)+P(`M${x+w/2} ${n(yy)}V${y+h-9}`,c,3)+R(x+w/2-9,yy-4,18,8,4,'#4a4752','stroke="#8d8a96" stroke-width=".8"')+P(`M${x+w/2-3} ${n(yy)}h6`,WH,1.5)}
 else s+=lfo(x+9,y+9,w-18,h-18,k,c,{at:o.at});
 return s+sock(x+w/2,y-12,c)+TC(x+w/2-6,y+h+17,l,11,INK)+tri(x+w/2+tw(l,11)/2+5,y+h+13,Q)}
export const trail=(x0,y0,x1,y1,c,b=40)=>P(`M${n(x0)} ${n(y0)}C${n(x0)} ${n(y0-b)} ${n(x1)} ${n(y1+b)} ${n(x1)} ${n(y1)}`,c,5,'opacity=".12"')+P(`M${n(x0)} ${n(y0)}C${n(x0)} ${n(y0-b)} ${n(x1)} ${n(y1+b)} ${n(x1)} ${n(y1)}`,c,1.3,'opacity=".85"')+C(x1,y1,2.8,c);
const BK=[1,3,6,8,10];export const NN=['C','C#','D','D#','E','F','F#','G','G#','A','A#','B'];
export function keys(x,y,w,h,m0,oct,lit={},o={}){const ww=w/(oct*7),wh=[0,2,4,5,7,9,11];let s='',b='';for(let i=0;i<oct*7;i++){const m=m0+12*Math.floor(i/7)+wh[i%7],c=lit[m],X=x+i*ww;s+=R(X+.6,y,ww-1.2,h,3,c?lgU(0,y,0,y+h,[[0,c,.55],[1,c]]):lgU(0,y,0,y+h,[[0,'#211f25'],[1,'#2e2c33']]));if(i%7===0)s+=TC(X+ww/2,y+h-7,'C'+(m/12-2),9,c?'#19181c':DIM)}
 for(let i=0;i<oct*12;i++)if(BK.includes(i%12)){const m=m0+i,wi=Math.floor(i/12)*7+[0,1,1,2,2,3,4,4,5,5,6,6][i%12],X=x+wi*ww-ww*.3,c=lit[m];b+=R(X,y-1,ww*.6,h*.62,2.500,c||'#100f13','stroke="#08070a" stroke-width="1"')}return s+b}
export const held=(x,y,ns)=>ns.map(([t,c],i)=>C(x+i*38,y-4,3,c)+T(x+7+i*38,y,t,11.5,INK)).join('');
export function contours(f,x0,y0,x1,y1,st,lv){const nx=Math.round((x1-x0)/st),ny=Math.round((y1-y0)/st),g=[];for(let j=0;j<=ny;j++){g[j]=[];for(let i=0;i<=nx;i++)g[j][i]=f(x0+i*st,y0+j*st)}
 return lv.map(L=>{const m=new Map(),segs=[];const add=(a,b)=>{const s=[a,b];segs.push(s);[a,b].forEach(q=>{const k=n(q[0])+','+n(q[1]);(m.get(k)||m.set(k,[]).get(k)).push(s)})};
  for(let j=0;j<ny;j++)for(let i=0;i<nx;i++){const a=g[j][i],b=g[j][i+1],c=g[j+1][i+1],d=g[j+1][i],X=x0+i*st,Y=y0+j*st,I=(p,q)=>clamp((L-p)/(q-p)),e=[];if((a>L)!==(b>L))e.push([X+st*I(a,b),Y]);if((b>L)!==(c>L))e.push([X+st,Y+st*I(b,c)]);if((d>L)!==(c>L))e.push([X+st*I(d,c),Y+st]);if((a>L)!==(d>L))e.push([X,Y+st*I(a,d)]);if(e.length>=2)add(e[0],e[1]);if(e.length===4)add(e[2],e[3])}
  const used=new Set();let d='';const key=q=>n(q[0])+','+n(q[1]);for(const s of segs){if(used.has(s))continue;used.add(s);const c=[...s];for(const end of[1,0])for(;;){const q=end?c[c.length-1]:c[0],nx=(m.get(key(q))||[]).find(z=>!used.has(z));if(!nx)break;used.add(nx);const o=key(nx[0])===key(q)?nx[1]:nx[0];end?c.push(o):c.unshift(o)}if(c.length>5)d+=sm(c.filter((_,i)=>i%3===0||i===c.length-1))}return{L,d}})}
export const osc=(k)=>({A:OR,B:PU,C:BL})[k];
export const getDefs=()=>defs;
