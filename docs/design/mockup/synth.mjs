// ST Synth: one window, three views (Home, Chord, Blend). 1280 x 800.
import * as k from './kit.mjs';
const{OR,PU,BL,CY,YE,GR,PK,IV,WH,INK,Q,DIM,n,lerp,clamp,TAU,gauss,rng,tw,T,TC,TR,R,C,P,F,O,G,ln,sm,fade,po,arc,A,lgU,rgU,def,ic,tri,dots,well,knob,hero,field,layers,TB,table,wave,env,lfo,keys,contours,NN,getDefs}=k;
export const W=1280,H=800;
const SRC=[['A',OR,'Vowel Fold','wt','Wavetable'],['B',PU,'Glass Choir','spec','Spectral'],['C',BL,'Dust','grain','Granular'],['D',GR,'Felt Room','sample','Sample']];
// ---- compact controls for dense pages
const card=(x,y,w,h,o={})=>R(x,y+3,w,h,9,'#000','opacity=".32" filter="url(#sh4)"')+R(x,y,w,h,9,lgU(0,y,0,y+h,[[0,'#29272e'],[1,'#1b1a1f']]))+R(x+.5,y+.5,w-1,h-1,8.500,'none',`stroke="${lgU(0,y,0,y+h,[[0,o.c||'#8a8794',o.c?.6:.42],[.35,'#6a6773',.24],[1,'#55525c',.22]])}"`);
const cardBar=(x,y,w,h=28)=>F(`M${x} ${y+h}V${y+9}A9 9 0 0 1 ${x+9} ${y}H${x+w-9}A9 9 0 0 1 ${x+w} ${y+9}V${y+h}Z`,'#fff','opacity=".035"')+R(x,y+h-1,w,1,0,'#000','opacity=".35"');
// How the window holds together. cards: every panel on its own. The others are studies: see connected.mjs
export const look={card,bar:cardBar,display:well,behind:()=>'',front:()=>''};
const pan=(...a)=>look.card(...a),bar=(...a)=>look.bar(...a);
const pw=(x,y,c,on=1)=>C(x,y,6.500,on?c:'#121115',on?'fill-opacity=".25"':'')+C(x,y,6,'none',`stroke="${on?c:'#55535c'}" stroke-width="1.4"`)+(on?C(x,y,2.500,c):'');
const dd=(x,y,w,t,o={})=>{const h=o.h||20;return R(x,y,w,h,5.500,'#131216',`stroke="#fff" stroke-opacity=".08"`)+(o.i?ic(o.i,x+12,y+h/2,o.c||Q,.66,1.5):'')+T(x+(o.i?22:8),y+h/2+3.8,t,o.z||10.500,o.tc||INK)+tri(x+w-10,y+h/2,Q)};
const step=(x,y,w,t,o={})=>R(x,y,w,20,5.500,'#131216','stroke="#fff" stroke-opacity=".08"')+ic('left',x+9,y+10,Q,.6,1.4)+TC(x+w/2,y+14,t,o.z||11,WH)+ic('right',x+w-9,y+10,Q,.6,1.4);
const bt=(x,y,w,t,o={})=>{const h=o.h||20,c=o.c||IV;return R(x,y,w,h,5.500,o.on?c:'#131216',o.on?'fill-opacity=".24"':'')+R(x+.5,y+.5,w-1,h-1,5,'none',`stroke="${o.on?c:'#fff'}" stroke-opacity="${o.on?.8:.09}"`)+(o.i?ic(o.i,x+w/2,y+h/2,o.on?WH:Q,.66,1.5):TC(x+w/2,y+h/2+3.7,t,o.z||10.500,o.on?WH:Q))};
const num=(x,y,l,v)=>T(x,y,`<tspan fill="${Q}" font-weight="500">${l}</tspan> ${v}`,10.500,WH);
const K=(x,y,v,c,l,o={})=>knob(x,y,o.r||15,v,c,l,{lz:10,ly:13,...o});
const tg=(x,y,on,c=CY)=>R(x,y,20,11,5.500,on?c:'#121115',on?'fill-opacity=".45"':'')+R(x+.5,y+.5,19,10,5,'none',`stroke="${on?c:'#55535c'}"`)+C(x+(on?14.500:5.500),y+5.500,3.500,on?WH:'#77747f');
const ring=(x,y,c,on)=>C(x,y,5,'#131216',`stroke="${on?c:'#55535c'}" stroke-width="1.5"`)+(on?C(x,y,2,c):'');
const clip=(x,y,w,h,s,r=7)=>G(s,`clip-path="url(#${def(i=>`<clipPath id="${i}"><rect x="${n(x)}" y="${n(y)}" width="${n(w)}" height="${n(h)}" rx="${r}"/></clipPath>`)})"`);
const grid=(x,y,w,h,a,b)=>{let s='';for(let i=1;i<a;i++)s+=P(`M${n(x+w*i/a)} ${y+3}v${h-6}`,'#fff',1,`opacity="${i%4?.04:.1}"`);for(let i=1;i<b;i++)s+=P(`M${x+3} ${n(y+h*i/b)}h${w-6}`,'#fff',1,'opacity=".045"');return s};
const samp=(x,y,w,h,c,seed,o={})=>{const r=rng(seed),a=[],b=[],N=o.N||110;for(let i=0;i<=N;i++){const t=i/N,v=(1-Math.exp(-t*60))*Math.exp(-t*(o.d||2.4))*(.35+.65*r())*(1+.5*Math.sin(t*30));a.push([x+w*t,y+h/2-h*.42*clamp(v)]);b.push([x+w*t,y+h/2+h*.42*clamp(v*(.8+.3*r()))])}return F(ln(a)+[...b].reverse().map(q=>`L${n(q[0])} ${n(q[1])}`).join('')+'Z',c,'opacity=".32"')+P(ln(a),c,1.2)+P(ln(b),c,1.2)};

function frame(view,preset,body,o={}){
 let s=R(0,0,W,H,0,lgU(0,0,0,H,[[0,'#232228'],[.4,'#17161a'],[1,'#0f0e11']]))+look.behind(view)+body+look.front(view);
 s+=R(0,0,W,43.500,0,lgU(0,0,0,43,[[0,'#1d1c20'],[1,'#161519']]))+R(0,43,W,1,0,'#fff','opacity=".07"');
 s+=F('M0 0H133C117 1 117 30 97 30H12A12 12 0 0 1 0 18Z',lgU(0,0,0,30,[[0,'#232227'],[1,'#2b2a30']]))+P('M133 0C117 1 117 30 97 30H12A12 12 0 0 1 0 18','#fff',1,'opacity=".12"');
 s+=C(15.500,12.500,6,'none',`stroke="${WH}" stroke-width="1.7"`)+C(20.500,17,6,'none',`stroke="${WH}" stroke-width="1.7"`)+T(33,19.700,`ST <tspan fill="${Q}" font-weight="500">Synth</tspan>`,12.500,WH,{w:700});
 [['Home','home'],['Chord','chord'],['Blend','blend']].forEach(([t,i],j)=>{const x=158+j*88,on=view===t;if(on)s+=R(x,7,82,29,8,lgU(0,7,0,36,[[0,'#3a3841'],[1,'#29272e']]))+R(x+.5,7.500,81,28,7.500,'none','stroke="#fff" stroke-opacity=".16"')+P(lnU(x+20,x+62,43),WH,2);s+=ic(i,x+19,21.500,on?WH:Q,.8,1.6)+T(x+33,25.800,t,12.500,on?WH:Q)});
 s+=ic('undo',452,22,Q,.9)+ic('redo',482,22,'#6d6a76',.9)+T(510,26.300,`A<tspan fill="#77747f">/B</tspan>`,12,WH)+T(545,26.300,'Copy',12,INK);
 s+=R(596,8,316,28,8,'#0f0e11')+R(596.500,8.500,315,27,7.500,'none','stroke="#fff" stroke-opacity=".07"')+ic('left',612,22,INK,.9)+TC(754,26.400,preset,13,WH)+C(754+tw(preset,13)/2+9,22.500,2.500,IV)+ic('right',896,22,INK,.9)+T(928,26.300,'Save',12,INK);
 {const p=[];for(let i=0;i<=90;i++){const t=i/90;p.push([984+110*t,22+9*Math.sin(t*31)*Math.sin(t*3.100)*(.6+.4*Math.sin(t*90))])}s+=well(978,8,122,28)+P(ln(p),IV,1.2,'opacity=".85"')}
 s+=[14,24].map((y,i)=>R(1112,y,76,5,2.500,'#0c0b0e')+R(1112,y,[56,51][i],5,2.500,lgU(1112,0,1188,0,[[0,GR],[.8,YE]]))).join('')+P('M1172 11v21',WH,1.4,'opacity=".7"');
 s+=ic('rows',1216,22,INK,.9)+ic('sliders',1250,22,INK,.9);
 s+=kb(o.lit,o.oct)+R(0,752,W,48,0,lgU(0,752,0,800,[[0,'#1c1b1f'],[1,'#141317']]))+R(0,752,W,1,0,'#fff','opacity=".07"');
 let x=28;[['Voices','8',1],['Mode','Poly',1],['Glide','40 ms'],['Bend','±2'],['Tuning','440 Hz'],['Oversampling','2x',1]].forEach(([a,b,d])=>{s+=T(x,780.500,`<tspan fill="${Q}" font-weight="500">${a}</tspan> ${b}`,12,WH);x+=tw(a+' '+b,12)+(d?11:0);if(d){s+=tri(x,776.500,Q);x+=5}x+=28});
 x=1246;[['Playing',o.playing||'4'],['CPU','6%'],['Out','−3.0 dB']].reverse().forEach(([a,b])=>{s+=TR(x,780.500,`<tspan fill="${Q}" font-weight="500">${a}</tspan> ${b}`,12,WH);x-=tw(a+' '+b,12)+28});
 s+=P('M1266 794l8-8M1270.500 794l3.500-3.500','#77747f',1);
 return`<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 ${W} ${H}" width="${W}" height="${H}" role="img" aria-label="ST Synth, ${view} view" style="display: block; font-family: Inter, sans-serif"><defs><filter id="sh" x="-40%" y="-40%" width="180%" height="190%"><feGaussianBlur stdDeviation="9"></feGaussianBlur></filter><filter id="sh4" x="-40%" y="-40%" width="180%" height="180%"><feGaussianBlur stdDeviation="3.5"></feGaussianBlur></filter>${getDefs()}</defs>${s}</svg>`}
const lnU=(a,b,y)=>`M${a} ${y}H${b}`;
// wheels, clip, arp and keys: the same on every view
function kb(lit={}){let s='';[[14,.5],[38,.25]].forEach(([x,v])=>{s+=R(x,668,19,74,6,'#0f0e11','stroke="#fff" stroke-opacity=".07"');for(let i=1;i<10;i++){const y=668+74*(.5-.5*Math.cos(Math.PI*i/10));s+=P(`M${x+4} ${n(y)}h11`,'#fff',1,O(.05+.12*Math.sin(Math.PI*i/10)))}s+=R(x+2,668+66*(1-v)-2,15,11,3,'#4a4752','stroke="#a5a2ae" stroke-width=".7"')});
 s+=pan(66,666,140,78);[['Clip',0,'B, 4 bars'],['Arp',1,'Up, 1/16'],['Scale',1,'A minor']].forEach(([t,on,v],i)=>{const y=676+i*22;s+=tg(76,y,on,IV)+T(102,y+9.500,t,11,on?WH:Q)+TR(188,y+9.500,v,10.500,on?INK:DIM)+tri(197,y+6,Q)});
 return s+keys(214,667,1054,77,24,6,lit)}

// ---------------------------------------------------------------- Home
export function home(){let s='';const X=[138,516,894],w=374,y=50,h=286;
 // sub
 s+=pan(12,y,120,120)+bar(12,y,120)+pw(27,y+14,IV)+T(40,y+18,'Sub',11.500,WH)+TR(124,y+18,'−1 oct',10,Q);
 [p=>Math.sin(TAU*p),p=>1-4*Math.abs(((p+.25)%1)-.5),p=>1-2*p,p=>p<.5?.9:-.9].forEach((f,i)=>{const x=20+(i%2)*28,yy=y+36+Math.floor(i/2)*28,on=i===0,p=[];for(let j=0;j<=24;j++)p.push([x+5+j*.62,yy+12-f(j/24*.999)*5.500]);s+=R(x,yy,25,24,5,on?IV:'#131216',on?'fill-opacity=".2"':'')+R(x+.5,yy+.5,24,23,4.500,'none',`stroke="${on?IV:'#fff'}" stroke-opacity="${on?.8:.08}"`)+P(ln(p),on?WH:Q,1.3)});
 s+=K(102,y+56,.62,IV,'Level')+num(22,y+108,'To','Direct');
 // D sample
 {const yy=y+126;s+=pan(12,yy,120,160)+bar(12,yy,120)+pw(27,yy+14,GR)+T(40,yy+18,'D',11.500,GR,{w:700})+T(53,yy+18,'Sample',11,WH)+tri(121,yy+14,Q);s+=well(18,yy+33,108,52)+clip(18,yy+33,108,52,samp(22,yy+45,100,42,GR,6,{N:60}))+T(24,yy+45,'Felt Room',9.500,INK)+P(`M34 ${yy+52}v28`,WH,1.3);
  s+=K(38,yy+109,.35,GR,'Start')+K(76-4,yy+109,.6,GR,'Tone')+K(106,yy+109,.55,GR,'Level')+num(22,yy+151,'Oct','0')+bt(96,yy+140,28,'F2',{h:15,z:9.500})}
 // A B C
 const fnA=TB.vowel;SRC.slice(0,3).forEach(([l,c,nm,icn,ty],i)=>{const x=X[i];
  s+=pan(x,y,w,h)+bar(x,y,w)+pw(x+15,y+14,c)+T(x+28,y+18.500,l,13,c,{w:700})+dd(x+44,y+4,102,ty,{i:icn,c})+step(x+152,y+4,136,nm)+dd(x+294,y+4,72,['Filter 1','F1 + F2','Filter 2'][i],{z:10});
  // pitch line
  const pt=[['0','0','0','2'],['+1','0','−4','0'],['−1','+7','0','0']][i];['Octave','Semi','Fine','Coarse'].forEach((t,j)=>s+=R(x+8+j*90,y+34,87,18,5,'#131216','stroke="#fff" stroke-opacity=".06"')+T(x+16+j*90,y+46.800,t,10,Q,{w:500})+TR(x+88+j*90,y+46.800,pt[j],10.500,WH));
  // display
  const dx=x+8,dy=y+57,dw=w-16,dh=112,pos=[.55,.42,.3][i];s+=look.display(dx,dy,dw,dh);
  if(i===0)s+=clip(dx,dy,dw,dh,table(dx+34,dy+6,dw-76,dh-4,TB.vowel,c,pos,{n:26,s:130,sx:.22,sy:.55,amp:.62}));
  if(i===1){const r=rng(8),N=74;let g='';for(let t=6;t>=0;t--)for(let q=0;q<N;q++){const v=clamp((.95/(1+q*.045)**1.1)*(.35+.65*Math.abs(Math.sin(q*(.71+t*.012)+q*q*.013)))*(.75+.35*r()));if(t%2===0)g+=P(`M${n(dx+18+q*4.250+t*2.500)} ${n(dy+dh-10-t*5)}v${n(-(dh-34)*v*(1-t*.05))}`,t?c:'#c9a4ff',t?1:2.300,`opacity="${n(t?.34-.035*t:.95)}" stroke-linecap="butt"`)}s+=clip(dx,dy,dw,dh,g)}
  if(i===2)s+=clip(dx,dy,dw,dh,samp(dx+4,dy+4,dw-24,dh-6,c,21,{N:170,d:1.5})+R(dx+96,dy,74,dh,0,c,'opacity=".14"')+P(`M${dx+96} ${dy}v${dh}M${dx+170} ${dy}v${dh}`,c,1,'opacity=".7"')+P(`M${dx+131} ${dy}v${dh}`,WH,1.5));
  // position edge slider, as wide as the display is tall
  const ex=dx+dw-11;s+=R(ex,dy+20,5,dh-28,2.500,'#26242b')+R(ex,dy+20+(dh-28)*(1-pos),5,(dh-28)*pos,2.500,c,'opacity=".75"')+R(ex-3,dy+17+(dh-28)*(1-pos),11,6,3,WH);
  s+=T(dx+40,dy+17.500,['141 / 256','74 partials','48 ms'][i],10,Q,{x:'stroke="#0f0e11" stroke-width="4" paint-order="stroke" stroke-linejoin="round"'})+ic('pen',dx+dw-14,dy+11,Q,.62)+bt(dx+7,dy+6,26,['3D','3D','Fwd'][i],{h:15,z:9,on:i<2});
  // controls
  const r1=y+191,r2=y+246,kx=[30,82,134,186,238],mod=i===0?{mod:[.32,.78],mc:CY,live:.64}:{},cap=[['Position','Unison','Detune','Blend','Phase'],['Position','Unison','Detune','Blend','Phase'],['Scan','Grains','Size','Spray','Phase']][i],vv=[[.55,0,.3,.7,.5],[.42,0,.22,.6,.25],[.36,0,.45,.62,.8]][i];
  cap.forEach((t,j)=>{if(j===1){s+=R(x+kx[1]-19,r1-11,38,22,6,'#131216','stroke="#fff" stroke-opacity=".08"')+TC(x+kx[1]-4,r1+4,[5,3,24][i],12,WH)+P(`M${x+kx[1]+9} ${r1-2}l3-3 3 3M${x+kx[1]+9} ${r1+2}l3 3 3-3`,Q,1.2)+TC(x+kx[1],r1+28,t,10,INK)}else s+=K(x+kx[j],r1,vv[j],c,t,j===0?mod:(i===2&&j===3?{mod:[.4,.8],mc:PK,live:.5}:{}))});
  s+=fade(x+276,y+176,x+276,y+278)+K(x+305,r1,.5,c,'Pan',{bip:1})+K(x+305,r2,[.78,.6,.55][i],c,'Level')+[0,1].map(j=>{const v=[[.72,.64],[.5,.58],[.44,.4]][i][j];return R(x+340+j*8,r1-15,5,r2-r1+30,2.500,'#0c0b0e')+R(x+340+j*8,r1-15+(r2-r1+30)*(1-v),5,(r2-r1+30)*v,2.500,c,'opacity=".8"')}).join('');
  const wp=[['Bend','Sync'],['Smear','Stretch'],['Low Cut','FM from A']][i],wv=[[.38,.2],[.55,.32],[.3,.46]][i];[0,1].forEach(j=>{const a=x+8+j*133;s+=R(a,r2-21,129,46,7,'#131216','opacity=".7"')+K(a+21,r2+2,wv[j],c,null,{r:14,...(i===1&&j===0?{mod:[.3,.7],mc:YE,live:.45}:{})})+T(a+43,r2-6,'Warp '+(j+1),9.500,Q)+dd(a+41,r2,84,wp[j],{h:18,z:10})})
 });
 // ---- row 2: filters, envelopes, LFOs
 const Y=342,HH=206;
 const FL=[[12,'Low Pass 24','lp',1,['A','B'],[.62,.45,.3,1,.5]],[264,'Vowel','bp',1,['B','C','D'],[.44,.6,.15,.8,.35]]];FL.forEach(([x,nm,icn,on,rt,v],i)=>{const w=246;s+=pan(x,Y,w,HH)+bar(x,Y,w)+pw(x+15,Y+14,IV)+T(x+28,Y+18,'Filter '+(i+1),11.500,WH)+dd(x+82,Y+4,156,nm,{i:icn,c:IV});
  const q=[];for(let m=0;m<=90;m++){const t=m/90;q.push([x+8+(w-16)*t,Y+110-66*(i?(.72*gauss(t,.2,.06)+.95*gauss(t,.42,.05)+.6*gauss(t,.72,.06)+.05):(.6/(1+Math.exp((t-.62)*30))+.42*gauss(t,.57,.05)))])}
  s+=look.display(x+8,Y+34,w-16,78)+clip(x+8,Y+34,w-16,78,grid(x+8,Y+34,w-16,78,8,4)+layers(q,Y+112,IV,{n:4,w:1.8,f:.22}));const pk=q[i?38:52];s+=C(pk[0],pk[1],9,CY,'opacity=".22"')+C(pk[0],pk[1],4.500,'#19181c',`stroke="${WH}" stroke-width="1.8"`);
  ['A','B','C','D','Sub',i?'F1':'F2'].forEach((t,j)=>{const c={A:OR,B:PU,C:BL,D:GR}[t]||IV;s+=bt(x+8+j*38.600,Y+118,36.500,t,{h:17,z:10,on:rt.includes(t),c})});
  ['Cutoff','Reso','Drive','Mix','Keys'].forEach((t,j)=>s+=K(x+30+j*46.500,Y+163,v[j],IV,t,j===0?{mod:i?[.3,.7]:[.4,.85],mc:i?YE:CY,live:i?.55:.7}:{}))});
 // envelopes
 {const x=516,w=330;s+=pan(x,Y,w,HH)+bar(x,Y,w);['Amp','Env 2','Env 3','Env 4'].forEach((t,i)=>{const a=x+4+i*81;if(i===1)s+=R(a,Y+3,78,23,6,'#3a3841')+R(a+.5,Y+3.500,77,22,5.500,'none','stroke="#fff" stroke-opacity=".12"');s+=T(a+10,Y+18,t,11,i===1?WH:Q)+ring(a+65,Y+14,YE,i<2)});
  s+=look.display(x+8,Y+34,w-16,96)+grid(x+8,Y+34,w-16,96,12,4)+env(x+16,Y+43,w-34,82,[.08,.3,.5,.42],YE,{at:.42,n:6,hold:.22});
  ['Attack','Hold','Decay','Sustain','Release'].forEach((t,i)=>{const a=x+38+i*63.500;s+=K(a,Y+153,[.2,0.02,.42,.5,.55][i],YE,null,{r:13})+TC(a,Y+182,t,10,INK)+TC(a,Y+196,['12 ms','0 ms','340 ms','−6 dB','0.9 s'][i],10,Q)})}
 // LFOs
 {const x=852,w=416;s+=pan(x,Y,w,HH)+bar(x,Y,w);for(let i=0;i<8;i++){const a=x+4+(i?16:0)+i*49;if(i===0)s+=R(a,Y+3,63,23,6,'#3a3841')+R(a+.5,Y+3.500,62,22,5.500,'none','stroke="#fff" stroke-opacity=".12"');s+=T(a+8,Y+18,i?String(i+1):'LFO 1',11,i?Q:WH);s+=ring(a+(i?32:52),Y+14,[CY,PK][i]||CY,i<3)}
  const wx=x+8,wy=Y+34,ww=300,wh=96;s+=look.display(wx,wy,ww,wh)+grid(wx,wy,ww,wh,16,4);
  const N=[[0,.12],[.14,.95],[.3,.32],[.44,.6],[.56,.6],[.68,.98],[.84,.2],[1,.12]],pp=[];for(let i=0;i<N.length-1;i++)for(let j=0;j<14;j++){const t=j/14,e=i%3===1?1-(1-t)**2.4:i%3===2?t**1.8:t*t*(3-2*t);pp.push([lerp(N[i][0],N[i+1][0],t),lerp(N[i][1],N[i+1][1],e)])}pp.push(N[7]);const M=q=>[wx+10+(ww-20)*q[0],wy+wh-8-(wh-18)*q[1]];
  s+=layers(pp.map(M),wy+wh-8,CY,{n:5,w:2,f:.3});N.forEach(q=>{const[a,b]=M(q);s+=C(a,b,3.500,'#19181c',`stroke="${CY}" stroke-width="1.6"`)});[.2,.31,.46,.62].forEach((t,i)=>{const q=M(pp[Math.round(t*98)]);s+=C(...q,i===3?8:5,WH,O(i===3?.2:.12))+C(...q,i===3?3.600:2.600,WH,O(i===3?1:.6))});
  const c=x+314;s+=dd(c,Y+34,94,'Drawn')+dd(c,Y+58,94,'Retrigger')+dd(c,Y+82,94,'Grid 16')+T(c+2,Y+121,'Per voice',10.500,INK)+tg(c+73,Y+112,1,CY);
  [['Rate','1/4 D',.5],['Rise','0 ms',.02],['Delay','0 ms',.02],['Smooth','12%',.2],['Phase','90°',.25],['Stereo','30%',.35]].forEach(([t,v,q],i)=>{const a=x+40+i*67;s+=K(a,Y+153,q,CY,null,{r:13})+TC(a,Y+182,t,10,INK)+TC(a,Y+196,v,10,Q)})}
 // ---- row 3: macros, effects, voice
 const Z=554,ZH=104;
 {const x=12,w=498;s+=pan(x,Z,w,ZH)+T(x+12,Z+19,'Macros',11.500,WH)+TR(x+w-12,Z+19,'Matrix, 14 routes',10.500,Q);[['Open',.62,GR],['Motion',.35,YE],['Dirt',.18,PK],['Space',.74,BL],['Bite',.45,OR],['Air',.3,CY],['Macro 7',0,0],['Macro 8',0,0]].forEach(([t,v,c],i)=>{const a=x+36+i*61;s+=K(a,Z+53,v,c||'#77747f',null,{r:17,val:c?String(Math.round(v*100)):'',vz:10.500})+TC(a-(c?5:0),Z+88,t,10,c?INK:DIM)+(c?ring(a+tw(t,10)/2+5,Z+84.500,c,1):'')})}
 {const x=516,w=498;s+=pan(x,Z,w,ZH)+T(x+12,Z+19,'Effects',11.500,WH)+TR(x+w-12,Z+19,'Drag to reorder',10.500,Q);
  const fx=[['Drive',1,.4],['Chorus',1,.3],['Phaser',0,.3],['Delay',1,.25],['Reverb',1,.35],['EQ',1,1],['Comp',1,.6],['Width',0,.5]];fx.forEach(([t,on,v],i)=>{const a=x+10+i*60,b=Z+28,c=on?IV:'#6d6a76',W1=54,H1=40;s+=well(a,b,W1,H1,6);const mx=a+W1/2,my=b+H1/2;
   if(i===0)s+=wave(a+7,b+5,40,30,TB.fold,.8,c,{n:2,w:1.5});if(i===1)s+=[0,1,2].map(j=>wave(a+7,b+6+j*3-3,40,26,TB.glass,0,c,{n:0,w:j===1?1.5:.9})).join('');if(i===2)s+=[0,1,2].map(j=>P(sm([0,1,2,3,4].map(m=>[a+7+m*10,my+Math.sin(m*1.6+j*.7)*9])),c,j?.9:1.500,O(1-.3*j))).join('');if(i===3)s+=[0,1,2,3,4].map(j=>P(`M${a+9+j*9} ${b+32}v${n(-24*.68**j)}`,c,2.500,O(1-.16*j))).join('');if(i===4)s+=[0,1,2,3,4].map(j=>P(arc(mx,b+33,4+j*5.500,-65,65),c,1.2,O(1-.17*j))).join('');if(i===5)s+=P(sm([[a+6,my+4],[a+16,my+4],[a+22,my-6],[a+29,my+3],[a+38,my],[a+48,my-7]]),c,1.600);if(i===6)s+=P(`M${a+8} ${b+33}L${a+28} ${b+16}L${a+47} ${b+10}`,c,1.600)+C(a+28,b+16,2.500,WH);if(i===7)s+=P(`M${mx} ${b+33}L${a+10} ${b+10}M${mx} ${b+33}L${a+44} ${b+10}`,c,1.400)+P(arc(mx,b+33,18,-40,40),c,1.100);
   s+=C(a+5,Z+83.500,2.600,on?GR:'#55535c')+T(a+11,Z+87,t,10,on?INK:DIM)+R(a,Z+93,W1,3,1.500,'#0c0b0e')+R(a,Z+93,W1*v,3,1.500,c)})}
 {const x=1020,w=248;s+=pan(x,Z,w,ZH)+T(x+12,Z+19,'Voice',11.500,WH)+TR(x+w-96,Z+19,'Legato',10.500,Q)+tg(x+w-90,Z+10,0);
  s+=K(x+29,Z+47,.3,IV,'Glide')+K(x+77,Z+47,.24,IV,'Drift')+K(x+125,Z+47,.4,IV,'Spread');
  const vx=x+w-54;s+=well(vx-6,Z+12,48,48,6);const cv=[];for(let i=0;i<=20;i++){const t=i/20;cv.push([vx-2+40*t,Z+56-40*t**1.7])}s+=layers(cv,Z+58,IV,{n:3,w:1.6})+C(...cv[14],3,WH)+TC(vx+18,Z+74,'Velocity',10,INK);
  for(let i=0;i<8;i++)s+=C(x+15+i*14,Z+94,3.600,i<4?IV:'#131216',i<4?'':'stroke="#6d6a76" stroke-width="1"');s+=TR(x+w-12,Z+97.500,'4 of 8 voices',10,Q)}
 return frame('Home','Velvet Engine',s,{lit:{57:IV,64:IV,72:IV,79:IV}})}

// ---------------------------------------------------------------- Chord
export function chord(){let s='';const cx=640,cy=312,S=.905,q=v=>v*S;
 s+=F('M0 44H1280V665H0Z',rgU(cx,cy,430,[[0,'#6b5a3c',.28],[.55,'#4a3a5a',.13],[1,'#000',0]]));
 const held=[[9,'A',OR,.9],[0,'C',YE,.7],[4,'E',PK,.8],[7,'G',CY,.62]];
 const rg=(r,am,t)=>{const p=[];for(let i=0;i<=220;i++){const th=i/220*TAU;let v=0;held.forEach(([pc,,,l])=>{const d=Math.atan2(Math.sin(th-pc/12*TAU),Math.cos(th-pc/12*TAU));v+=l*Math.exp(-((d/.42)**2))});const w=Math.sin(th*6+t*5)*.4+Math.sin(th*9-t*7)*.3+Math.sin(th*4+t*3)*.45;p.push(po(cx,cy,r+am*(v*1.15+w*.38),i/220*360))}return ln(p)+'Z'};
 for(let i=0;i<32;i++){const t=i/31,r=lerp(250,560,t);s+=P(rg(r,lerp(12,36,t),t),lgU(cx-r,0,cx+r,0,[[0,'#8d8a96',0],[.2,'#a89a86',.32*(1-t)],[.8,'#a89a86',.32*(1-t)],[1,'#8d8a96',0]]),.9)}
 const R0=q(243);s+=C(cx,cy,R0,'#141317','fill-opacity=".92"')+C(cx,cy,R0,'none','stroke="#fff" stroke-opacity=".1"');
 for(let i=0;i<120;i++){const[a,b]=po(cx,cy,q(236),i*3),[c,d]=po(cx,cy,q(i%10?231:226),i*3);s+=P(`M${n(a)} ${n(b)}L${n(c)} ${n(d)}`,'#55535c',1)}
 // where the chord can go next, as quiet shapes behind the one held
 [[[5,9,0],BL],[[7,11,2],PU]].forEach(([p,c])=>{const pg=[...p].sort((a,b)=>a-b).map(j=>po(cx,cy,q(166),j*30));s+=P(ln(pg)+'Z',c,1.2,'opacity=".6" stroke-dasharray="2 5"')});
 const ch=[...held].sort((a,b)=>a[0]-b[0]).map(h=>po(cx,cy,q(166),h[0]*30));s+=F(ln(ch)+'Z',IV,'opacity=".05"')+P(ln(ch)+'Z',IV,1.4,'opacity=".65"');
 for(let pc=0;pc<12;pc++){const h=held.find(z=>z[0]===pc),[a,b]=po(cx,cy,q(205),pc*30),d=po(cx,cy,q(166),pc*30);s+=TC(a,b+(h?6:4.500),NN[pc].replace('#','♯'),h?16:12,h?WH:DIM,{w:h?700:500});if(h){const l=h[3];s+=P(arc(cx,cy,R0,pc*30-15*l,pc*30+15*l),h[2],8,'opacity=".28"')+P(arc(cx,cy,R0,pc*30-14*l,pc*30+14*l),h[2],3.500)+C(...d,12,h[2],'opacity=".2"')+C(...d,5.500,h[2])+C(...d,2,WH)}else s+=C(...d,2,'#55535c')}
 for(let j=9;j>=0;j--){const p=[];for(let i=0;i<=200;i++){const u=i/200;p.push(po(cx,cy,q(70+j*5.500)+10*TB.glass(u*3%1,.75-j*.07),u*360))}s+=P(ln(p)+'Z',j?IV:WH,j?.8:2,O(j?.5-.045*j:1))}
 s+=TC(cx,cy+3,'Am7',32,WH,{w:700})+TC(cx,cy+22,'A minor, i7',11,Q);
 // macros
 [[262,186,'Open','62',.62,GR,'Cutoff, Position'],[262,412,'Motion','35',.35,YE,'LFO depth, Drift'],[1018,186,'Dirt','18',.18,PK,'Drive, Fold'],[1018,412,'Space','74',.74,BL,'Reverb, Width']].forEach(([x,y,l,v,t,c,z])=>s+=hero(x,y,66,t,c,v,'%',l)+TC(x,y+86,z,11,Q));
 // chord engine, left; voicing, right
 const sec=(x,y,h,t)=>pan(x,y,148,h)+bar(x,y,148)+T(x+12,y+18,t,11.500,WH);
 s+=sec(12,50,216,'Harmony')+T(24,97,'One finger',11,INK)+tg(128,87,1,OR)+T(24,121,'Follow scale',11,INK)+tg(128,111,1,OR);
 s+=T(24,146,'Key',10.500,Q)+dd(24,152,124,'A minor')+T(24,190,'Colour',10.500,Q);['3','7','9','11'].forEach((t,i)=>s+=bt(24+i*31.500,196,29,t,{on:i===1,c:OR}));s+=T(24,234,'Next',10.500,Q)+bt(56,223,28,'F',{c:BL,on:1})+bt(88,223,28,'G',{c:PU,on:1})+bt(120,223,28,'Em');
 s+=sec(12,274,266,'Strum')+well(20,310,132,82);[0,1,2,3,4,5].forEach(i=>{const y=382-i*12.500,x=30+i*9;s+=R(x,y-3,142-x-(5-i)*4,6,3,OR,O(.4+.1*i))+R(x,y-3,2.500,6,1.200,WH)});
 s+=K(38,420,.28,OR,'Time')+K(86,420,.7,OR,'Lean')+K(134,420,.35,OR,'Loosen')+dd(24,464,124,'Low to high')+T(24,505,'Repeat',11,INK)+tg(128,495,0)+T(24,527,'Velocity slope',11,INK)+TR(148,527,'+12%',11,WH);
 s+=sec(1120,50,216,'Voicing')+well(1128,86,132,92);{const vs=[45,52,60,64,67,72];for(let i=0;i<5;i++)s+=P(`M1134 ${102+i*15}h120`,'#fff',1,'opacity=".06"');vs.forEach((m,i)=>{const y=169.500-i*15;s+=R(1160,y-3,86,6,3,OR,O(.4+.1*i))+T(1135,y+3.500,NN[m%12]+(m/12-2|0),9,Q)})}
 s+=K(1146,206,.6,OR,'Spread')+K(1194,206,.33,OR,'Invert')+K(1242,206,.5,OR,'Double')+T(1132,257,'Notes',11,Q,{w:500})+TR(1256,257,'6',11,WH);
 s+=sec(1120,274,266,'Sources');SRC.forEach(([l,c,nm,icn],i)=>{const y=312+i*56,v=[.7,.45,.6,.3][i];s+=pw(1138,y+4,c)+T(1151,y+8,nm,11,INK)+P(`M1133 ${y+26}h122`,'#0c0b0e',4)+P(`M1133 ${y+26}h${n(122*v)}`,c,2.500)+R(1133+122*v-7,y+21.500,14,9,4.500,'#4a4752','stroke="#a5a2ae" stroke-width=".8"')});
 // chord keys
 const cs=[['Am7',[9,0,4,7],OR,'C1'],['Fmaj9',[5,9,0,4,7],BL,'D1'],['C/E',[4,7,0],GR,'E1'],['G6',[7,11,2,4],PU,'F1'],['Dm9',[2,5,9,0,4],YE,'G1'],['Em7',[4,7,11,2],CY,'A1'],['E7♯9',[4,8,11,2,7],PK,'B1'],['+',null,Q,'']];
 cs.forEach(([l,p,c,key],i)=>{const w=151.500,x=12+i*157.700,y=568,on=i===0;s+=pan(x,y,w,86,{c:on?c:null})+(on?R(x,y,w,86,9,c,'opacity=".12"'):'');if(!p){s+=ic('plus',x+w/2,y+36,Q,1)+TC(x+w/2,y+64,'Add chord',10.500,Q);return}const ux=x+42,uy=y+43;for(let j=0;j<12;j++){const[a,b]=po(ux,uy,28,j*30),h=p.includes(j);s+=C(a,b,h?3.200:1.500,h?c:'#77747f')}const pg=[...p].sort((a,b)=>a-b).map(j=>po(ux,uy,28,j*30));s+=F(ln(pg)+'Z',c,'opacity=".18"')+P(ln(pg)+'Z',c,1.500);s+=T(x+84,y+41,l,15,on?WH:INK,{w:700})+T(x+84,y+58,'Key '+key,10.500,Q)});
 const dim='#b98a55';return frame('Chord','Velvet Engine',s,{playing:'6',lit:{36:OR,45:dim,52:dim,60:dim,64:dim,67:dim,72:dim}})}

// ---------------------------------------------------------------- Blend
export function blend(){let s='';const Kp=[[205,180,OR,1.02,124],[705,165,PU,.95,120],[720,430,BL,.98,122],[225,430,GR,.92,112]];
 const f=(x,y)=>{let v=0;Kp.forEach(([a,b,,h,r],i)=>{const dx=x-a,dy=y-b,th=Math.atan2(dy,dx);v+=h*Math.exp(-((Math.hypot(dx*.94,dy*1.08)/(r*(1+.13*Math.sin(3*th+i*2)+.07*Math.sin(5*th+i))))**2)*.75)});return v+.09*Math.sin(x/71+y/97)+.06*Math.sin(x/43-y/61)+.05};
 const cs=contours(f,-8,40,960,672,8,[-.02,.05,.12,.19,.26,.34,.42,.5,.58,.66,.74,.82,.9,.98]);
 let m='';Kp.forEach(([a,b,c])=>m+=C(a,b,270,rgU(a,b,270,[[0,c,.32],[.5,c,.1],[1,c,0]])));cs.forEach(({d})=>m+=P(d,'#8d8a96',1,O(.3)));Kp.forEach(([a,b,c])=>{const g=rgU(a,b,215,[[0,c,1],[.55,c,.85],[1,c,0]]);cs.forEach(({L,d})=>m+=P(d,g,1.150,O(.45+.5*clamp(L))))});
 if(look.melt){const soft=(x0,y0,x1,y1,a,b)=>{const light=lgU(x0,y0,x1,y1,[[0,'#fff',0],[a*.45,'#fff',.35],[a,'#fff',1],[b,'#fff',1],[1-(1-b)*.45,'#fff',.35],[1,'#fff',0]]);return def(i=>`<mask id="${i}" maskUnits="userSpaceOnUse" x="0" y="40" width="990" height="530"><rect x="0" y="40" width="990" height="530" fill="${light}"></rect></mask>`)};
  s+=G(G(R(6,48,944,512,0,'#121115')+m,`mask="url(#${soft(6,0,950,0,.05,.93)})"`),`mask="url(#${soft(0,49,0,560,.09,.88)})"`)}
 else s+=clip(12,50,930,498,R(12,50,930,498,0,'#141317')+m,9)+R(12.500,50.500,929,497,8.500,'none','stroke="#fff" stroke-opacity=".1"');
 const PT=[[300,225],[455,165],[600,205],[668,310],[590,420],[430,415],[320,340]],loop=[],M=PT.length;for(let i=0;i<M;i++){const[a,b,c,d]=[-1,0,1,2].map(j=>PT[(i+j+M)%M]);for(let u=0;u<1;u+=.05){const h=(p0,p1,p2,p3)=>.5*((2*p1)+(-p0+p2)*u+(2*p0-5*p1+4*p2-p3)*u*u+(-p0+3*p1-3*p2+p3)*u**3);loop.push([h(a[0],b[0],c[0],d[0]),h(a[1],b[1],c[1],d[1])])}}
 s+=P(ln(loop)+'Z',WH,7,'opacity=".08"')+P(ln(loop)+'Z',WH,1.600,'stroke-dasharray="1 5"');PT.forEach(([a,b])=>s+=C(a,b,3.500,'#19181c',`stroke="${WH}" stroke-width="1.3"`));
 [[.06,'A2',-1],[.2,'E3',-1],[.33,'C4',1],[.48,'G4',1]].forEach(([t,l,sd])=>{const z=Math.round(t*loop.length),tr=loop.slice(Math.max(0,z-13),z+1),[a,b]=loop[z];s+=P(ln(tr),WH,3,'opacity=".45"')+C(a,b,13,WH,'opacity=".16"')+C(a,b,6.500,IV)+(sd<0?TC(a,b-19,l,12,WH):T(a+18,b+4,l,12,WH))});
 const hl='stroke="#1c1a1f" stroke-opacity=".55" stroke-width="4" paint-order="stroke" stroke-linejoin="round"';Kp.forEach(([a,b,c],i)=>{s+=C(a,b,9,'#131216',`stroke="${c}" stroke-width="2"`)+C(a,b,3,c)+TC(a,b-34,SRC[i][2],15,WH,{w:700,x:hl})+TC(a,b-19,SRC[i][4],11,INK,{x:hl})});
 s+=bt(24,62,58,'Blend',{on:1,h:22})+bt(86,62,58,'Morph',{h:22})+bt(148,62,58,'Vector',{h:22})+bt(872,62,58,'Random',{h:22});
 // cards
 SRC.forEach(([l,c,nm,icn,ty],j)=>{const x=948,w=320,y=50+j*151.500,h=145.500;s+=pan(x,y,w,h)+bar(x,y,w)+pw(x+15,y+14,c)+T(x+28,y+18.500,l,13,c,{w:700})+step(x+46,y+4,150,nm)+bt(x+202,y+4,34,'Solo',{z:10})+bt(x+240,y+4,72,'Open in Home',{z:9.500});
  const e=x+8,z=y+34,ww=126,wh=103;s+=well(e,z,ww,wh);let g='';if(j===0)g=table(e+8,z+8,ww-14,wh-12,TB.vowel,c,.55,{n:16,s:80,amp:.6});if(j===1){const r=rng(8);for(let q=0;q<27;q++){const v=clamp(.95/(q+1)**.3*(.35+.9*r()));g+=P(`M${n(e+7+q*4.300)} ${z+wh-8}v${n(-(wh-22)*v)}`,c,2.600,`opacity="${n(.45+.5*v)}" stroke-linecap="butt"`)}}if(j===2)g=samp(e+4,z+4,ww-8,wh-8,c,21,{N:70,d:1.5})+R(e+30,z,46,wh,0,c,'opacity=".14"')+P(`M${e+30} ${z}v${wh}M${e+76} ${z}v${wh}`,c,1,'opacity=".7"')+P(`M${e+53} ${z}v${wh}`,WH,1.4);if(j===3)g=samp(e+4,z+4,ww-8,wh-8,c,6,{N:70})+P(`M${e+22} ${z+8}v${wh-16}`,WH,1.400);s+=clip(e,z,ww,wh,g);
  const lab=[['Position','Bend','Sync','Level'],['Position','Smear','Stretch','Level'],['Scan','Size','Spray','Level'],['Start','Tone','Loop','Level']][j],v=[[.55,.38,.2,.78],[.42,.55,.32,.6],[.36,.45,.62,.55],[.35,.6,.7,.55]][j];lab.forEach((t,i)=>s+=K(x+159+i*45,y+62,v[i],c,t));
  const sh=[.34,.31,.21,.14][j];s+=T(x+142,y+113,'In the blend',10,Q)+TR(x+312,y+113,Math.round(sh*100)+'%',11,WH)+R(x+142,y+122,170,5,2.500,'#0c0b0e')+R(x+142,y+122,170*sh,5,2.500,c)});
 // path
 {const y=554,h=104;s+=pan(12,y,930,h)+T(24,y+19,'Path',11.500,WH)+TR(700,y+19,'Each held note starts further along the same path',10.500,Q);
  s+=dd(24,y+32,112,'Drawn loop',{h:24})+bt(24,y+64,54,'Draw',{h:24,on:1})+bt(82,y+64,54,'Clear',{h:24});
  [['Rate',.5,'1/2 bar'],['Offset',.25,'25%'],['Smooth',.6,'60%'],['Focus',.44,'44%'],['Wander',.2,'20%'],['Follow',.7,'Pitch']].forEach(([t,v,u],i)=>{const a=186+i*92;s+=K(a,y+51,v,IV,null,{r:17,...(i===4?{mod:[.1,.4],mc:CY,live:.3}:{})})+TC(a,y+82,t,10.500,INK)+TC(a,y+96,u,10,Q)});
  s+=fade(716,y+10,716,y+94)+T(730,y+19,'Filter 1',11.500,WH)+dd(780,y+5,152,'Low Pass 24',{i:'lp',c:IV});[['Cutoff',.62],['Reso',.45],['Drive',.3],['Mix',1]].forEach(([t,v],i)=>s+=K(752+i*54,y+57,v,IV,t,{r:17,ly:14,lz:10.500,...(i===0?{mod:[.4,.85],mc:CY,live:.7}:{})}))}
 return frame('Blend','Velvet Engine',s,{lit:{57:IV,64:IV,72:IV,79:IV}})}
